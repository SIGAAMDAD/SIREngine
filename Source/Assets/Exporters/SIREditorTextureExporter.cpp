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

#include "Exporters/SIREditorTextureExporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// stb_image_write implementation
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <ThirdParty/stb/stb_image_write.h>

const SIRStringView SIREditorTextureExporter::s_SupportedExtensions[6] = {
    ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".hdr"
};

SIREditorTextureExporter::SIREditorTextureExporter( void ) noexcept
{
}

SIRAssetType SIREditorTextureExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Texture;
}

SIRSpan<const SIRStringView> SIREditorTextureExporter::getSupportedExtensions( void ) const noexcept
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

static SIRAssetResult readTextureData( SIRVirtualFileSystem *pVFS, const SIRStringView& path, SIRVector<uint8_t>& outData, int& outWidth, int& outHeight, int& outChannels, bool& outIsHDR )
{
    SIRVFSPath vfsPath = makeVFSPath( path );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    // Read header
    struct TextureHeader
    {
        char magic[8];
        uint32_t version;
        uint32_t width;
        uint32_t height;
        uint32_t channels;
        uint32_t isHDR;
        uint32_t reserved[2];
    };

    TextureHeader header;
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( &header, sizeof( header ), &bytesRead );
    if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( header ) )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    // Validate magic
    if ( std::memcmp( header.magic, "SIRTEX", 6 ) != 0 || header.version != 1 )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::InvalidFormat;
    }

    outWidth = static_cast<int>( header.width );
    outHeight = static_cast<int>( header.height );
    outChannels = static_cast<int>( header.channels );
    outIsHDR = ( header.isHDR != 0 );

    // Read pixel data
    size_t pixelSize = outIsHDR ? sizeof( float ) : sizeof( stbi_uc );
    size_t dataSize = static_cast<size_t>( outWidth ) * outHeight * outChannels * pixelSize;
    outData.resize( static_cast<uint32_t>( dataSize ) );
    readResult = pFile->read( outData.data(), dataSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk || bytesRead != dataSize )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeTextureToFile( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, const void* pixels, int width, int height, int channels, bool isHDR, const SIRString& ext )
{
    // For formats that stb_image_write supports, we need to write to a temp file first, then use VFS
    // Since stb_image_write writes to filesystem, we'll use a temp file approach
    
    SIRString tempPath = SIRStringOps::format( "{}.tmp", destPath );
    
    SIRAssetResult result = SIRAssetResult::UnsupportedFormat;
    
    if ( ext == ".png" )
    {
        if ( isHDR )
            return SIRAssetResult::UnsupportedFormat;
        result = stbi_write_png( tempPath.c_str(), width, height, channels, pixels, width * channels * sizeof( stbi_uc ) ) > 0
            ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
    }
    else if ( ext == ".jpg" || ext == ".jpeg" )
    {
        if ( isHDR )
            return SIRAssetResult::InvalidFormat;
        result = stbi_write_jpg( tempPath.c_str(), width, height, channels, pixels, 90 ) > 0
            ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
    }
    else if ( ext == ".bmp" )
    {
        if ( isHDR )
            return SIRAssetResult::InvalidFormat;
        result = stbi_write_bmp( tempPath.c_str(), width, height, channels, pixels ) > 0
            ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
    }
    else if ( ext == ".tga" )
    {
        if ( isHDR )
            return SIRAssetResult::InvalidFormat;
        result = stbi_write_tga( tempPath.c_str(), width, height, channels, pixels ) > 0
            ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
    }
    else if ( ext == ".hdr" )
    {
        if ( !isHDR )
            return SIRAssetResult::UnsupportedFormat;
        result = stbi_write_hdr( tempPath.c_str(), width, height, channels, static_cast<const float*>( pixels ) ) > 0
            ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
    }
    else if ( ext == ".webp" || ext == ".exr" || ext == ".dds" || ext == ".ktx" || ext == ".ktx2" || ext == ".tif" || ext == ".tiff" )
    {
        return SIRAssetResult::UnsupportedFormat;
    }
    else
    {
        return SIRAssetResult::UnsupportedFormat;
    }

    if ( result == SIRAssetResult::Success )
    {
        // Read the temp file and write via VFS
        SIRVFSPath vfsTempPath = makeVFSPath( tempPath );
        SIRVFSFile *pTempFile = nullptr;
        SIRFileResult openResult = pVFS->open( vfsTempPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pTempFile );
        if ( openResult == SIRFileResult::FileOk )
        {
            uint64_t fileSize = 0;
            pTempFile->getSize( &fileSize );
            SIRVector<uint8_t> fileData;
            fileData.resize( static_cast<uint32_t>( fileSize ) );
            uint64_t bytesRead = 0;
            SIRFileResult readResult = pTempFile->read( fileData.data(), fileSize, &bytesRead );
            pVFS->close( &pTempFile );
            
            if ( readResult == SIRFileResult::FileOk || readResult == SIRFileResult::FileEndOfFile )
            {
                SIRVFSPath vfsDestPath = makeVFSPath( destPath );
                SIRVFSPath vfsAtomicTempPath = makeVFSPath( SIRStringOps::format( "{}.sir-tmp", destPath ) );
                
                SIRVFSAtomicWriteRequest request{};
                request.Destination = vfsDestPath;
                request.Temporary = vfsAtomicTempPath;
                request.Bytes = SIRSpan<const uint8_t>( fileData.data(), fileData.size() );
                
                SIRVFSResult writeResult = pVFS->writeAtomically( request );
                if ( writeResult != SIRVFSResult::VfsOk && writeResult != SIRVFSResult::VfsCommittedNotDurable )
                    result = SIRAssetResult::WriteFailed;
            }
        }
        
        // Clean up temp file
        SIRPlatformFileSystem::deleteFile( tempPath.c_str() );
    }

    return result;
}

