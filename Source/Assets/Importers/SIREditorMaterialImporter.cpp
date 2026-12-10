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

#include "Importers/SIREditorMaterialImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <cstdint>
#include <cstring>
#include <cctype>

// tinyobjloader implementation
#define TINYOBJLOADER_IMPLEMENTATION
#include <ThirdParty/tinyobjloader/tiny_obj_loader.h>

// fastgltf - use header-only
#include <ThirdParty/fastgltf/include/fastgltf/core.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/tools.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/types.hpp>
#include <ThirdParty/fastgltf/include/fastgltf/math.hpp>

// ufbx - if available
#include <ThirdParty/ufbx/ufbx.h>

const SIRStringView SIREditorMaterialImporter::s_SupportedExtensions[6] = {
    ".mtl", ".obj", ".gltf", ".glb", ".fbx", ".sbsar"
};

SIREditorMaterialImporter::SIREditorMaterialImporter( void ) noexcept
{
}

SIRAssetType SIREditorMaterialImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Material;
}

SIRSpan<const SIRStringView> SIREditorMaterialImporter::getSupportedExtensions( void ) const noexcept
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

static SIRAssetResult writeMaterialData( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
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

static SIRAssetResult writeMaterialMeta( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const tinyobj::material_t& mat, const SIRString& sourcePath )
{
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "name={}\nsource={}\n", mat.name, sourcePath );

    // Write basic material properties
    metaBuilder.appendFormat( "ka={} {} {}\nkd={} {} {}\nks={} {} {}\nke={} {} {}\n",
        mat.ambient[0], mat.ambient[1], mat.ambient[2],
        mat.diffuse[0], mat.diffuse[1], mat.diffuse[2],
        mat.specular[0], mat.specular[1], mat.specular[2],
        mat.emission[0], mat.emission[1], mat.emission[2] );

    metaBuilder.appendFormat( "ns={}\nni={}\nd={}\ntr={}\nillum={}\n",
        mat.shininess, mat.ior, mat.dissolve, 1.0f - mat.dissolve, mat.illum );

    // Write texture maps
    if ( !mat.ambient_texname.empty() ) metaBuilder.appendFormat( "map_ka={}\n", mat.ambient_texname );
    if ( !mat.diffuse_texname.empty() ) metaBuilder.appendFormat( "map_kd={}\n", mat.diffuse_texname );
    if ( !mat.specular_texname.empty() ) metaBuilder.appendFormat( "map_ks={}\n", mat.specular_texname );
    if ( !mat.emissive_texname.empty() ) metaBuilder.appendFormat( "map_ke={}\n", mat.emissive_texname );
    if ( !mat.normal_texname.empty() ) metaBuilder.appendFormat( "map_normal={}\n", mat.normal_texname );
    if ( !mat.bump_texname.empty() ) metaBuilder.appendFormat( "map_bump={}\n", mat.bump_texname );
    if ( !mat.displacement_texname.empty() ) metaBuilder.appendFormat( "map_disp={}\n", mat.displacement_texname );
    if ( !mat.roughness_texname.empty() ) metaBuilder.appendFormat( "map_pr={}\n", mat.roughness_texname );
    if ( !mat.metallic_texname.empty() ) metaBuilder.appendFormat( "map_pm={}\n", mat.metallic_texname );
    if ( !mat.sheen_texname.empty() ) metaBuilder.appendFormat( "map_sheen={}\n", mat.sheen_texname );
    if ( !mat.clearcoat_texname.empty() ) metaBuilder.appendFormat( "map_clearcoat={}\n", mat.clearcoat_texname );
    if ( !mat.transmission_texname.empty() ) metaBuilder.appendFormat( "map_transmission={}\n", mat.transmission_texname );

    // PBR extensions
    metaBuilder.appendFormat( "pr={}\npm={}\npc={}\npcr={}\nps={}\naniso={}\nanisor={}\n",
        mat.roughness, mat.metallic, mat.clearcoat_thickness, mat.clearcoat_roughness,
        mat.anisotropy, mat.anisotropy_rotation, mat.sheen );

    return writeMetaFile( pVFS, importedPath, metaBuilder );
}

