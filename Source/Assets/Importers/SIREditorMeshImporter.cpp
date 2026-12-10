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

#include "Importers/SIREditorMeshImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Math/SIRVec3.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Mesh/SIRMeshTypes.h>
#include <Assets/Offline/SIRMeshCooker.h>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <cmath>
#include <limits>

// meshoptimizer implementation
#define MESHOPTIMIZER_IMPLEMENTATION
#include <ThirdParty/meshoptimizer/meshoptimizer.h>

const SIRStringView SIREditorMeshImporter::s_SupportedExtensions[4] = {
    ".obj", ".fbx", ".gltf", ".glb"
};

SIREditorMeshImporter::SIREditorMeshImporter( void ) noexcept
{
}

SIRAssetType SIREditorMeshImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Geometry;
}

SIRSpan<const SIRStringView> SIREditorMeshImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 4);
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

static SIRAssetResult readSourceFile( SIRVirtualFileSystem *pVFS, const SIRStringView& sourcePath, SIRString& outContent )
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

    outContent.resize( static_cast<size_t>( fileSize ) + 1 );
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( outContent.data(), fileSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    outContent[fileSize] = '\0';
    return SIRAssetResult::Success;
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

static SIRAssetResult writeCookedMesh( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const SIRCookedMesh& cookedMesh )
{
    SIRVFSPath vfsImportedPath = makeVFSPath( importedPath );
    
    // Ensure directory exists
    SIRString dirPath = SIRStringOps::getDirectoryPath( importedPath );
    SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
    SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
    if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
        return SIRAssetResult::WriteFailed;

    // Serialize cooked mesh to bytes
    SIRVector<uint8_t> outputData;
    
    // Write header
    struct MeshFileHeader
    {
        char magic[8];      // "SIRMESH"
        uint32_t version;   // 1
        uint32_t vertexCount;
        uint32_t indexCount;
        float boundsMin[3];
        float boundsMax[3];
        uint32_t reserved[4];
    };

    MeshFileHeader header;
    std::memcpy( header.magic, "SIRMESH", 8 );
    header.version = 1;
    header.vertexCount = cookedMesh.m_header.nVertexCount;
    header.indexCount = cookedMesh.m_header.nIndexCount;
    header.boundsMin[0] = cookedMesh.m_header.boundsMin.x;
    header.boundsMin[1] = cookedMesh.m_header.boundsMin.y;
    header.boundsMin[2] = cookedMesh.m_header.boundsMin.z;
    header.boundsMax[0] = cookedMesh.m_header.boundsMax.x;
    header.boundsMax[1] = cookedMesh.m_header.boundsMax.y;
    header.boundsMax[2] = cookedMesh.m_header.boundsMax.z;
    std::memset( header.reserved, 0, sizeof( header.reserved ) );

    size_t headerSize = sizeof( header );
    size_t vertexDataSize = cookedMesh.m_payload.size();
    
    outputData.resize( headerSize + vertexDataSize );
    std::memcpy( outputData.data(), &header, headerSize );
    if ( !cookedMesh.m_payload.empty() ) {
        std::memcpy( outputData.data() + headerSize, cookedMesh.m_payload.data(), vertexDataSize );
    }

    // Use atomic write
    SIRVFSPath tempPath;
    SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.tmp", importedPath ) );
    if ( tempResult != SIRVFSPathResult::VfsPathOk )
        return SIRAssetResult::InvalidPath;

    SIRVFSAtomicWriteRequest request{};
    request.Destination = vfsImportedPath;
    request.Temporary = tempPath;
    request.Bytes = SIRSpan<const uint8_t>( outputData.data(), outputData.size() );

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

struct OBJVertex
{
    float x, y, z;
};

struct OBJUV
{
    float u, v;
};

struct OBJNormal
{
    float x, y, z;
};

struct OBJFaceVertex
{
    int vIdx = -1;
    int vtIdx = -1;
    int vnIdx = -1;
};

struct OBJFace
{
    OBJFaceVertex vertices[3];
    int materialIndex = 0;
};

struct VertexKey
{
    int vIdx;
    int vtIdx;
    int vnIdx;

    bool operator==(const VertexKey& other) const noexcept
    {
        return vIdx == other.vIdx && vtIdx == other.vtIdx && vnIdx == other.vnIdx;
    }
};

struct VertexKeyHash
{
    uint32_t operator()(const VertexKey& key) const noexcept
    {
        uint32_t h = static_cast<uint32_t>(key.vIdx + 1);
        h = h * 31 + static_cast<uint32_t>(key.vtIdx + 1);
        h = h * 31 + static_cast<uint32_t>(key.vnIdx + 1);
        return h;
    }
};

static SIRAssetResult importOBJ( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read OBJ file
    SIRString fileContent;
    SIRAssetResult readResult = readSourceFile( pVFS, rAsset.sourcePath, fileContent );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Parse OBJ
    SIRVector<OBJVertex> vertices;
    SIRVector<OBJUV> uvs;
    SIRVector<OBJNormal> normals;
    SIRVector<OBJFace> faces;

    vertices.reserve(1024);
    uvs.reserve(1024);
    normals.reserve(1024);
    faces.reserve(1024);

    const char* ptr = fileContent.c_str();
    const char* end = ptr + fileContent.size();

    while (ptr < end)
    {
        // Skip whitespace
        while (ptr < end && isspace(*ptr)) ++ptr;
        if (ptr >= end) break;

        // Check for comments
        if (*ptr == '#')
        {
            while (ptr < end && *ptr != '\n') ++ptr;
            continue;
        }

        // Parse line type
        if (ptr + 1 < end && ptr[0] == 'v' && ptr[1] == ' ')
        {
            // Vertex position
            ptr += 2;
            OBJVertex v;
            v.x = strtof(ptr, const_cast<char**>(&ptr));
            v.y = strtof(ptr, const_cast<char**>(&ptr));
            v.z = strtof(ptr, const_cast<char**>(&ptr));
            vertices.push_back(v);
        }
        else if (ptr + 2 < end && ptr[0] == 'v' && ptr[1] == 't' && ptr[2] == ' ')
        {
            // UV coordinate
            ptr += 3;
            OBJUV uv;
            uv.u = strtof(ptr, const_cast<char**>(&ptr));
            uv.v = strtof(ptr, const_cast<char**>(&ptr));
            uvs.push_back(uv);
        }
        else if (ptr + 2 < end && ptr[0] == 'v' && ptr[1] == 'n' && ptr[2] == ' ')
        {
            // Normal
            ptr += 3;
            OBJNormal n;
            n.x = strtof(ptr, const_cast<char**>(&ptr));
            n.y = strtof(ptr, const_cast<char**>(&ptr));
            n.z = strtof(ptr, const_cast<char**>(&ptr));
            normals.push_back(n);
        }
        else if (ptr + 1 < end && ptr[0] == 'f' && ptr[1] == ' ')
        {
            // Face
            ptr += 2;
            OBJFace face;
            face.materialIndex = 0;
            int vertexCount = 0;

            while (ptr < end && !isspace(*ptr) && vertexCount < 3)
            {
                OBJFaceVertex fv;
                fv.vIdx = strtol(ptr, const_cast<char**>(&ptr), 10) - 1; // OBJ is 1-indexed
                
                if (ptr < end && *ptr == '/')
                {
                    ++ptr;
                    if (ptr < end && *ptr != '/')
                    {
                        fv.vtIdx = strtol(ptr, const_cast<char**>(&ptr), 10) - 1;
                    }
                    if (ptr < end && *ptr == '/')
                    {
                        ++ptr;
                        if (ptr < end && *ptr != ' ' && *ptr != '\t' && *ptr != '\n' && *ptr != '\r')
                        {
                            fv.vnIdx = strtol(ptr, const_cast<char**>(&ptr), 10) - 1;
                        }
                    }
                }

                face.vertices[vertexCount] = fv;
                ++vertexCount;

                // Skip whitespace
                while (ptr < end && isspace(*ptr)) ++ptr;
            }

            if (vertexCount == 3)
            {
                faces.push_back(face);
            }
            else if (vertexCount > 3)
            {
                // Triangulate polygon (fan triangulation)
                for (int i = 1; i < vertexCount - 1; ++i)
                {
                    OBJFace triFace;
                    triFace.materialIndex = 0;
                    triFace.vertices[0] = face.vertices[0];
                    triFace.vertices[1] = face.vertices[i];
                    triFace.vertices[2] = face.vertices[i + 1];
                    faces.push_back(triFace);
                }
            }
        }
        else
        {
            // Skip unknown line
            while (ptr < end && *ptr != '\n') ++ptr;
        }

        // Skip to next line
        while (ptr < end && *ptr != '\n') ++ptr;
        if (ptr < end) ++ptr;
    }

    if (vertices.empty() || faces.empty())
        return SIRAssetResult::InvalidFormat;

    // Build unique vertex array (resolve v/vt/vn combinations)
    SIRHashMap<VertexKey, uint32_t, VertexKeyHash> vertexMap;
    vertexMap.reserve(faces.size() * 3);

    // Use SIRMeshSourceVertex directly from the mesh cooker
    SIRVector<SIRMeshSourceVertex> meshVertices;
    meshVertices.reserve(faces.size() * 3);

    SIRVector<uint32_t> indices;
    indices.reserve(faces.size() * 3);

    for (const OBJFace& face : faces)
    {
        for (int i = 0; i < 3; ++i)
        {
            const OBJFaceVertex& fv = face.vertices[i];
            
            VertexKey key{ fv.vIdx, fv.vtIdx, fv.vnIdx };
            auto it = vertexMap.find(key);
            uint32_t vertexIndex;

            if (it == vertexMap.end())
            {
                vertexIndex = static_cast<uint32_t>(meshVertices.size());
                vertexMap.insert(key, vertexIndex);

                SIRMeshSourceVertex mv;
                
                // Position
                if (fv.vIdx >= 0 && static_cast<size_t>(fv.vIdx) < vertices.size())
                {
                    mv.szPosition[0] = vertices[fv.vIdx].x;
                    mv.szPosition[1] = vertices[fv.vIdx].y;
                    mv.szPosition[2] = vertices[fv.vIdx].z;
                }
                else
                {
                    mv.szPosition[0] = 0.0f;
                    mv.szPosition[1] = 0.0f;
                    mv.szPosition[2] = 0.0f;
                }

                // UV
                if (fv.vtIdx >= 0 && static_cast<size_t>(fv.vtIdx) < uvs.size())
                {
                    mv.szUV[0] = uvs[fv.vtIdx].u;
                    mv.szUV[1] = 1.0f - uvs[fv.vtIdx].v; // Flip V for typical rendering
                }
                else
                {
                    mv.szUV[0] = 0.0f;
                    mv.szUV[1] = 0.0f;
                }

                // Normal
                if (fv.vnIdx >= 0 && static_cast<size_t>(fv.vnIdx) < normals.size())
                {
                    mv.szNormal[0] = normals[fv.vnIdx].x;
                    mv.szNormal[1] = normals[fv.vnIdx].y;
                    mv.szNormal[2] = normals[fv.vnIdx].z;
                }
                else
                {
                    // Compute face normal as fallback
                    if (meshVertices.size() > 0)
                    {
                        SIRVec3 p0(meshVertices[0].szPosition[0], meshVertices[0].szPosition[1], meshVertices[0].szPosition[2]);
                        SIRVec3 p1(face.vertices[1].vIdx >= 0 ? vertices[face.vertices[1].vIdx].x : 0,
                                   face.vertices[1].vIdx >= 0 ? vertices[face.vertices[1].vIdx].y : 0,
                                   face.vertices[1].vIdx >= 0 ? vertices[face.vertices[1].vIdx].z : 0);
                        SIRVec3 p2(face.vertices[2].vIdx >= 0 ? vertices[face.vertices[2].vIdx].x : 0,
                                   face.vertices[2].vIdx >= 0 ? vertices[face.vertices[2].vIdx].y : 0,
                                   face.vertices[2].vIdx >= 0 ? vertices[face.vertices[2].vIdx].z : 0);
                        
                        SIRVec3 edge1 = p1 - p0;
                        SIRVec3 edge2 = p2 - p0;
                        SIRVec3 normal = SIRVec3::cross(edge1, edge2);
                        float len = normal.length();
                        if (len > 0.0001f)
                        {
                            normal = normal / len;
                        }
                        else
                        {
                            normal = SIRVec3(0, 1, 0);
                        }
                        mv.szNormal[0] = normal.x;
                        mv.szNormal[1] = normal.y;
                        mv.szNormal[2] = normal.z;
                    }
                    else
                    {
                        mv.szNormal[0] = 0.0f;
                        mv.szNormal[1] = 1.0f;
                        mv.szNormal[2] = 0.0f;
                    }
                }

                // Tangent (placeholder - will be computed by meshoptimizer if needed)
                mv.szTangent[0] = 1.0f;
                mv.szTangent[1] = 0.0f;
                mv.szTangent[2] = 0.0f;
                mv.szTangent[3] = 1.0f;

                meshVertices.push_back(mv);
            }
            else
            {
                vertexIndex = *it;
            }

            indices.push_back(vertexIndex);
        }
    }

    if (meshVertices.empty() || indices.empty())
        return SIRAssetResult::InvalidFormat;

    // Optimize vertex cache using meshoptimizer
    meshopt_optimizeVertexCache(indices.data(), indices.data(), static_cast<uint32_t>(indices.size()), static_cast<uint32_t>(meshVertices.size()));

    // Create mesh indexed surface
    SIRMeshIndexedSurface surface;
    surface.spVertices = SIRSpan<const SIRMeshSourceVertex>(meshVertices.data(), static_cast<uint32_t>(meshVertices.size()));
    surface.spIndices = SIRSpan<const uint32_t>(indices.data(), static_cast<uint32_t>(indices.size()));
    surface.iMaterial = 0;
    surface.bLightmapped = false;
    surface.bSkinned = false;

    // Cook the mesh using the existing mesh cooker
    SIRMeshCookSettings settings;
    settings.gridOrigin = SIRVec3(0.0f, 0.0f, 0.0f);
    settings.gridStep = 0.125f;
    settings.nLODCount = 1;
    settings.fLODRatio = 0.5f;
    settings.nMaxMeshletVertices = 64;
    settings.nMaxMeshletTriangles = 124;

    // We need a container allocator - get from VFS or use a default
    const SIRContainerAllocator* pAllocator = SIRContainerAllocator::getDefault();
    
    SIRMeshCooker cooker( pAllocator );
    cooker.configureIndexed( nullptr, nullptr, nullptr, settings );
    
    SIRCookedMesh cookedMesh( pAllocator );
    bool cookResult = cooker.cookIndexed( SIRSpan<const SIRMeshIndexedSurface>( &surface, 1 ), settings, cookedMesh );
    
    if ( !cookResult || !cooker.succeeded() )
    {
        SIR_LOG_ERROR( "Asset", "Mesh cooking failed for {}", rAsset.sourcePath );
        return SIRAssetResult::CompilationFailed;
    }

    // Write cooked mesh
    SIRAssetResult writeResult = writeCookedMesh( pVFS, rAsset.importedPath, cookedMesh );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write companion metadata
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "source={}\nvertex_count={}\nindex_count={}\nmeshlets={}\n", 
        rAsset.sourcePath, meshVertices.size(), indices.size(), cookedMesh.m_meshlets.size() );

    SIRAssetResult metaResult = writeMetaFile( pVFS, rAsset.importedPath, metaBuilder );
    return metaResult;
}

static SIRAssetResult importFBX( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // ufbx implementation would go here
    // Read FBX file using ufbx
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // For now, return unsupported as ufbx appears to be a git submodule without content
    SIR_LOG_ERROR( "Asset", "FBX import requires ufbx library (submodule not initialized)" );
    return SIRAssetResult::MissingDependency;
}

static SIRAssetResult importGLTF( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // fastgltf implementation would go here
    // Read glTF/GLB file using fastgltf
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    SIR_LOG_ERROR( "Asset", "glTF import requires fastgltf library (implementation pending)" );
    return SIRAssetResult::MissingDependency;
}

SIRAssetResult SIREditorMeshImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".obj" )
    {
        return importOBJ( pVFS, rAsset );
    }
    else if ( ext == ".fbx" )
    {
        return importFBX( pVFS, rAsset );
    }
    else if ( ext == ".gltf" || ext == ".glb" )
    {
        return importGLTF( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}