static SIRAssetResult copyMetaFile( SIRVirtualFileSystem *pVFS, const SIRStringView& srcImportedPath, const SIRStringView& destPath )
{
    SIRVFSPath srcMetaPath = makeVFSPath( SIRStringOps::format( "{}.meta", srcImportedPath ) );
    SIRVFSFile *pSrcFile = nullptr;
    SIRFileResult openResult = pVFS->open( srcMetaPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pSrcFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::Success; // Metadata is optional

    uint64_t fileSize = 0;
    pSrcFile->getSize( &fileSize );
    SIRVector<uint8_t> metaData;
    metaData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pSrcFile->read( metaData.data(), fileSize, &bytesRead );
    pVFS->close( &pSrcFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::Success;

    SIRVFSPath destMetaPath = makeVFSPath( SIRStringOps::format( "{}.meta", destPath ) );
    SIRVFSPath tempMetaPath = makeVFSPath( SIRStringOps::format( "{}.meta.tmp", destPath ) );
    
    SIRVFSAtomicWriteRequest request{};
    request.Destination = destMetaPath;
    request.Temporary = tempMetaPath;
    request.Bytes = SIRSpan<const uint8_t>( metaData.data(), metaData.size() );
    
    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

SIRAssetResult SIREditorTextureExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
{
    if ( rAsset.importedPath.empty() )
        return SIRAssetResult::NotImported;

    if ( rDestination.empty() )
        return SIRAssetResult::InvalidPath;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString destPath( rDestination );
    SIRString ext = SIRStringOps::getExtension( destPath );
    toLowerInPlace( ext );

    // Read the imported texture data
    SIRVector<uint8_t> pixelData;
    int width, height, channels;
    bool isHDR;

    SIRAssetResult readResult = readTextureData( pVFS, rAsset.importedPath, pixelData, width, height, channels, isHDR );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Ensure destination directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( destPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Dispatch based on output format
    SIRAssetResult result = writeTextureToFile( pVFS, destPath, pixelData.data(), width, height, channels, isHDR, ext );

    // Copy metadata if it exists
    if ( result == SIRAssetResult::Success )
    {
        copyMetaFile( pVFS, rAsset.importedPath, destPath );
    }

    return result;
}
