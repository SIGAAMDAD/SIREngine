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

#include "Exporters/SIREditorAnimationExporter.h"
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

const SIRStringView SIREditorAnimationExporter::s_SupportedExtensions[1] = {
    ".gltf"
};

SIREditorAnimationExporter::SIREditorAnimationExporter( void ) noexcept
{
}

SIRAssetType SIREditorAnimationExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Animation;
}

SIRSpan<const SIRStringView> SIREditorAnimationExporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 1);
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

static SIRAssetResult readAnimationFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, SIRVector<uint8_t>& outData )
{
    SIRVFSPath vfsPath = makeVFSPath( importedPath );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    uint64_t fileSize = 0;
    SIRFileResult sizeResult = pFile->getSize( &fileSize );
    if ( sizeResult != SIRFileResult::FileOk ) {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    outData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( outData.data(), fileSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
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

SIRAssetResult SIREditorAnimationExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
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

    // For now, glTF animation export is complex and requires the full glTF structure
    // This is a placeholder - full implementation would reconstruct glTF with animation data
    SIR_LOG_ERROR( "Asset", "glTF animation export requires full glTF writer implementation (pending)" );
    
    // However, we can at least copy the animation data to the destination as our intermediate format
    if ( ext == ".gltf" )
    {
        // Read animation file
        SIRVector<uint8_t> animData;
        SIRAssetResult readResult = readAnimationFile( pVFS, rAsset.importedPath, animData );
        if ( readResult != SIRAssetResult::Success )
            return readResult;

        // Ensure destination directory exists
        SIRString dirPath = SIRStringOps::getDirectoryPath( destPath );
        SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
        SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
        if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
            return SIRAssetResult::WriteFailed;

        // Write animation data to destination (as our intermediate .anim format with .gltf extension)
        SIRVFSPath vfsDestPath = makeVFSPath( destPath );
        SIRVFSPath vfsAtomicTempPath = makeVFSPath( SIRStringOps::format( "{}.sir-tmp", destPath ) );
        
        SIRVFSAtomicWriteRequest request{};
        request.Destination = vfsDestPath;
        request.Temporary = vfsAtomicTempPath;
        request.Bytes = SIRSpan<const uint8_t>( animData.data(), animData.size() );
        
        SIRVFSResult writeResult = pVFS->writeAtomically( request );
        if ( writeResult != SIRVFSResult::VfsOk && writeResult != SIRVFSResult::VfsCommittedNotDurable )
            return SIRAssetResult::WriteFailed;

        // Copy metadata
        copyMetaFile( pVFS, rAsset.importedPath, destPath );

        return SIRAssetResult::Success;
    }

    return SIRAssetResult::UnsupportedFormat;
}