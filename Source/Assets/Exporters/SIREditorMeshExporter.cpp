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

#include "Exporters/SIREditorMeshExporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Mesh/SIRMeshTypes.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cctype>

const SIRStringView SIREditorMeshExporter::s_SupportedExtensions[3] = {
    ".obj", ".gltf", ".glb"
};

SIREditorMeshExporter::SIREditorMeshExporter( void ) noexcept
{
}

SIRAssetType SIREditorMeshExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Geometry;
}

SIRSpan<const SIRStringView> SIREditorMeshExporter::getSupportedExtensions( void ) const noexcept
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

static SIRAssetResult readMeshFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, 
    SIRVector<uint8_t>& outVertices, uint32_t& outVertexCount, SIRVector<uint32_t>& outIndices, uint32_t& outIndexCount )
{
    SIRVFSPath vfsPath = makeVFSPath( importedPath );
    SIRVFSFile *pFile = nullptr;
    SIRFileResult openResult = pVFS->open( vfsPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::ReadFailed;

    // Read header
    struct MeshFileHeader
    {
        char magic[8];
        uint32_t version;
        uint32_t vertexCount;
        uint32_t indexCount;
        float boundsMin[3];
        float boundsMax[3];
        uint32_t reserved[4];
    };

    MeshFileHeader header;
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( &header, sizeof( header ), &bytesRead );
    if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( header ) )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    // Validate magic
    if ( std::memcmp( header.magic, "SIRMESH", 8 ) != 0 || header.version != 1 )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::InvalidFormat;
    }

    // Read vertices
    struct MeshVertex
    {
        float position[3];
        float normal[3];
        float uv[2];
        float tangent[4];
    };

    outVertexCount = header.vertexCount;
    outVertices.resize( header.vertexCount * sizeof( MeshVertex ) );
    readResult = pFile->read( outVertices.data(), header.vertexCount * sizeof( MeshVertex ), &bytesRead );
    if ( readResult != SIRFileResult::FileOk || bytesRead != header.vertexCount * sizeof( MeshVertex ) )
    {
        pVFS->close( &pFile );
        return SIRAssetResult::ReadFailed;
    }

    // Read indices
    outIndexCount = header.indexCount;
    outIndices.resize( header.indexCount );
    readResult = pFile->read( outIndices.data(), header.indexCount * sizeof( uint32_t ), &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk || bytesRead != header.indexCount * sizeof( uint32_t ) )
        return SIRAssetResult::ReadFailed;

    return SIRAssetResult::Success;
}

static SIRAssetResult writeOBJToVFS( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, const SIRString& sourcePath, 
    const uint8_t* verticesData, uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount )
{
    struct MeshVertex
    {
        float position[3];
        float normal[3];
        float uv[2];
        float tangent[4];
    };

    // Build OBJ content
    SIRStringBuilder objBuilder;
    objBuilder.append( "# Exported from SIREngine asset system\n" );
    objBuilder.append( "# Source: " );
    objBuilder.append( sourcePath );
    objBuilder.append( "\n\n" );

    // Write vertices
    const MeshVertex* vertices = reinterpret_cast<const MeshVertex*>( verticesData );
    for (uint32_t i = 0; i < vertexCount; ++i)
    {
        const MeshVertex& v = vertices[i];
        objBuilder.appendFormat( "v {} {} {}\n", v.position[0], v.position[1], v.position[2] );
    }

    // Write UVs
    for (uint32_t i = 0; i < vertexCount; ++i)
    {
        const MeshVertex& v = vertices[i];
        objBuilder.appendFormat( "vt {} {}\n", v.uv[0], 1.0f - v.uv[1] ); // Flip V back
    }

    // Write normals
    for (uint32_t i = 0; i < vertexCount; ++i)
    {
        const MeshVertex& v = vertices[i];
        objBuilder.appendFormat( "vn {} {} {}\n", v.normal[0], v.normal[1], v.normal[2] );
    }

    objBuilder.append( "\n" );

    // Write faces (1-indexed in OBJ)
    for (uint32_t i = 0; i < indexCount; i += 3)
    {
        if (i + 2 < indexCount)
        {
            uint32_t i0 = indices[i] + 1;
            uint32_t i1 = indices[i + 1] + 1;
            uint32_t i2 = indices[i + 2] + 1;
            // OBJ face format: v/vt/vn
            objBuilder.appendFormat( "f {}/{}/{} {}/{}/{} {}/{}/{}\n", 
                i0, i0, i0, i1, i1, i1, i2, i2, i2 );
        }
    }

    // Write to temp file then use VFS atomic write
    SIRString tempPathStr = SIRStringOps::format( "{}.tmp", destPath );
    
    // We need to write to a temp file since string builder doesn't directly support VFS
    SIRPlatformFile tempFile;
    SIRFileResult openResult = tempFile.open( tempPathStr.c_str(), 
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | 
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | 
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) );
    
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::WriteFailed;

    uint64_t bytesWritten = 0;
    SIRFileResult writeResult = tempFile.write( objBuilder.c_str(), objBuilder.size(), &bytesWritten );
    tempFile.close();

    if ( writeResult != SIRFileResult::FileOk || bytesWritten != objBuilder.size() )
    {
        SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    // Read temp file and write via VFS
    SIRVFSPath vfsTempPath = makeVFSPath( tempPathStr );
    SIRVFSFile *pTempFile = nullptr;
    openResult = pVFS->open( vfsTempPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pTempFile );
    if ( openResult != SIRFileResult::FileOk )
    {
        SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    uint64_t fileSize = 0;
    pTempFile->getSize( &fileSize );
    SIRVector<uint8_t> fileData;
    fileData.resize( static_cast<uint32_t>( fileSize ) );
    uint64_t bytesRead = 0;
    readResult = pTempFile->read( fileData.data(), fileSize, &bytesRead );
    pVFS->close( &pTempFile );
    
    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
    {
        SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
        return SIRAssetResult::WriteFailed;
    }

    SIRVFSPath vfsDestPath = makeVFSPath( destPath );
    SIRVFSPath vfsAtomicTempPath = makeVFSPath( SIRStringOps::format( "{}.sir-tmp", destPath ) );
    
    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsDestPath;
    request.Temporary = vfsAtomicTempPath;
    request.Bytes = SIRSpan<const uint8_t>( fileData.data(), fileData.size() );
    
    SIRVFSResult vfsWriteResult = pVFS->writeAtomically( request );
    
    // Clean up temp file
    SIRPlatformFileSystem::deleteFile( tempPathStr.c_str() );
    
    return ( vfsWriteResult == SIRVFSResult::VfsOk || vfsWriteResult == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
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

SIRAssetResult SIREditorMeshExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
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

    // Read the imported .mesh file
    SIRVector<uint8_t> verticesData;
    uint32_t vertexCount = 0;
    SIRVector<uint32_t> indices;
    uint32_t indexCount = 0;

    SIRAssetResult readResult = readMeshFile( pVFS, rAsset.importedPath, verticesData, vertexCount, indices, indexCount );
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
    if ( ext == ".obj" )
    {
        result = writeOBJToVFS( pVFS, destPath, rAsset.sourcePath, verticesData.data(), vertexCount, indices.data(), indexCount );
    }
    else if ( ext == ".gltf" || ext == ".glb" )
    {
        // fastgltf for glTF/GLB export - placeholder for now
        SIR_LOG_ERROR( "Asset", "glTF/GLB export requires fastgltf writer implementation (pending)" );
        return SIRAssetResult::MissingDependency;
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