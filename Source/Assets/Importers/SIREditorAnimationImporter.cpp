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

#include "Importers/SIREditorAnimationImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Math/SIRVec3.h>
#include <Core/Math/SIRQuat.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// fastgltf - use header-only
#include <ThirdParty/fastgltf/include/fastgltf/core.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/tools.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/types.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/math.hpp>

const SIRStringView SIREditorAnimationImporter::s_SupportedExtensions[2] = {
    ".gltf", ".glb"
};

SIREditorAnimationImporter::SIREditorAnimationImporter( void ) noexcept
{
}

SIRAssetType SIREditorAnimationImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Animation;
}

SIRSpan<const SIRStringView> SIREditorAnimationImporter::getSupportedExtensions( void ) const noexcept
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

static SIRAssetResult writeAnimationData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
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

static SIRAssetResult importGLTFAnimation( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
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

    // Process animations from glTF
    if ( asset.animations.empty() )
    {
        SIR_LOG_WARNING( "Asset", "No animations found in glTF {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    // For each animation, write animation data
    for ( size_t animIdx = 0; animIdx < asset.animations.size(); ++animIdx )
    {
        const auto& anim = asset.animations[animIdx];
        SIRString animName = anim.name.empty() ? SIRStringOps::format( "animation_{}", animIdx ) : anim.name;

        // Write animation data as binary intermediate format
        SIRString animPath = SIRStringOps::format( "{}_{}.anim", rAsset.importedPath, animName );

        // Build animation data
        struct AnimationHeader
        {
            char magic[8];      // "SIRANIM"
            uint32_t version;   // 1
            uint32_t nameLen;
            uint32_t trackCount;
            float duration;
        };

        AnimationHeader header;
        std::memcpy( header.magic, "SIRANIM ", 8 );
        header.version = 1;
        header.nameLen = static_cast<uint32_t>( animName.size() );
        header.trackCount = static_cast<uint32_t>( anim.channels.size() );
        header.duration = 0.0f;

        // Find animation duration from samplers
        for ( const auto& channel : anim.channels )
        {
            if ( channel.sampler < asset.animationSamplers.size() )
            {
                const auto& sampler = asset.animationSamplers[channel.sampler];
                if ( sampler.outputAccessor < asset.accessors.size() )
                {
                    const auto& accessor = asset.accessors[sampler.outputAccessor];
                    if ( accessor.bufferView < asset.bufferViews.size() )
                    {
                        const auto& bufferView = asset.bufferViews[accessor.bufferView];
                        if ( bufferView.buffer < asset.buffers.size() )
                        {
                            const auto& buffer = asset.buffers[bufferView.buffer];
                            if ( buffer.data.size() > 0 )
                            {
                                // Try to find max time from keyframes
                                // This is simplified - real implementation would parse keyframe times
                                header.duration = std::max( header.duration, accessor.max[0] );
                            }
                        }
                    }
                }
            }
        }

        // Calculate size needed
        size_t totalSize = sizeof( header ) + animName.size();
        
        // For each channel, we need: target node index, path (translation/rotation/scale), 
        // interpolation type, sampler data
        for ( const auto& channel : anim.channels )
        {
            totalSize += sizeof( uint32_t ) * 3; // node index, path enum, interpolation enum
            totalSize += sizeof( uint32_t ); // sampler index
            
            // Sampler data would be loaded from accessors
            // This is a simplified structure
        }

        SIRVector<uint8_t> animData;
        animData.resize( totalSize );
        uint8_t* ptr = animData.data();

        std::memcpy( ptr, &header, sizeof( header ) );
        ptr += sizeof( header );
        std::memcpy( ptr, animName.c_str(), animName.size() );
        ptr += animName.size();

        // Write channels
        for ( const auto& channel : anim.channels )
        {
            uint32_t nodeIndex = channel.target.node.value_or( 0 );
            uint32_t path = 0; // 0=translation, 1=rotation, 2=scale, 3=weights
            if ( channel.target.path == fastgltf::AnimationPath::Translation ) path = 0;
            else if ( channel.target.path == fastgltf::AnimationPath::Rotation ) path = 1;
            else if ( channel.target.path == fastgltf::AnimationPath::Scale ) path = 2;
            else if ( channel.target.path == fastgltf::AnimationPath::Weights ) path = 3;
            
            uint32_t samplerIndex = channel.sampler;
            uint32_t interpolation = 0; // 0=linear, 1=step, 2=cubic spline
            if ( channel.sampler < asset.animationSamplers.size() )
            {
                const auto& sampler = asset.animationSamplers[channel.sampler];
                if ( sampler.interpolation == fastgltf::AnimationInterpolation::Linear ) interpolation = 0;
                else if ( sampler.interpolation == fastgltf::AnimationInterpolation::Step ) interpolation = 1;
                else if ( sampler.interpolation == fastgltf::AnimationInterpolation::CubicSpline ) interpolation = 2;
            }

            std::memcpy( ptr, &nodeIndex, sizeof( nodeIndex ) ); ptr += sizeof( nodeIndex );
            std::memcpy( ptr, &path, sizeof( path ) ); ptr += sizeof( path );
            std::memcpy( ptr, &interpolation, sizeof( interpolation ) ); ptr += sizeof( interpolation );
            std::memcpy( ptr, &samplerIndex, sizeof( samplerIndex ) ); ptr += sizeof( samplerIndex );
        }

        // Write animation data
        SIRAssetResult writeResult = writeAnimationData( pVFS, animPath, animData.data(), animData.size() );
        if ( writeResult != SIRAssetResult::Success )
            return writeResult;

        // Write metadata
        SIRStringBuilder metaBuilder;
        metaBuilder.appendFormat( "name={}\nsource={}\ngltf_index={}\nduration={}\ntracks={}\n", 
            animName, rAsset.sourcePath, animIdx, header.duration, header.trackCount );
        SIRAssetResult metaResult = writeMetaFile( pVFS, animPath, metaBuilder );
        if ( metaResult != SIRAssetResult::Success )
            return metaResult;
    }

    return SIRAssetResult::Success;
}

SIRAssetResult SIREditorAnimationImporter::importAsset( const SIREditorAssetInfo& rAsset )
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
        return importGLTFAnimation( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}