/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include "Importers/SIREditorTextureImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// stb_image implementation
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include <ThirdParty/stb/stb_image.h>

const SIRStringView SIREditorTextureImporter::s_SupportedExtensions[6] = {
    ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".hdr"
};

SIREditorTextureImporter::SIREditorTextureImporter( void ) noexcept
{
}

SIRAssetType SIREditorTextureImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Texture;
}

SIRSpan<const SIRStringView> SIREditorTextureImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 6);
}

static void toLowerInPlace(SIRString& str)
{
    for (char& c : str)
    {
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    }
}

static SIRVFSPath makeVFSPath( const SIRStringView& path )
{
    SIRVFSPath vfsPath;
    SIRVFSPathResult result = vfsPath.tryAssign( path );
    SIR_UNUSED( result );
    return vfsPath;
}

static SIRAssetResult readSourceFile( SIRVirtualFileSystem *pVFS, const SIRStringView& sourcePath, SIRVector<uint8_t>& outFileData )
{
    SIRVFSPath vfsSourcePath = makeVFSPath( SIRStringOps::format( "project://{}", sourcePath ) );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsSourcePath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    uint64_t fileSize = 0;
    SIRFileResult sizeResult = pFile->getSize( &fileSize );
    if ( sizeResult != SIRFileResult::FileOk ) {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    outFileData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( outFileData.data(), fileSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeTextureData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pHeader, size_t headerSize, const void *pPixels, size_t pixelSize )
{
    SIRVFSPath vfsImportedPath = makeVFSPath( importedPath );
    
    // Ensure directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( importedPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Combine header and pixels into single buffer for atomic write
    size_t totalSize = headerSize + pixelSize;
    SIRVector<uint8_t> combinedData;
    combinedData.resize( totalSize );
    std::memcpy( combinedData.data(), pHeader, headerSize );
    std::memcpy( combinedData.data() + headerSize, pPixels, pixelSize );

    // Use atomic write
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsImportedPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( combinedData.data(), combinedData.size() );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult writeMetaFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, int width, int height, int channels, bool isHDR, const SIRString& sourcePath, const SIRString& semantic )
{
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "width={}\nheight={}\nchannels={}\nhdr={}\nsource={}\nsemantic={}\n",
        width, height, channels, isHDR ? 1 : 0, sourcePath, semantic );

    SIRVFSPath metaPath = makeVFSPath( SIRStringOps::format( "{}.meta", importedPath ) );
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.meta.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = metaPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( metaBuilder.c_str() ), metaBuilder.size() );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult importWithStb( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset, int desiredChannels, bool allowHDR )
{
    // Read file into memory
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFile( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Load image with stb_image
    int width, height, channels;
    void* pixels = nullptr;

    const bool isHDR = allowHDR && stbi_is_hdr_from_memory( fileData.data(), static_cast<int>( fileData.size() ) ) != 0;
    if ( isHDR )
    {
        // Try HDR first
        float* hdrPixels = stbi_loadf_from_memory( fileData.data(), static_cast<int>( fileData.size() ), &width, &height, &channels, desiredChannels );
        if ( hdrPixels )
        {
            pixels = hdrPixels;
        }
    }

    if ( !pixels && !isHDR )
    {
        // Try LDR
        stbi_uc* ldrPixels = stbi_load_from_memory( fileData.data(), static_cast<int>( fileData.size() ), &width, &height, &channels, desiredChannels );
        if ( ldrPixels )
        {
            pixels = ldrPixels;
        }
    }

    if ( !pixels )
    {
        SIR_LOG_ERROR( "Asset", "Failed to load texture {}: {}", rAsset.sourcePath, stbi_failure_reason() );
        return SIRAssetResult::InvalidFormat;
    }

    int actualChannels = desiredChannels > 0 ? desiredChannels : channels;

    // Write simple header: magic, version, width, height, channels, isHDR
    struct TextureHeader
    {
        char magic[8];      // "SIRTEX"
        uint32_t version;   // 1
        uint32_t width;
        uint32_t height;
        uint32_t channels;
        uint32_t isHDR;
        uint32_t reserved[2];
    };

    TextureHeader header;
    std::memcpy( header.magic, "SIRTEX  ", 8 );
    header.version = 1;
    header.width = static_cast<uint32_t>( width );
    header.height = static_cast<uint32_t>( height );
    header.channels = static_cast<uint32_t>( actualChannels );
    header.isHDR = isHDR ? 1 : 0;
    header.reserved[0] = 0;
    header.reserved[1] = 0;

    // Write pixel data
    size_t pixelSize = isHDR ? sizeof( float ) : sizeof( stbi_uc );
    size_t dataSize = static_cast<size_t>( width ) * height * actualChannels * pixelSize;

    SIRAssetResult writeResult = writeTextureData( pVFS, rAsset.importedPath, &header, sizeof( header ), pixels, dataSize );
    stbi_image_free( pixels );

    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    SIRString semantic = "basecolor"; // Default, could be determined from context
    return writeMetaFile( pVFS, rAsset.importedPath, width, height, actualChannels, isHDR, rAsset.sourcePath, semantic );
}

SIRAssetResult SIREditorTextureImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
        ext == ".tga" || ext == ".tif" || ext == ".tiff" )
    {
        // Standard image formats - use stb_image (LDR)
        return importWithStb( pVFS, rAsset, 4, false ); // Force RGBA
    }
    else if ( ext == ".hdr" || ext == ".exr" )
    {
        // HDR formats - use stb_image floating point
        return importWithStb( pVFS, rAsset, 4, true ); // Force RGBA, allow HDR
    }
    else if ( ext == ".webp" )
    {
        // WebP - stb_image supports it
        return importWithStb( pVFS, rAsset, 4, false );
    }
    else if ( ext == ".avif" )
    {
        // AVIF - would need libavif, fall back to stb for now
        SIR_LOG_WARNING( "Asset", "AVIF import not fully implemented, attempting stb_image" );
        return importWithStb( pVFS, rAsset, 4, false );
    }
    else if ( ext == ".dds" )
    {
        // DDS - would need Compressonator or NVTT reader
        SIR_LOG_ERROR( "Asset", "DDS import requires Compressonator/NVTT reader (not yet implemented)" );
        return SIRAssetResult::UnsupportedFormat;
    }
    else if ( ext == ".ktx" || ext == ".ktx2" )
    {
        // KTX/KTX2 - would need KTXSoftware
        SIR_LOG_ERROR( "Asset", "KTX/KTX2 import requires KTXSoftware (not yet implemented)" );
        return SIRAssetResult::UnsupportedFormat;
    }

    return SIRAssetResult::UnsupportedFormat;
}
