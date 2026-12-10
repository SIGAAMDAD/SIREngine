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

#include "Importers/SIREditorSkeletonImporter.h"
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

// fastgltf - use header-only
#include <ThirdParty/fastgltf/include/fastgltf/core.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/tools.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/types.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/math.hpp>

const SIRStringView SIREditorSkeletonImporter::s_SupportedExtensions[2] = {
    ".gltf", ".glb"
};

SIREditorSkeletonImporter::SIREditorSkeletonImporter( void ) noexcept
{
}

SIRAssetType SIREditorSkeletonImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Skeleton;
}

SIRSpan<const SIRStringView> SIREditorSkeletonImporter::getSupportedExtensions( void ) const noexcept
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

static SIRAssetResult writeSkeletonData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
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

static SIRAssetResult importGLTFSkeleton( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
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
    options.loadExternalImages = false;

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

    // Process skins from glTF
    if ( asset.skins.empty() )
    {
        SIR_LOG_WARNING( "Asset", "No skins/skeletons found in glTF {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    // For each skin, write skeleton data
    for ( size_t skinIdx = 0; skinIdx < asset.skins.size(); ++skinIdx )
    {
        const auto& skin = asset.skins[skinIdx];
        SIRString skinName = skin.name.empty() ? SIRStringOps::format( "skeleton_{}", skinIdx ) : skin.name;

        // Write skeleton data as binary intermediate format
        SIRString skeletonPath = SIRStringOps::format( "{}_{}.skel", rAsset.importedPath, skinName );

        // Build skeleton data
        struct SkeletonHeader
        {
            char magic[8];      // "SIRSKEL"
            uint32_t version;   // 1
            uint32_t nameLen;
            uint32_t jointCount;
            uint32_t rootJoint;
        };

        SkeletonHeader header;
        std::memcpy( header.magic, "SIRSKEL ", 8 );
        header.version = 1;
        header.nameLen = static_cast<uint32_t>( skinName.size() );
        header.jointCount = static_cast<uint32_t>( skin.joints.size() );
        header.rootJoint = skin.skeleton.value_or( 0 );

        // Calculate size needed
        size_t totalSize = sizeof( header ) + skinName.size();
        
        // For each joint: inverse bind matrix (16 floats), parent index (int32), name (length-prefixed)
        for ( size_t jointIdx : skin.joints )
        {
            if ( jointIdx < asset.nodes.size() )
            {
                const auto& node = asset.nodes[jointIdx];
                totalSize += 16 * sizeof( float ); // inverse bind matrix
                totalSize += sizeof( int32_t ); // parent index
                totalSize += sizeof( uint32_t ); // name length
                if ( !node.name.empty() )
                    totalSize += node.name.size();
            }
        }

        SIRVector<uint8_t> skeletonData;
        skeletonData.resize( totalSize );
        uint8_t* ptr = skeletonData.data();

        std::memcpy( ptr, &header, sizeof( header ) );
        ptr += sizeof( header );
        std::memcpy( ptr, skinName.c_str(), skinName.size() );
        ptr += skinName.size();

        // Write joints
        for ( size_t jointIdx : skin.joints )
        {
            if ( jointIdx < asset.nodes.size() )
            {
                const auto& node = asset.nodes[jointIdx];
                
                // Inverse bind matrix - if available in skin.inverseBindMatrices
                float invBindMatrix[16];
                std::memset( invBindMatrix, 0, sizeof( invBindMatrix ) );
                // Identity by default
                for ( int i = 0; i < 4; ++i ) invBindMatrix[i * 4 + i] = 1.0f;
                
                if ( skin.inverseBindMatrices.has_value() && skin.inverseBindMatrices->accessor < asset.accessors.size() )
                {
                    const auto& accessor = asset.accessors[skin.inverseBindMatrices->accessor];
                    if ( accessor.bufferView < asset.bufferViews.size() )
                    {
                        const auto& bufferView = asset.bufferViews[accessor.bufferView];
                        if ( bufferView.buffer < asset.buffers.size() )
                        {
                            const auto& buffer = asset.buffers[bufferView.buffer];
                            if ( !buffer.data.empty() )
                            {
                                // Read matrix data (simplified - assumes column-major)
                                const float* matrixData = reinterpret_cast<const float*>( 
                                    buffer.data.data() + bufferView.byteOffset + accessor.byteOffset + jointIdx * 16 * sizeof( float ) );
                                std::memcpy( invBindMatrix, matrixData, 16 * sizeof( float ) );
                            }
                        }
                    }
                }
                
                std::memcpy( ptr, invBindMatrix, sizeof( invBindMatrix ) );
                ptr += sizeof( invBindMatrix );
                
                // Parent index (simplified - would need proper hierarchy traversal)
                int32_t parentIndex = -1;
                if ( node.children.size() > 0 )
                {
                    // Find parent in joints list
                    for ( size_t i = 0; i < skin.joints.size(); ++i )
                    {
                        if ( skin.joints[i] == jointIdx )
                        {
                            // This is a placeholder - real implementation would track parent
                            parentIndex = static_cast<int32_t>( i );
                            break;
                        }
                    }
                }
                std::memcpy( ptr, &parentIndex, sizeof( parentIndex ) );
                ptr += sizeof( parentIndex );
                
                // Name
                uint32_t nameLen = static_cast<uint32_t>( node.name.size() );
                std::memcpy( ptr, &nameLen, sizeof( nameLen ) );
                ptr += sizeof( nameLen );
                if ( nameLen > 0 )
                {
                    std::memcpy( ptr, node.name.c_str(), nameLen );
                    ptr += nameLen;
                }
            }
        }

        // Write skeleton data
        SIRAssetResult writeResult = writeSkeletonData( pVFS, skeletonPath, skeletonData.data(), skeletonData.size() );
        if ( writeResult != SIRAssetResult::Success )
            return writeResult;

        // Write metadata
        SIRStringBuilder metaBuilder;
        metaBuilder.appendFormat( "name={}\nsource={}\ngltf_skin_index={}\njoint_count={}\n", 
            skinName, rAsset.sourcePath, skinIdx, header.jointCount );
        SIRAssetResult metaResult = writeMetaFile( pVFS, skeletonPath, metaBuilder );
        if ( metaResult != SIRAssetResult::Success )
            return metaResult;
    }

    return SIRAssetResult::Success;
}

SIRAssetResult SIREditorSkeletonImporter::importAsset( const SIREditorAssetInfo& rAsset )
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
        return importGLTFSkeleton( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}