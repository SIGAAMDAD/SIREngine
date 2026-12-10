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

#include "Exporters/SIREditorMaterialExporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <cstdint>
#include <cstring>
#include <cctype>

const SIRStringView SIREditorMaterialExporter::s_SupportedExtensions[3] = {
    ".mtl", ".gltf", ".glb"
};

SIREditorMaterialExporter::SIREditorMaterialExporter( void ) noexcept
{
}

SIRAssetType SIREditorMaterialExporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Material;
}

SIRSpan<const SIRStringView> SIREditorMaterialExporter::getSupportedExtensions( void ) const noexcept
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

static SIRAssetResult readMaterialFile( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, SIRVector<uint8_t>& outData )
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

static SIRAssetResult writeMTLToVFS( SIRVirtualFileSystem *pVFS, const SIRStringView& destPath, const SIRString& sourcePath, const uint8_t* materialData, size_t materialSize )
{
    // Parse the binary material data and write MTL format
    struct MaterialHeader
    {
        char magic[8];
        uint32_t version;
        uint32_t nameLen;
    };

    if ( materialSize < sizeof( MaterialHeader ) )
        return SIRAssetResult::InvalidFormat;

    const MaterialHeader* header = reinterpret_cast<const MaterialHeader*>( materialData );
    if ( std::memcmp( header->magic, "SIRMAT", 6 ) != 0 )
        return SIRAssetResult::InvalidFormat;

    const uint8_t* ptr = materialData + sizeof( MaterialHeader );
    const uint8_t* end = materialData + materialSize;

    if ( ptr + header->nameLen > end )
        return SIRAssetResult::InvalidFormat;

    SIRString matName( reinterpret_cast<const char*>( ptr ), header->nameLen );
    ptr += header->nameLen;

    // Parse the rest of the material data
    // For MTL output, we need: Ka, Kd, Ks, Ke, Ns, Ni, d/Tr, illum, map_Kd, map_Ks, map_d, bump, normal, disp, Pr, Pm, Pc, Pcr, aniso, anisor

    if ( ptr + 3 * sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float ambient[3];
    std::memcpy( ambient, ptr, sizeof( ambient ) ); ptr += sizeof( ambient );

    if ( ptr + 3 * sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float diffuse[3];
    std::memcpy( diffuse, ptr, sizeof( diffuse ) ); ptr += sizeof( diffuse );

    if ( ptr + 3 * sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float specular[3];
    std::memcpy( specular, ptr, sizeof( specular ) ); ptr += sizeof( specular );

    if ( ptr + 3 * sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float emission[3];
    std::memcpy( emission, ptr, sizeof( emission ) ); ptr += sizeof( emission );

    if ( ptr + sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float shininess;
    std::memcpy( &shininess, ptr, sizeof( shininess ) ); ptr += sizeof( shininess );

    if ( ptr + sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float ior;
    std::memcpy( &ior, ptr, sizeof( ior ) ); ptr += sizeof( ior );

    if ( ptr + sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    float dissolve;
    std::memcpy( &dissolve, ptr, sizeof( dissolve ) ); ptr += sizeof( dissolve );

    if ( ptr + sizeof( int ) > end ) return SIRAssetResult::InvalidFormat;
    int illum;
    std::memcpy( &illum, ptr, sizeof( illum ) ); ptr += sizeof( illum );

    // PBR properties
    float roughness, metallic, clearcoat_thickness, clearcoat_roughness, anisotropy, anisotropy_rotation, sheen;
    if ( ptr + 7 * sizeof( float ) > end ) return SIRAssetResult::InvalidFormat;
    std::memcpy( &roughness, ptr, sizeof( roughness ) ); ptr += sizeof( roughness );
    std::memcpy( &metallic, ptr, sizeof( metallic ) ); ptr += sizeof( metallic );
    std::memcpy( &clearcoat_thickness, ptr, sizeof( clearcoat_thickness ) ); ptr += sizeof( clearcoat_thickness );
    std::memcpy( &clearcoat_roughness, ptr, sizeof( clearcoat_roughness ) ); ptr += sizeof( clearcoat_roughness );
    std::memcpy( &anisotropy, ptr, sizeof( anisotropy ) ); ptr += sizeof( anisotropy );
    std::memcpy( &anisotropy_rotation, ptr, sizeof( anisotropy_rotation ) ); ptr += sizeof( anisotropy_rotation );
    std::memcpy( &sheen, ptr, sizeof( sheen ) ); ptr += sizeof( sheen );

    // Texture names (length-prefixed strings)
    auto readString = [&]() -> SIRString
    {
        if ( ptr + sizeof( uint32_t ) > end ) return SIRString();
        uint32_t len;
        std::memcpy( &len, ptr, sizeof( len ) ); ptr += sizeof( len );
        if ( len == 0 ) return SIRString();
        if ( ptr + len > end ) return SIRString();
        SIRString str( reinterpret_cast<const char*>( ptr ), len );
        ptr += len;
        return str;
    };

    SIRString ambient_texname = readString();
    SIRString diffuse_texname = readString();
    SIRString specular_texname = readString();
    SIRString normal_texname = readString();
    SIRString bump_texname = readString();
    SIRString displacement_texname = readString();
    SIRString roughness_texname = readString();
    SIRString metallic_texname = readString();
    SIRString sheen_texname = readString();
    SIRString clearcoat_texname = readString();
    SIRString transmission_texname = readString();

    // Build MTL content
    SIRStringBuilder mtlBuilder;
    mtlBuilder.appendFormat( "# Exported from SIREngine asset system\n" );
    mtlBuilder.appendFormat( "# Source: {}\n", sourcePath );
    mtlBuilder.appendFormat( "newmtl {}\n", matName );
    mtlBuilder.appendFormat( "Ka {} {} {}\n", ambient[0], ambient[1], ambient[2] );
    mtlBuilder.appendFormat( "Kd {} {} {}\n", diffuse[0], diffuse[1], diffuse[2] );
    mtlBuilder.appendFormat( "Ks {} {} {}\n", specular[0], specular[1], specular[2] );
    mtlBuilder.appendFormat( "Ke {} {} {}\n", emission[0], emission[1], emission[2] );
    mtlBuilder.appendFormat( "Ns {}\n", shininess );
    mtlBuilder.appendFormat( "Ni {}\n", ior );
    mtlBuilder.appendFormat( "d {}\n", dissolve );
    mtlBuilder.appendFormat( "Tr {}\n", 1.0f - dissolve );
    mtlBuilder.appendFormat( "illum {}\n", illum );

    if ( !ambient_texname.empty() ) mtlBuilder.appendFormat( "map_Ka {}\n", ambient_texname );
    if ( !diffuse_texname.empty() ) mtlBuilder.appendFormat( "map_Kd {}\n", diffuse_texname );
    if ( !specular_texname.empty() ) mtlBuilder.appendFormat( "map_Ks {}\n", specular_texname );
    if ( !normal_texname.empty() ) mtlBuilder.appendFormat( "map_Bump {}\n", normal_texname ); // normal map
    if ( !bump_texname.empty() ) mtlBuilder.appendFormat( "bump {}\n", bump_texname );
    if ( !displacement_texname.empty() ) mtlBuilder.appendFormat( "disp {}\n", displacement_texname );
    if ( !roughness_texname.empty() ) mtlBuilder.appendFormat( "Pr {}\n", roughness_texname );
    if ( !metallic_texname.empty() ) mtlBuilder.appendFormat( "Pm {}\n", metallic_texname );
    if ( !clearcoat_texname.empty() ) mtlBuilder.appendFormat( "Pc {}\n", clearcoat_texname );
    if ( !transmission_texname.empty() ) mtlBuilder.appendFormat( "Pcr {}\n", transmission_texname );
    if ( !sheen_texname.empty() ) mtlBuilder.appendFormat( "Ps {}\n", sheen_texname );

    mtlBuilder.appendFormat( "Pr {}\n", roughness );
    mtlBuilder.appendFormat( "Pm {}\n", metallic );
    mtlBuilder.appendFormat( "Pc {}\n", clearcoat_thickness );
    mtlBuilder.appendFormat( "Pcr {}\n", clearcoat_roughness );
    mtlBuilder.appendFormat( "aniso {}\n", anisotropy );
    mtlBuilder.appendFormat( "anisor {}\n", anisotropy_rotation );

    // Write to temp file then use VFS atomic write
    SIRString tempPathStr = SIRStringOps::format( "{}.tmp", destPath );
    
    SIRPlatformFile tempFile;
    SIRFileResult openResult = tempFile.open( tempPathStr.c_str(), 
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | 
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) | 
        static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ) );
    
    if ( openResult != SIRFileResult::FileOk )
        return SIRAssetResult::WriteFailed;

    uint64_t bytesWritten = 0;
    SIRFileResult writeResult = tempFile.write( mtlBuilder.c_str(), mtlBuilder.size(), &bytesWritten );
    tempFile.close();

    if ( writeResult != SIRFileResult::FileOk || bytesWritten != mtlBuilder.size() )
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
    SIRFileResult readResult = pTempFile->read( fileData.data(), fileSize, &bytesRead );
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

SIRAssetResult SIREditorMaterialExporter::exportAsset( const SIREditorAssetInfo& rAsset, const SIRStringView& rDestination )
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

    // Read the imported material data
    SIRVector<uint8_t> materialData;
    SIRAssetResult readResult = readMaterialFile( pVFS, rAsset.importedPath, materialData );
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
    if ( ext == ".mtl" )
    {
        result = writeMTLToVFS( pVFS, destPath, rAsset.sourcePath, materialData.data(), materialData.size() );
    }
    else if ( ext == ".gltf" || ext == ".glb" )
    {
        // fastgltf for glTF/GLB export - placeholder for now
        SIR_LOG_ERROR( "Asset", "glTF/GLB material export requires fastgltf writer implementation (pending)" );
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