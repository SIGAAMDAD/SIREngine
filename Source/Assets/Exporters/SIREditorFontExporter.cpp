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

#include "Exporters/SIREditorFontExporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <cstdint>
#include <cstring>
#include <cctype>

const SIRStringView SIREditorFontExporter::s_SupportedExtensions[2] = {
    ".ttf", ".otf"
};

SIREditorFontExporter::SIREditorFontExporter( void ) noexcept
{
}

SIRAssetType SIREditorFontExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Font;
}

SIRSpan<const SIRStringView> SIREditorFontExporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 2);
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

static SIRAssetResult readFontFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, 
    SIRVector<uint8_t>& outAtlasData, int& outAtlasWidth, int& outAtlasHeight, SIRVector<uint8_t>& outGlyphData )
{
    // Read atlas PNG
    SIRString atlasPath = SIRStringOps::format( "{}_atlas.png", importedPath );
    SIRVFSPath vfsAtlasPath = makeVFSPath( atlasPath );
    SIRVFSFile *pAtlasFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsAtlasPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pAtlasFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    uint64_t atlasFileSize = 0;
    pAtlasFile->getSize( &atlasFileSize );
    outAtlasData.resize( static_cast<uint32_t>( atlasFileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pAtlasFile->read( outAtlasData.data(), atlasFileSize, &bytesRead );
    pVFS->close( &pAtlasFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    // For simplicity, assume atlas is 1024x1024
    outAtlasWidth = 1024;
    outAtlasHeight = 1024;

    // Read glyph data
    SIRString glyphDataPath = SIRStringOps::format( "{}_glyphs.bin", importedPath );
    SIRVFSPath vfsGlyphPath = makeVFSPath( glyphDataPath );
    SIRVFSFile *pGlyphFile = nullptr;
    openResult = pVFS->open( vfsGlyphPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pGlyphFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    uint64_t glyphFileSize = 0;
    pGlyphFile->getSize( &glyphFileSize );
    outGlyphData.resize( static_cast<uint32_t>( glyphFileSize ) );
    bytesRead = 0;
    readResult = pGlyphFile->read( outGlyphData.data(), glyphFileSize, &bytesRead );
    pVFS->close( &pGlyphFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeTTFToVFS( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, 
    const uint8_t* atlasData, int atlasWidth, int atlasHeight, const uint8_t* glyphData, size_t glyphDataSize )
{
    // TTF/OTF export is complex - requires font reconstruction from glyphs
    // This is a placeholder - full implementation would need a font generator
    SIR_LOG_ERROR( "Asset", "TTF/OTF export requires font reconstruction (not yet implemented)" );
    return SIRAssetResult::MissingDependency;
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

SIRAssetResult SIREditorFontExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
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

    // Read the imported font data
    SIRVector<uint8_t> atlasData;
    int atlasWidth = 0, atlasHeight = 0;
    SIRVector<uint8_t> glyphData;

    SIRAssetResult readResult = readFontFile( pVFS, rAsset.importedPath, atlasData, atlasWidth, atlasHeight, glyphData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Ensure destination directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( destPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Dispatch based on output format
    SIRAssetResult result = SIRAssetResult::UnsupportedFormat;
    if ( ext == ".ttf" || ext == ".otf" )
    {
        result = writeTTFToVFS( pVFS, destPath, atlasData.data(), atlasWidth, atlasHeight, glyphData.data(), glyphData.size() );
    }
    else
    {
        return SIRAssetResult::UnsupportedFormat;
    }

    // Copy companion metadata if it exists
    if ( result == SIRAssetResult::Success )
    {
        copyMetaFile( pVFS, rAsset.importedPath, destPath );
    }

    return result;
}