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

#include "Exporters/SIREditorSceneExporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Math/SIRVec3.h>
#include <Core/Math/SIRQuat.h>
#include <Core/Math/SIRMat4.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// fastgltf for glTF scene export
#include <ThirdParty/fastgltf/include/fastgltf/core.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/tools.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/types.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/math.hpp>

const SIRStringView SIREditorSceneExporter::s_SupportedExtensions[2] = {
    ".gltf", ".glb"
};

SIREditorSceneExporter::SIREditorSceneExporter( void ) noexcept
{
}

SIRAssetType SIREditorSceneExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Scene;
}

SIRSpan<const SIRStringView> SIREditorSceneExporter::getSupportedExtensions( void ) const noexcept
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

struct SceneNode
{
    uint32_t parentIndex;
    SIRMat4 localTransform;
    SIRString name;
    uint32_t meshIndex;
    uint32_t materialIndex;
};

static SIRAssetResult readSceneData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, SIRVector<SceneNode>& outNodes )
{
    SIRString scenePath = SIRStringOps::format( "{}.scene", importedPath );
    SIRVFSPath vfsPath = makeVFSPath( scenePath );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    // Read header
    struct SceneHeader
    {
        char magic[8];
        uint32_t version;
        uint32_t nodeCount;
        uint32_t reserved[5];
    };

    SceneHeader header;
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( &header, sizeof( header ), &bytesRead );
    if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( header ) )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    // Validate magic
    if ( std::memcmp( header.magic, "SIRSCENE", 8 ) != 0 || header.version != 1 )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::InvalidFormat;
    }

    outNodes.resize( header.nodeCount );

    // Read nodes
    for ( uint32_t i = 0; i < header.nodeCount; ++i )
    {
        SceneNode& node = outNodes[i];

        readResult = pFile->read( &node.parentIndex, sizeof( node.parentIndex ), &bytesRead );
        if ( readResult != SIRFileResult::FileOk )
        {
            pVFS->close( &pFile );
            return SIRAssetResult::ReadFailed;
        }

        readResult = pFile->read( &node.localTransform, sizeof( node.localTransform ), &bytesRead );
        if ( readResult != SIRFileResult::FileOk )
        {
            pVFS->close( &pFile );
            return SIRAssetResult::ReadFailed;
        }

        uint32_t nameLen = 0;
        readResult = pFile->read( &nameLen, sizeof( nameLen ), &bytesRead );
        if ( readResult != SIRFileResult::FileOk )
        {
            pVFS->close( &pFile );
            return SIRAssetResult::ReadFailed;
        }

        if ( nameLen > 0 )
        {
            SIRVector<char> nameBuf;
            nameBuf.resize( nameLen + 1 );
            readResult = pFile->read( nameBuf.data(), nameLen, &bytesRead );
            if ( readResult != SIRFileResult::FileOk || bytesRead != nameLen )
            {
                pVFS->close( &pFile );
                return SIRAssetResult::ReadFailed;
            }
            nameBuf[nameLen] = '\0';
            node.name = SIRString( nameBuf.data() );
        }
        else
        {
            node.name.clear();
        }

        readResult = pFile->read( &node.meshIndex, sizeof( node.meshIndex ), &bytesRead );
        if ( readResult != SIRFileResult::FileOk )
        {
            pVFS->close( &pFile );
            return SIRAssetResult::ReadFailed;
        }

        readResult = pFile->read( &node.materialIndex, sizeof( node.materialIndex ), &bytesRead );
        if ( readResult != SIRFileResult::FileOk )
        {
            pVFS->close( &pFile );
            return SIRAssetResult::ReadFailed;
        }
    }

    pVFS->close( &pFile );
    return SIRAssetResult::Success;
}

static SIRAssetResult writeGLTFScene( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, const SIRVector<SceneNode>& nodes, bool binary )
{
    // fastgltf export would go here
    SIR_LOG_ERROR( "Asset", "glTF scene export requires fastgltf writer implementation (pending)" );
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

SIRAssetResult SIREditorSceneExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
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

    // Read the imported scene data
    SIRVector<SceneNode> nodes;
    SIRAssetResult readResult = readSceneData( pVFS, rAsset.importedPath, nodes );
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
    if ( ext == ".gltf" || ext == ".glb" )
    {
        result = writeGLTFScene( pVFS, destPath, nodes, ext == ".glb" );
    }
    else
    {
        return SIRAssetResult::UnsupportedFormat;
    }

    // Copy metadata if it exists
    if ( result == SIRAssetResult::Success )
    {
        copyMetaFile( pVFS, rAsset.importedPath, destPath );
    }

    return result;
}