static SIRAssetResult importMTL( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read MTL file content
    SIRString fileContent;
    SIRAssetResult readResult = readSourceFile( pVFS, rAsset.sourcePath, fileContent );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // tinyobjloader can load MTL files from memory
    tinyobj::ObjReaderConfig reader_config;
    reader_config.mtl_search_path = SIRStringOps::getDirectoryPath( rAsset.sourcePath ).c_str();

    tinyobj::ObjReader reader;
    if ( !reader.ParseFromString( fileContent.c_str(), fileContent.size(), reader_config ) )
    {
        if ( !reader.Error().empty() )
        {
            SIR_LOG_ERROR( "Asset", "Failed to parse MTL {}: {}", rAsset.sourcePath, reader.Error() );
        }
        return SIRAssetResult::InvalidFormat;
    }

    if ( !reader.Warning().empty() )
    {
        SIR_LOG_WARNING( "Asset", "MTL parse warning for {}: {}", rAsset.sourcePath, reader.Warning() );
    }

    const auto& materials = reader.GetMaterials();
    if ( materials.empty() )
    {
        SIR_LOG_WARNING( "Asset", "No materials found in MTL {}", rAsset.sourcePath );
        return SIRAssetResult::InvalidFormat;
    }

    // Write each material as a separate record (could be multiple in one MTL)
    for ( const auto& mat : materials )
    {
        // Write material data as binary intermediate format
        SIRString matPath = SIRStringOps::format( "{}_{}.mat", rAsset.importedPath, mat.name );

        // Build material data in memory
        struct MaterialHeader
        {
            char magic[8];      // "SIRMAT"
            uint32_t version;   // 1
            uint32_t nameLen;
        };

        MaterialHeader header;
        std::memcpy( header.magic, "SIRMAT  ", 8 );
        header.version = 1;
        header.nameLen = static_cast<uint32_t>( mat.name.size() );

        // Calculate total size needed
        size_t totalSize = sizeof( header ) + mat.name.size() +
            sizeof( mat.ambient ) + sizeof( mat.diffuse ) + sizeof( mat.specular ) + sizeof( mat.emission ) +
            sizeof( mat.shininess ) + sizeof( mat.ior ) + sizeof( mat.dissolve ) + sizeof( mat.illum ) +
            sizeof( mat.roughness ) + sizeof( mat.metallic ) + sizeof( mat.clearcoat_thickness ) +
            sizeof( mat.clearcoat_roughness ) + sizeof( mat.anisotropy ) + sizeof( mat.anisotropy_rotation ) +
            sizeof( mat.sheen );

        // Add string lengths and data
        auto strSize = []( const std::string& s ) { return sizeof( uint32_t ) + s.size(); };
        totalSize += strSize( mat.ambient_texname ) + strSize( mat.diffuse_texname ) + strSize( mat.specular_texname ) +
            strSize( mat.normal_texname ) + strSize( mat.bump_texname ) + strSize( mat.displacement_texname ) +
            strSize( mat.roughness_texname ) + strSize( mat.metallic_texname ) + strSize( mat.sheen_texname ) +
            strSize( mat.clearcoat_texname ) + strSize( mat.transmission_texname );

        SIRVector<uint8_t> materialData;
        materialData.resize( totalSize );
        uint8_t* ptr = materialData.data();

        // Write header
        std::memcpy( ptr, &header, sizeof( header ) );
        ptr += sizeof( header );

        // Write name
        std::memcpy( ptr, mat.name.c_str(), mat.name.size() );
        ptr += mat.name.size();

        // Write basic properties
        std::memcpy( ptr, mat.ambient, sizeof( mat.ambient ) ); ptr += sizeof( mat.ambient );
        std::memcpy( ptr, mat.diffuse, sizeof( mat.diffuse ) ); ptr += sizeof( mat.diffuse );
        std::memcpy( ptr, mat.specular, sizeof( mat.specular ) ); ptr += sizeof( mat.specular );
        std::memcpy( ptr, mat.emission, sizeof( mat.emission ) ); ptr += sizeof( mat.emission );
        std::memcpy( ptr, &mat.shininess, sizeof( mat.shininess ) ); ptr += sizeof( mat.shininess );
        std::memcpy( ptr, &mat.ior, sizeof( mat.ior ) ); ptr += sizeof( mat.ior );
        std::memcpy( ptr, &mat.dissolve, sizeof( mat.dissolve ) ); ptr += sizeof( mat.dissolve );
        std::memcpy( ptr, &mat.illum, sizeof( mat.illum ) ); ptr += sizeof( mat.illum );

        // Write PBR properties
        std::memcpy( ptr, &mat.roughness, sizeof( mat.roughness ) ); ptr += sizeof( mat.roughness );
        std::memcpy( ptr, &mat.metallic, sizeof( mat.metallic ) ); ptr += sizeof( mat.metallic );
        std::memcpy( ptr, &mat.clearcoat_thickness, sizeof( mat.clearcoat_thickness ) ); ptr += sizeof( mat.clearcoat_thickness );
        std::memcpy( ptr, &mat.clearcoat_roughness, sizeof( mat.clearcoat_roughness ) ); ptr += sizeof( mat.clearcoat_roughness );
        std::memcpy( ptr, &mat.anisotropy, sizeof( mat.anisotropy ) ); ptr += sizeof( mat.anisotropy );
        std::memcpy( ptr, &mat.anisotropy_rotation, sizeof( mat.anisotropy_rotation ) ); ptr += sizeof( mat.anisotropy_rotation );
        std::memcpy( ptr, &mat.sheen, sizeof( mat.sheen ) ); ptr += sizeof( mat.sheen );

        // Write texture map names (length-prefixed strings)
        auto writeString = [&]( const std::string& str )
        {
            uint32_t len = static_cast<uint32_t>( str.size() );
            std::memcpy( ptr, &len, sizeof( len ) );
            ptr += sizeof( len );
            if ( len > 0 )
            {
                std::memcpy( ptr, str.c_str(), len );
                ptr += len;
            }
        };

        writeString( mat.ambient_texname );
        writeString( mat.diffuse_texname );
        writeString( mat.specular_texname );
        writeString( mat.normal_texname );
        writeString( mat.bump_texname );
        writeString( mat.displacement_texname );
        writeString( mat.roughness_texname );
        writeString( mat.metallic_texname );
        writeString( mat.sheen_texname );
        writeString( mat.clearcoat_texname );
        writeString( mat.transmission_texname );

        // Write material data
        SIRAssetResult writeResult = writeMaterialData( pVFS, matPath, materialData.data(), materialData.size() );
        if ( writeResult != SIRAssetResult::Success )
            return writeResult;

        // Write metadata
        SIRAssetResult metaResult = writeMaterialMeta( pVFS, matPath, mat, rAsset.sourcePath );
        if ( metaResult != SIRAssetResult::Success )
            return metaResult;
    }

    return SIRAssetResult::Success;
}

