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

#include "Importers/SIREditorShaderImporter.h"
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <slang.h>
#include <slang-com-ptr.h>
#include <cstdint>
#include <cctype>

const SIRStringView SIREditorShaderImporter::s_SupportedExtensions[1] = { ".slang" };

SIREditorShaderImporter::SIREditorShaderImporter( void ) noexcept
{
}

SIRAssetType SIREditorShaderImporter::getAssetType( void ) const noexcept
{
    return SIRAssetType::Shader;
}

SIRSpan<const SIRStringView> SIREditorShaderImporter::getSupportedExtensions( void ) const noexcept
{
    return SIRSpan<const SIRStringView>(s_SupportedExtensions, 1);
}

static SIRString getFileNameWithoutExtension(const SIRStringView& path)
{
    SIRString result(path.getData(), path.getSize());
    size_t lastSlash = result.find_last_of('/');
    size_t lastBackslash = result.find_last_of('\\');
    size_t pos = SIRString::npos;
    if (lastSlash != SIRString::npos && lastBackslash != SIRString::npos)
        pos = (lastSlash > lastBackslash) ? lastSlash : lastBackslash;
    else if (lastSlash != SIRString::npos)
        pos = lastSlash;
    else if (lastBackslash != SIRString::npos)
        pos = lastBackslash;
    
    if (pos != SIRString::npos)
        result = result.substr(pos + 1);
    
    size_t lastDot = result.find_last_of('.');
    if (lastDot != SIRString::npos)
        result.resize(lastDot);
    
    return result;
}

static SIRVFSPath makeVFSPath( const SIRStringView& path )
{
    SIRVFSPath vfsPath;
    SIRVFSPathResult result = vfsPath.tryAssign( path );
    SIR_UNUSED( result );
    return vfsPath;
}

static SIRAssetResult readSourceFile( SIRVirtualFileSystem *pVFS, const SIRStringView& sourcePath, SIRString& outSourceCode )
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

    outSourceCode.resize( static_cast<size_t>( fileSize ) + 1 ); // +1 for null terminator
    uint64_t bytesRead = 0;
    SIRFileResult readResult = pFile->read( outSourceCode.data(), fileSize, &bytesRead );
    pVFS->close( &pFile );

    if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
        return SIRAssetResult::ReadFailed;

    outSourceCode[fileSize] = '\0'; // Ensure null termination for Slang
    return SIRAssetResult::Success;
}

static SIRAssetResult writeIRBlob( SIRVirtualFileSystem *pVFS, const SIRStringView& importedPath, const void *pData, size_t size )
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

SIRAssetResult SIREditorShaderImporter::importAsset( const SIREditorAssetInfo& rAsset )
{
    if ( rAsset.sourcePath.empty() || rAsset.importedPath.empty() )
        return SIRAssetResult::InvalidArgument;

    SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
    if ( pVFS == nullptr )
        return SIRAssetResult::NotInitialized;

    // Read source file
    SIRString sourceCode;
    SIRAssetResult readResult = readSourceFile( pVFS, rAsset.sourcePath, sourceCode );
    if ( readResult != SIRAssetResult::Success )
        return readResult;

    // Derive module name from source path
    SIRString moduleName = getFileNameWithoutExtension( rAsset.sourcePath );
    SIRString normalizedModuleName = moduleName;
    // Replace separators
    for ( char& c : normalizedModuleName )
    {
        if ( c == '/' || c == '\\' || c == '.' )
            c = '_';
    }

    // Create a local Slang session for compilation
    Slang::ComPtr<slang::IGlobalSession> globalSession;
    slang::createGlobalSession( globalSession.writeRef() );

    slang::TargetDesc targets[3]{};
    targets[0].format = SLANG_SPIRV;
    targets[0].profile = globalSession->findProfile( "spirv_4_6" );
    targets[1].format = SLANG_DXIL;
    targets[1].profile = globalSession->findProfile( "sm_6_0" );
    targets[2].format = SLANG_DXBC;
    targets[2].profile = globalSession->findProfile( "sm_5_0" );

    const char* searchPaths[] = { "Shaders/", "Shaders/Common/" };
    slang::SessionDesc sessionDesc{};
    sessionDesc.targets = targets;
    sessionDesc.targetCount = 3;
    sessionDesc.searchPaths = searchPaths;
    sessionDesc.searchPathCount = 2;

    Slang::ComPtr<slang::ISession> session;
    globalSession->createSession( sessionDesc, session.writeRef() );

    // Import source into Slang
    Slang::ComPtr<slang::IBlob> diagnostics = nullptr;
    slang::IModule* pModule = session->loadModuleFromSourceString(
        normalizedModuleName.c_str(), 
        sourceCode.c_str(), 
        diagnostics.writeRef() );

    if ( !pModule )
    {
        if ( diagnostics )
        {
            SIR_LOG_ERROR( "Asset", "Shader compilation failed for {}: {}", rAsset.sourcePath, 
                static_cast<const char*>( diagnostics->getBufferPointer() ) );
        }
        return SIRAssetResult::CompilationFailed;
    }

    // Serialize module to IR blob
    Slang::ComPtr<slang::IBlob> irBlob = nullptr;
    SlangResult serializeResult = pModule->serialize( irBlob.writeRef() );
    if ( SLANG_FAILED( serializeResult ) || !irBlob )
    {
        SIR_LOG_ERROR( "Asset", "Shader IR serialization failed for {}", rAsset.sourcePath );
        return SIRAssetResult::CompilationFailed;
    }

    // Write IR blob to file
    const void* irData = irBlob->getBufferPointer();
    size_t irSize = irBlob->getBufferSize();
    SIRAssetResult writeResult = writeIRBlob( pVFS, rAsset.importedPath, irData, irSize );
    if ( writeResult != SIRAssetResult::Success )
        return writeResult;

    // Write companion metadata file
    SIRStringBuilder metaBuilder;
    metaBuilder.appendFormat( "module={}\nsource={}\n", normalizedModuleName, rAsset.sourcePath );

    SIRAssetResult metaResult = writeMetaFile( pVFS, rAsset.importedPath, metaBuilder );
    if ( metaResult != SIRAssetResult::Success )
        return metaResult;

    return SIRAssetResult::Success;
}