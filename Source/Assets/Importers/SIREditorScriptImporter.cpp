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

#include "Importers/SIREditorScriptImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <cstdint>
#include <cstring>
#include <cctype>

const SIRStringView SIREditorScriptImporter::s_SupportedExtensions[3] = {
    ".sirs", ".lua", ".cs"
};

SIREditorScriptImporter::SIREditorScriptImporter( void ) noexcept
{
}

SIRAssetType SIREditorScriptImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Script;
}

SIRSpan<const SIRStringView> SIREditorScriptImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 3);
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

static SIRAssetResult readSourceFileBinary( SIRVirtualFileSystem *pVFS, const SIRStringView& sourcePath, SIRVector<uint8_t>& outData )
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

    outData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( outData.data(), fileSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeScriptData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
{
    SIRVFSPath vfsImportedPath = makeVFSPath( importedPath );
    
    // Ensure directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( importedPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Use atomic write
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsImportedPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( static_cast<const uint8_t *>( pData ), size );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult writeMetaFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const SIRString& content )
{
    SIRVFSPath metaPath = makeVFSPath( SIRStringOps::format( "{}.meta", importedPath ) );
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.meta.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = metaPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( content.c_str() ), content.size() );

    SIRVFSResult writeResult = pVFS->writeAtomically( request );
    return ( writeResult == SIRVFSResult::VfsOk || writeResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult importSIRS( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read SIRS script file
    SIRVector<uint8_t> scriptData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, scriptData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Write script data
    SIRAssetResult writeResult = writeScriptData( pVFS, rAsset.importedPath, scriptData.data(), scriptData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "source={}\nformat=sirs\nsize={}\n", rAsset.sourcePath, scriptData.size() );
    SIRAssetResult metaResult = writeMetaFile( pVFS, rAsset.importedPath, metaBuilder );
    return metaResult;
}

static SIRAssetResult importLua( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read Lua script file
    SIRVector<uint8_t> scriptData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, scriptData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Write script data
    SIRAssetResult writeResult = writeScriptData( pVFS, rAsset.importedPath, scriptData.data(), scriptData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "source={}\nformat=lua\nsize={}\n", rAsset.sourcePath, scriptData.size() );
    SIRAssetResult metaResult = writeMetaFile( pVFS, rAsset.importedPath, metaBuilder );
    return metaResult;
}

static SIRAssetResult importCSharp( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read C# script file
    SIRVector<uint8_t> scriptData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, scriptData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Write script data
    SIRAssetResult writeResult = writeScriptData( pVFS, rAsset.importedPath, scriptData.data(), scriptData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "source={}\nformat=cs\nsize={}\n", rAsset.sourcePath, scriptData.size() );
    SIRAssetResult metaResult = writeMetaFile( pVFS, rAsset.importedPath, metaBuilder );
    return metaResult;
}

SIRAssetResult SIREditorScriptImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".sirs" )
    {
        return importSIRS( pVFS, rAsset );
    }
    else if ( ext == ".lua" )
    {
        return importLua( pVFS, rAsset );
    }
    else if ( ext == ".cs" )
    {
        return importCSharp( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}