static SIRAssetResult importGLTF( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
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
        // For .gltf, we need to parse the JSON and load external buffers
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

    // Process materials from glTF
    for ( size_t matIdx = 0; matIdx < asset.materials.size(); ++matIdx )
    {
        const auto& mat = asset.materials[matIdx];
        SIRString matName = mat.name.empty() ? SIRStringOps::format( "material_{}", matIdx ) : mat.name;

        // Write material data as binary intermediate format
        SIRString matPath = SIRStringOps::format( "{}_{}.mat", rAsset.importedPath, matName );

        // For glTF materials, we extract PBR metallic-roughness properties
        // Build material data in memory
        struct MaterialHeader
        {
            char magic[8];
            uint32_t version;
            uint32_t nameLen;
        };

        MaterialHeader header;
        std::memcpy( header.magic, "SIRMAT  ", 8 );
        header.version = 1;
        header.nameLen = static_cast<uint32_t>( matName.size() );

        // Calculate size for glTF material data
        // We'll write a simplified format for glTF materials
        size_t totalSize = sizeof( header ) + matName.size() + 
            7 * sizeof( float ) + // baseColorFactor (4) + emissiveFactor (3)
            4 * sizeof( float ) + // metallicFactor, roughnessFactor, occlusionStrength, alphaCutoff
            11 * sizeof( uint32_t ); // texture indices (we'll use -1 for none)

        SIRVector<uint8_t> materialData;
        materialData.resize( totalSize );
        uint8_t* ptr = materialData.data();

        std::memcpy( ptr, &header, sizeof( header ) );
        ptr += sizeof( header );
        std::memcpy( ptr, matName.c_str(), matName.size() );
        ptr += matName.size();

        // Write baseColorFactor (4 floats)
        float baseColorFactor[4] = { 1, 1, 1, 1 };
        if ( mat.pbrData.baseColorFactor.has_value() )
        {
            baseColorFactor[0] = mat.pbrData.baseColorFactor->x();
            baseColorFactor[1] = mat.pbrData.baseColorFactor->y();
            baseColorFactor[2] = mat.pbrData.baseColorFactor->z();
            baseColorFactor[3] = mat.pbrData.baseColorFactor->w();
        }
        std::memcpy( ptr, baseColorFactor, sizeof( baseColorFactor ) );
        ptr += sizeof( baseColorFactor );

        // Write emissiveFactor (3 floats)
        float emissiveFactor[3] = { 0, 0, 0 };
        if ( mat.emissiveFactor.has_value() )
        {
            emissiveFactor[0] = mat.emissiveFactor->x();
            emissiveFactor[1] = mat.emissiveFactor->y();
            emissiveFactor[2] = mat.emissiveFactor->z();
        }
        std::memcpy( ptr, emissiveFactor, sizeof( emissiveFactor ) );
        ptr += sizeof( emissiveFactor );

        // Write metallic/roughness/occlusion/alphaCutoff
        float metallicFactor = mat.pbrData.metallicFactor.value_or( 1.0f );
        float roughnessFactor = mat.pbrData.roughnessFactor.value_or( 1.0f );
        float occlusionStrength = mat.normalTexture.occlusionStrength.value_or( 1.0f );
        float alphaCutoff = mat.alphaCutoff.value_or( 0.5f );
        std::memcpy( ptr, &metallicFactor, sizeof( metallicFactor ) ); ptr += sizeof( metallicFactor );
        std::memcpy( ptr, &roughnessFactor, sizeof( roughnessFactor ) ); ptr += sizeof( roughnessFactor );
        std::memcpy( ptr, &occlusionStrength, sizeof( occlusionStrength ) ); ptr += sizeof( occlusionStrength );
        std::memcpy( ptr, &alphaCutoff, sizeof( alphaCutoff ) ); ptr += sizeof( alphaCutoff );

        // Write texture indices (placeholder -1 for none)
        int32_t texIndex = -1;
        for ( int i = 0; i < 11; ++i )
        {
            std::memcpy( ptr, &texIndex, sizeof( texIndex ) );
            ptr += sizeof( texIndex );
        }

        SIRAssetResult writeResult = writeMaterialData( pVFS, matPath, materialData.data(), materialData.size() );
        if ( writeResult != SIRAssetResult::Success )
            return writeResult;

        // Write metadata
        SIRStringBuilder metaBuilder;
        metaBuilder.appendFormat( "name={}\nsource={}\ngltf_index={}\n", matName, rAsset.sourcePath, matIdx );
        SIRAssetResult metaResult = writeMetaFile( pVFS, matPath, metaBuilder );
        if ( metaResult != SIRAssetResult::Success )
            return metaResult;
    }

    return SIRAssetResult::Success;
}

