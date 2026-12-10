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

#include "Importers/SIREditorSceneImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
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

// fastgltf for glTF scene import
#include <ThirdParty/fastgltf/include/fastgltf/core.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/tools.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/types.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/math.hpp>

// ufbx for FBX scene import
#include <ThirdParty/ufbx/ufbx.h>

const SIRStringView SIREditorSceneImporter::s_SupportedExtensions[3] = { ".gltf", ".glb", ".fbx" };

SIREditorSceneImporter::SIREditorSceneImporter( void ) noexcept
{
}

SIRAssetType SIREditorSceneImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Scene;
}

SIRSpan<const SIRStringView> SIREditorSceneImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>( s_SupportedExtensions, 3 );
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

static SIRAssetResult writeSceneData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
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

struct SceneNode
{
    uint32_t parentIndex;
    SIRMat4 localTransform;
    SIRString name;
    uint32_t meshIndex;
    uint32_t materialIndex;
};

static SIRAssetResult importGLTFScene( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read glTF/GLB file
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Use fastgltf to parse
    fastgltf::Parser parser;
    fastgltf::GltfDataBuffer data;
    data.bytes = fileData.data();
    data.byteLength = fileData.size();

    fastgltf::Asset asset;
    fastgltf::ParseOptions options;
    options.loadExternalBuffers = true;
    options.loadExternalImages = true;

    fastgltf::Error parseResult;
    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );
    
    if ( ext == ".glb" )
    {
        parseResult = parser.parseBinaryGLTF( &data, asset, options );
    }
    else
    {
        fastgltf::Expected<fastgltf::GltfDataBuffer> loadResult = fastgltf::GltfDataBuffer::FromPath( rAsset.sourcePath.c_str() );
        if ( !loadResult )
        {
            SIR_LOG_ERROR( "Asset", "Failed to load glTF file {}", rAsset.sourcePath );
            return SIRAssetResult::ReadFailed;
        }
        data = loadResult.get();
        parseResult = parser.parseBinaryGLTF( &data, asset, options );
    }

    if ( parseResult != fastgltf::Error::None )
    {
        SIR_LOG_ERROR( "Asset", "Failed to parse glTF {}: error {}", rAsset.sourcePath, static_cast<int>( parseResult ) );
        return SIRAssetResult::InvalidFormat;
    }

    // Process scene nodes
    if ( asset.nodes.empty() )
    {
        SIR_LOG_WARNING( "Asset", "No nodes found in glTF {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    SIRVector<SceneNode> nodes;
    nodes.reserve( asset.nodes.size() );

    for ( size_t i = 0; i < asset.nodes.size(); ++i )
    {
        const auto& node = asset.nodes[i];

        SceneNode sceneNode;
        sceneNode.parentIndex = UINT32_MAX; // Will be set below
        sceneNode.meshIndex = UINT32_MAX;
        sceneNode.materialIndex = UINT32_MAX;

        if ( !node.name.empty() )
        {
            sceneNode.name = SIRString( node.name.c_str() );
        }
        else
        {
            sceneNode.name = SIRString( "node_" ) + std::to_string( i );
        }

        // Get transform
        sceneNode.localTransform = SIRMat4::identity();
        
        if ( node.transform.has_value() )
        {
            const auto& transform = node.transform.value();
            if ( transform.translation.has_value() )
            {
                sceneNode.localTransform.m[3][0] = transform.translation.value()[0];
                sceneNode.localTransform.m[3][1] = transform.translation.value()[1];
                sceneNode.localTransform.m[3][2] = transform.translation.value()[2];
            }

            if ( transform.rotation.has_value() )
            {
                SIRQuat q;
                q.x = transform.rotation.value()[0];
                q.y = transform.rotation.value()[1];
                q.z = transform.rotation.value()[2];
                q.w = transform.rotation.value()[3];
                SIRMat4 rotMat = q.toMatrix();
                sceneNode.localTransform = rotMat * sceneNode.localTransform;
            }

            if ( transform.scale.has_value() )
            {
                SIRMat4 scaleMat = SIRMat4::identity();
                scaleMat.m[0][0] = transform.scale.value()[0];
                scaleMat.m[1][1] = transform.scale.value()[1];
                scaleMat.m[2][2] = transform.scale.value()[2];
                sceneNode.localTransform = scaleMat * sceneNode.localTransform;
            }
        }
        else if ( node.matrix.has_value() )
        {
            const auto& mat = node.matrix.value();
            for ( int r = 0; r < 4; ++r )
                for ( int c = 0; c < 4; ++c )
                    sceneNode.localTransform.m[r][c] = mat[r * 4 + c];
        }

        if ( node.mesh.has_value() && node.mesh.value() < asset.meshes.size() )
        {
            sceneNode.meshIndex = static_cast<uint32_t>( node.mesh.value() );
        }

        nodes.push_back( sceneNode );
    }

    // Set parent indices (simplified - would need proper hierarchy traversal)
    for ( size_t i = 0; i < nodes.size(); ++i )
    {
        if ( i > 0 )
            nodes[i].parentIndex = static_cast<uint32_t>( i - 1 );
    }

    // Write scene data
    SIRString scenePath = SIRStringOps::format( "{}.scene", rAsset.importedPath );

    // Build scene data in memory
    struct SceneHeader
    {
        char magic[8];
        uint32_t version;
        uint32_t nodeCount;
        uint32_t reserved[5];
    };

    SceneHeader header;
    std::memcpy( header.magic, "SIRSCENE", 8 );
    header.version = 1;
    header.nodeCount = static_cast<uint32_t>( nodes.size() );
    std::memset( header.reserved, 0, sizeof( header.reserved ) );

    size_t totalSize = sizeof( header );
    for ( const auto& node : nodes )
    {
        totalSize += sizeof( uint32_t ); // parentIndex
        totalSize += sizeof( SIRMat4 ); // localTransform
        totalSize += sizeof( uint32_t ); // nameLen
        totalSize += node.name.size();
        totalSize += sizeof( uint32_t ); // meshIndex
        totalSize += sizeof( uint32_t ); // materialIndex
    }

    SIRVector<uint8_t> sceneData;
    sceneData.resize( totalSize );
    uint8_t* ptr = sceneData.data();

    std::memcpy( ptr, &header, sizeof( header ) );
    ptr += sizeof( header );

    for ( const auto& node : nodes )
    {
        std::memcpy( ptr, &node.parentIndex, sizeof( node.parentIndex ) );
        ptr += sizeof( node.parentIndex );

        std::memcpy( ptr, &node.localTransform, sizeof( node.localTransform ) );
        ptr += sizeof( node.localTransform );

        uint32_t nameLen = static_cast<uint32_t>( node.name.size() );
        std::memcpy( ptr, &nameLen, sizeof( nameLen ) );
        ptr += sizeof( nameLen );
        if ( nameLen > 0 )
        {
            std::memcpy( ptr, node.name.c_str(), nameLen );
            ptr += nameLen;
        }

        std::memcpy( ptr, &node.meshIndex, sizeof( node.meshIndex ) );
        ptr += sizeof( node.meshIndex );
        std::memcpy( ptr, &node.materialIndex, sizeof( node.materialIndex ) );
        ptr += sizeof( node.materialIndex );
    }

    SIRAssetResult writeResult = writeSceneData( pVFS, scenePath, sceneData.data(), sceneData.size() );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write metadata
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "source={}\nnode_count={}\n", rAsset.sourcePath, header.nodeCount );
    SIRAssetResult metaResult = writeMetaFile( pVFS, scenePath, metaBuilder );
    return metaResult;
}

static SIRAssetResult importFBXScene( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read FBX file
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // ufbx implementation would go here
    SIR_LOG_ERROR( "Asset", "FBX scene import requires ufbx library (submodule not initialized)" );
    return SIRAssetResult::MissingDependency;
}

SIRAssetResult SIREditorSceneImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".gltf" || ext == ".glb" )
    {
        return importGLTFScene( pVFS, rAsset );
    }
    else if ( ext == ".fbx" )
    {
        return importFBXScene( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}