static SIRAssetResult importFBX( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Read FBX file
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // ufbx implementation would go here
    SIR_LOG_ERROR( "Asset", "FBX material import requires ufbx library (implementation pending)" );
    return SIRAssetResult::MissingDependency;
}

static SIRAssetResult importSBSAR( SIRVirtualFileSystem *pVFS, const SIREditorAssetInfo& rAsset )
{
    // Substance SBSAR import would use Substance Engine/Automation Toolkit
    SIRVector<uint8_t> fileData;
    SIRAssetResult readResult = readSourceFileBinary( pVFS, rAsset.sourcePath, fileData );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    SIR_LOG_ERROR( "Asset", "SBSAR import requires Substance Engine/Automation Toolkit (implementation pending)" );
    return SIRAssetResult::MissingDependency;
}

SIRAssetResult SIREditorMaterialImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    SIRString ext = SIRStringOps::getExtension( rAsset.sourcePath );
    toLowerInPlace( ext );

    // Dispatch based on extension
    if ( ext == ".mtl" )
    {
        return importMTL( pVFS, rAsset );
    }
    else if ( ext == ".obj" )
    {
        // OBJ materials are in MTL files, delegate to MTL importer
        return importMTL( pVFS, rAsset );
    }
    else if ( ext == ".gltf" || ext == ".glb" )
    {
        return importGLTF( pVFS, rAsset );
    }
    else if ( ext == ".fbx" )
    {
        return importFBX( pVFS, rAsset );
    }
    else if ( ext == ".sbsar" )
    {
        return importSBSAR( pVFS, rAsset );
    }

    return SIRAssetResult::UnsupportedFormat;
}