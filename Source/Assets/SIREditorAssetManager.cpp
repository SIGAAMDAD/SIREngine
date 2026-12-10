/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include "SIREditorAssetManager.h"
#include "SIRAssetRegistry.h"
#include "Importers/SIREditorShaderImporter.h"
#include "Importers/SIREditorMeshImporter.h"
#include "Importers/SIREditorMaterialImporter.h"
#include "Importers/SIREditorTextureImporter.h"
#include "Importers/SIREditorAnimationImporter.h"
#include "Importers/SIREditorSkeletonImporter.h"
#include "Importers/SIREditorAudioImporter.h"
#include "Importers/SIREditorFontImporter.h"
#include "Importers/SIREditorScriptImporter.h"
#include "Importers/SIREditorSceneImporter.h"
#include "Exporters/SIREditorShaderExporter.h"
#include "Exporters/SIREditorMeshExporter.h"
#include "Exporters/SIREditorMaterialExporter.h"
#include "Exporters/SIREditorTextureExporter.h"
#include "Exporters/SIREditorAnimationExporter.h"
#include "Exporters/SIREditorSkeletonExporter.h"
#include "Exporters/SIREditorAudioExporter.h"
#include "Exporters/SIREditorFontExporter.h"
#include "Exporters/SIREditorScriptExporter.h"
#include "Exporters/SIREditorSceneExporter.h"
#include <Core/Strings/SIRStringView.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <cstdint>
#include <cctype>

static SIRString getDirectoryPath( const SIRStringView& path )
{
	SIRString result( path.getData(), path.getSize() );
	size_t lastSlash = result.find_last_of( '/' );
	size_t lastBackslash = result.find_last_of( '\\' );
	size_t pos = SIRString::npos;
	if ( lastSlash != SIRString::npos && lastBackslash != SIRString::npos )
		pos = ( lastSlash > lastBackslash ) ? lastSlash : lastBackslash;
	else if ( lastSlash != SIRString::npos )
		pos = lastSlash;
	else if ( lastBackslash != SIRString::npos )
		pos = lastBackslash;

	if ( pos != SIRString::npos )
		result.resize( pos + 1 );
	else
		result.clear();
	return result;
}

static SIRString getFileNameWithoutExtension( const SIRStringView& path )
{
	SIRString result( path.getData(), path.getSize() );
	size_t lastSlash = result.find_last_of( '/' );
	size_t lastBackslash = result.find_last_of( '\\' );
	size_t pos = SIRString::npos;
	if ( lastSlash != SIRString::npos && lastBackslash != SIRString::npos )
		pos = ( lastSlash > lastBackslash ) ? lastSlash : lastBackslash;
	else if ( lastSlash != SIRString::npos )
		pos = lastSlash;
	else if ( lastBackslash != SIRString::npos )
		pos = lastBackslash;

	if ( pos != SIRString::npos )
		result = result.substr( pos + 1 );

	size_t lastDot = result.find_last_of( '.' );
	if ( lastDot != SIRString::npos )
		result.resize( lastDot );

	return result;
}

static void toLowerInPlace( SIRString& str )
{
	for ( char& c : str ) {
		if ( c >= 'A' && c <= 'Z' )
			c = c - 'A' + 'a';
	}
}

static SIRVFSPath makeVFSPath( const SIRStringView& path )
{
	SIRVFSPath vfsPath;
	SIRVFSPathResult result = vfsPath.tryAssign( path );
	SIR_UNUSED( result );
	return vfsPath;
}

SIREditorAssetManager::SIREditorAssetManager( void ) = default;
SIREditorAssetManager::~SIREditorAssetManager( void ) = default;

SIRAssetResult SIREditorAssetManager::initialize( void )
{
	SIRAssetResult result = m_Registry.initialize();
	if ( result != SIRAssetResult::Success )
		return result;

	// Create and register default handlers
	registerDefaultHandlers();
	buildDispatchMaps();

	return SIRAssetResult::Success;
}

void SIREditorAssetManager::shutdown( void )
{
	m_Registry.saveCache();
	m_ImportDispatch.clear();
	m_ExportDispatch.clear();
	m_Registry.shutdown();
}

void SIREditorAssetManager::registerImporter( SIREditorAssetImporter& rImporter )
{
	SIRAssetType type = rImporter.getAssetType();
	SIRSpan<const SIRStringView> extensions = rImporter.getSupportedExtensions();

	for ( const SIRStringView& ext : extensions ) {
		SIRString normalizedExt = ext;
		SIRStringOps::toLowerInPlace( normalizedExt );
		if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
			normalizedExt = "." + normalizedExt;
		}

		SIREditorImportDispatchEntry entry{ type, &rImporter };
		auto result = m_ImportDispatch.insert( normalizedExt, entry );
		if ( !result ) {
			SIR_LOG_WARNING( "Asset", "Duplicate importer registration for extension: {}", normalizedExt );
		}
	}
}

void SIREditorAssetManager::registerExporter( SIREditorAssetExporter& rExporter )
{
	SIRAssetType type = rExporter.getAssetType();
	SIRSpan<const SIRStringView> extensions = rExporter.getSupportedExtensions();

	for ( const SIRStringView& ext : extensions ) {
		SIRString normalizedExt = ext;
		SIRStringOps::toLowerInPlace( normalizedExt );
		if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
			normalizedExt = "." + normalizedExt;
		}

		SIREditorExportDispatchEntry entry{ type, normalizedExt, &rExporter };
		SIRString key = SIRStringOps::format( "{}:{}", static_cast<uint16_t>( type ), normalizedExt );
		auto result = m_ExportDispatch.insert( key, entry );
		if ( !result ) {
			SIR_LOG_WARNING( "Asset", "Duplicate exporter registration for type {} extension: {}", static_cast<uint16_t>( type ), normalizedExt );
		}
	}
}

SIRAssetResult SIREditorAssetManager::importAsset( const SIRStringView& rPath, SIRAssetGUID& rGUID )
{
	if ( rPath.empty() )
		return SIRAssetResult::InvalidPath;

	SIRString normalizedPath = SIRStringOps::normalizePath( rPath );
	SIRStringView ext = SIRStringOps::getExtension( normalizedPath );
	SIRString normalizedExt = ext;
	SIRStringOps::toLowerInPlace( normalizedExt );
	if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
		normalizedExt = "." + normalizedExt;
	}

	// Find importer for this extension
	auto it = m_ImportDispatch.find( normalizedExt );
	if ( it == m_ImportDispatch.end() )
		return SIRAssetResult::ImporterNotFound;

	const SIREditorImportDispatchEntry& entry = *it;

	// Check if asset already registered
	const SIREditorAssetInfo *existing = m_Registry.findAsset( normalizedPath );
	SIRAssetGUID guid;

	if ( existing ) {
		if ( existing->asset.eType != entry.eType )
			return SIRAssetResult::TypeMismatch;
		guid = existing->asset.guid;
	} else {
		// Register new asset
		SIRAssetResult regResult = m_Registry.registerAsset( normalizedPath, entry.eType, guid );
		if ( regResult != SIRAssetResult::Success )
			return regResult;
	}

	// Get asset info for import
	const SIREditorAssetInfo *assetInfo = m_Registry.findAsset( guid );
	if ( !assetInfo )
		return SIRAssetResult::InvalidGUID;

	// Generate candidate imported path
	SIRString candidatePath = SIRStringOps::format( "cache://Imported/{:016x}/{}/asset.ir", static_cast<uint64_t>( guid ), assetInfo->asset.nRevision + 1 );

	// Ensure directory exists
	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	SIRString dirPath = SIRStringOps::getDirectoryPath( candidatePath );
	SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
	SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
	if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
		return SIRAssetResult::WriteFailed;

	// Create a mutable copy for the importer
	SIREditorAssetInfo mutableInfo = *assetInfo;
	mutableInfo.importedPath = candidatePath;

	// Run import
	SIRAssetResult importResult = entry.pImporter->importAsset( mutableInfo );
	if ( importResult != SIRAssetResult::Success ) {
		// Clean up candidate file on failure
		SIRVFSPath vfsCandidatePath = makeVFSPath( candidatePath );
		pVFS->remove( vfsCandidatePath );
		return importResult;
	}

	// Commit the import
	SIRAssetResult commitResult = m_Registry.commitImport( guid, candidatePath, assetInfo->asset.nRevision );
	if ( commitResult != SIRAssetResult::Success ) {
		SIRVFSPath vfsCandidatePath = makeVFSPath( candidatePath );
		pVFS->remove( vfsCandidatePath );
		return commitResult;
	}

	rGUID = guid;
	return SIRAssetResult::Success;
}

SIRAssetResult SIREditorAssetManager::reimportAsset( SIRAssetGUID guid )
{
	const SIREditorAssetInfo *assetInfo = m_Registry.findAsset( guid );
	if ( !assetInfo )
		return SIRAssetResult::InvalidGUID;

	// Find importer for this asset type
	SIRStringView ext = SIRStringOps::getExtension( assetInfo->sourcePath );
	SIRString normalizedExt = ext;
	SIRStringOps::toLowerInPlace( normalizedExt );
	if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
		normalizedExt = "." + normalizedExt;
	}

	auto it = m_ImportDispatch.find( normalizedExt );
	if ( it == m_ImportDispatch.end() )
		return SIRAssetResult::ImporterNotFound;

	const SIREditorImportDispatchEntry& entry = *it;
	if ( entry.eType != assetInfo->asset.eType )
		return SIRAssetResult::TypeMismatch;

	// Generate next revision candidate path
	uint64_t nextRevision = assetInfo->asset.nRevision + 1;
	SIRString candidatePath = SIRStringOps::format( "cache://Imported/{:016x}/{}/asset.ir", static_cast<uint64_t>( guid ), nextRevision );

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Ensure directory exists
	SIRString dirPath = SIRStringOps::getDirectoryPath( candidatePath );
	SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
	SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
	if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
		return SIRAssetResult::WriteFailed;

	// Create mutable copy for importer
	SIREditorAssetInfo mutableInfo = *assetInfo;
	mutableInfo.importedPath = candidatePath;

	// Run import
	SIRAssetResult importResult = entry.pImporter->importAsset( mutableInfo );
	if ( importResult != SIRAssetResult::Success ) {
		// Clean up candidate file on failure
		SIRVFSPath vfsCandidatePath = makeVFSPath( candidatePath );
		pVFS->remove( vfsCandidatePath );
		return importResult;
	}

	// Commit the import with expected revision
	SIRAssetResult commitResult = m_Registry.commitImport( guid, candidatePath, assetInfo->asset.nRevision );
	if ( commitResult != SIRAssetResult::Success ) {
		SIRVFSPath vfsCandidatePath = makeVFSPath( candidatePath );
		pVFS->remove( vfsCandidatePath );
		return commitResult;
	}

	return SIRAssetResult::Success;
}

SIRAssetResult SIREditorAssetManager::exportAsset( SIRAssetGUID guid, const SIRStringView& rDestination )
{
	const SIREditorAssetInfo *assetInfo = m_Registry.findAsset( guid );
	if ( !assetInfo )
		return SIRAssetResult::InvalidGUID;

	if ( assetInfo->importedPath.empty() )
		return SIRAssetResult::NotImported;

	if ( rDestination.empty() )
		return SIRAssetResult::InvalidPath;

	SIRString normalizedDest = SIRStringOps::normalizePath( rDestination );
	SIRStringView ext = SIRStringOps::getExtension( normalizedDest );
	SIRString normalizedExt = ext;
	SIRStringOps::toLowerInPlace( normalizedExt );
	if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
		normalizedExt = "." + normalizedExt;
	}

	// Find exporter for this type and extension
	SIRString key = SIRStringOps::format( "{}:{}", static_cast<uint16_t>( assetInfo->asset.eType ), normalizedExt );
	auto it = m_ExportDispatch.find( key );
	if ( it == m_ExportDispatch.end() )
		return SIRAssetResult::ExporterNotFound;

	const SIREditorExportDispatchEntry& entry = *it;

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Ensure destination directory exists
	SIRString dirPath = SIRStringOps::getDirectoryPath( normalizedDest );
	SIRVFSPath vfsDirPath = makeVFSPath( dirPath );
	SIRVFSResult createDirResult = pVFS->createDirectory( vfsDirPath, true );
	if ( createDirResult != SIRVFSResult::VfsOk && createDirResult != SIRVFSResult::VfsAlreadyExists )
		return SIRAssetResult::WriteFailed;

	// Run export
	SIRAssetResult exportResult = entry.pExporter->exportAsset( *assetInfo, normalizedDest );
	return exportResult;
}

SIRAssetResult SIREditorAssetManager::moveAsset( SIRAssetGUID guid, const SIRStringView& rDestination )
{
	const SIREditorAssetInfo *assetInfo = m_Registry.findAsset( guid );
	if ( !assetInfo )
		return SIRAssetResult::InvalidGUID;

	if ( rDestination.empty() )
		return SIRAssetResult::InvalidPath;

	SIRString normalizedDest = SIRStringOps::normalizePath( rDestination );
	SIRStringView ext = SIRStringOps::getExtension( normalizedDest );
	SIRString normalizedExt = ext;
	SIRStringOps::toLowerInPlace( normalizedExt );
	if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
		normalizedExt = "." + normalizedExt;
	}

	// Check if destination already exists
	if ( m_Registry.findAsset( normalizedDest ) )
		return SIRAssetResult::AlreadyExists;

	// Check extension compatibility with asset type
	auto it = m_ImportDispatch.find( normalizedExt );
	if ( it != m_ImportDispatch.end() && ( *it ).eType != assetInfo->asset.eType )
		return SIRAssetResult::TypeMismatch;

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Move source file
	SIRVFSPath srcPath = makeVFSPath( SIRStringOps::format( "project://{}", assetInfo->sourcePath ) );
	SIRVFSPath destPath = makeVFSPath( SIRStringOps::format( "project://{}", normalizedDest ) );
	SIRVFSResult moveResult = pVFS->rename( srcPath, destPath );
	if ( moveResult != SIRVFSResult::VfsOk )
		return SIRAssetResult::WriteFailed;

	// Move metadata file
	SIRVFSPath oldMetaPath = makeVFSPath( SIRStringOps::format( "project://{}.meta", assetInfo->sourcePath ) );
	SIRVFSPath newMetaPath = makeVFSPath( SIRStringOps::format( "project://{}.meta", normalizedDest ) );
	moveResult = pVFS->rename( oldMetaPath, newMetaPath );
	if ( moveResult != SIRVFSResult::VfsOk ) {
		// Attempt rollback
		pVFS->rename( destPath, srcPath );
		return SIRAssetResult::WriteFailed;
	}

	// Update registry
	SIRAssetResult updateResult = m_Registry.updateAssetPath( guid, normalizedDest );
	if ( updateResult != SIRAssetResult::Success ) {
		// Attempt rollback
		pVFS->rename( destPath, srcPath );
		pVFS->rename( newMetaPath, oldMetaPath );
		// Rebuild registry from actual files
		m_Registry.rebuildCache();
		return updateResult;
	}

	return SIRAssetResult::Success;
}

SIRAssetResult SIREditorAssetManager::duplicateAsset( SIRAssetGUID guid, const SIRStringView& rDestination, SIRAssetGUID& rNewGUID )
{
	const SIREditorAssetInfo *assetInfo = m_Registry.findAsset( guid );
	if ( !assetInfo )
		return SIRAssetResult::InvalidGUID;

	if ( rDestination.empty() )
		return SIRAssetResult::InvalidPath;

	SIRString normalizedDest = SIRStringOps::normalizePath( rDestination );

	// Check if destination already exists
	if ( m_Registry.findAsset( normalizedDest ) )
		return SIRAssetResult::AlreadyExists;

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Copy source file
	SIRVFSPath srcPath = makeVFSPath( SIRStringOps::format( "project://{}", assetInfo->sourcePath ) );
	SIRVFSPath destPath = makeVFSPath( SIRStringOps::format( "project://{}", normalizedDest ) );

	SIRVFSFile *pSrcFile = nullptr;
	SIRFileResult openSrc = pVFS->open( srcPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pSrcFile );
	if ( openSrc != SIRFileResult::FileOk )
		return SIRAssetResult::ReadFailed;

	SIRVFSFile *pDstFile = nullptr;
	SIRFileResult openDst = pVFS->open(
		destPath,
		static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) |
			static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ),
		&pDstFile
	);
	if ( openDst != SIRFileResult::FileOk ) {
		pVFS->close( &pSrcFile );
		return SIRAssetResult::WriteFailed;
	}

	uint8_t buffer[8192];
	uint64_t bytesRead = 0, bytesWritten = 0;
	while ( true ) {
		SIRFileResult readResult = pSrcFile->read( buffer, sizeof( buffer ), &bytesRead );
		if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile ) {
			pVFS->close( &pSrcFile );
			pVFS->close( &pDstFile );
			pVFS->remove( destPath );
			return SIRAssetResult::ReadFailed;
		}
		if ( bytesRead == 0 )
			break;

		SIRFileResult writeResult = pDstFile->write( buffer, bytesRead, &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != bytesRead ) {
			pVFS->close( &pSrcFile );
			pVFS->close( &pDstFile );
			pVFS->remove( destPath );
			return SIRAssetResult::WriteFailed;
		}
	}

	pVFS->close( &pSrcFile );
	pVFS->close( &pDstFile );

	// Register new asset with fresh GUID
	SIRAssetResult regResult = m_Registry.registerAsset( normalizedDest, assetInfo->asset.eType, rNewGUID );
	if ( regResult != SIRAssetResult::Success ) {
		pVFS->remove( destPath );
		return regResult;
	}

	// Import the new asset
	SIRAssetResult importResult = importAsset( normalizedDest, rNewGUID );
	if ( importResult != SIRAssetResult::Success ) {
		// Leave at revision 0 for retry
		return importResult;
	}

	return SIRAssetResult::Success;
}

SIRAssetResult SIREditorAssetManager::deleteAsset( SIRAssetGUID guid )
{
	const SIREditorAssetInfo *assetInfo = m_Registry.findAsset( guid );
	if ( !assetInfo )
		return SIRAssetResult::InvalidGUID;

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Delete source file
	SIRVFSPath srcPath = makeVFSPath( SIRStringOps::format( "project://{}", assetInfo->sourcePath ) );
	SIRVFSResult deleteSrc = pVFS->remove( srcPath );
	if ( deleteSrc != SIRVFSResult::VfsOk )
		return SIRAssetResult::WriteFailed;

	// Delete metadata file
	SIRVFSPath metaPath = makeVFSPath( SIRStringOps::format( "project://{}.meta", assetInfo->sourcePath ) );
	SIRVFSResult deleteMeta = pVFS->remove( metaPath );
	if ( deleteMeta != SIRVFSResult::VfsOk ) {
		// Source already deleted, reconcile registry
		m_Registry.rebuildCache();
		return SIRAssetResult::WriteFailed;
	}

	// Clean imported data on best-effort basis
	if ( !assetInfo->importedPath.empty() ) {
		SIRString importedDir = SIRStringOps::getDirectoryPath( assetInfo->importedPath );
		SIRVFSPath vfsImportedDir = makeVFSPath( importedDir );
		pVFS->remove( vfsImportedDir );
	}

	// Unregister from registry
	SIRAssetResult unregResult = m_Registry.unregisterAsset( guid );
	if ( unregResult != SIRAssetResult::Success ) {
		// Reconcile registry with surviving files
		m_Registry.rebuildCache();
	}

	return unregResult;
}

const SIRAssetRegistry& SIREditorAssetManager::getRegistry( void ) const noexcept
{
	return m_Registry;
}

void SIREditorAssetManager::registerDefaultHandlers( void )
{
	// Shader handlers
	m_ShaderImporter = std::make_unique<SIREditorShaderImporter>();
	m_ShaderExporter = std::make_unique<SIREditorShaderExporter>();
	registerImporter( *m_ShaderImporter );
	registerExporter( *m_ShaderExporter );

	// Mesh handlers
	m_MeshImporter = std::make_unique<SIREditorMeshImporter>();
	m_MeshExporter = std::make_unique<SIREditorMeshExporter>();
	registerImporter( *m_MeshImporter );
	registerExporter( *m_MeshExporter );

	// Remaining skeletal handlers
	m_MaterialImporter = std::make_unique<SIREditorMaterialImporter>();
	m_MaterialExporter = std::make_unique<SIREditorMaterialExporter>();
	registerImporter( *m_MaterialImporter );
	registerExporter( *m_MaterialExporter );

	m_TextureImporter = std::make_unique<SIREditorTextureImporter>();
	m_TextureExporter = std::make_unique<SIREditorTextureExporter>();
	registerImporter( *m_TextureImporter );
	registerExporter( *m_TextureExporter );

	m_AnimationImporter = std::make_unique<SIREditorAnimationImporter>();
	m_AnimationExporter = std::make_unique<SIREditorAnimationExporter>();
	registerImporter( *m_AnimationImporter );
	registerExporter( *m_AnimationExporter );

	m_SkeletonImporter = std::make_unique<SIREditorSkeletonImporter>();
	m_SkeletonExporter = std::make_unique<SIREditorSkeletonExporter>();
	registerImporter( *m_SkeletonImporter );
	registerExporter( *m_SkeletonExporter );

	m_AudioImporter = std::make_unique<SIREditorAudioImporter>();
	m_AudioExporter = std::make_unique<SIREditorAudioExporter>();
	registerImporter( *m_AudioImporter );
	registerExporter( *m_AudioExporter );

	m_FontImporter = std::make_unique<SIREditorFontImporter>();
	m_FontExporter = std::make_unique<SIREditorFontExporter>();
	registerImporter( *m_FontImporter );
	registerExporter( *m_FontExporter );

	m_ScriptImporter = std::make_unique<SIREditorScriptImporter>();
	m_ScriptExporter = std::make_unique<SIREditorScriptExporter>();
	registerImporter( *m_ScriptImporter );
	registerExporter( *m_ScriptExporter );

	m_SceneImporter = std::make_unique<SIREditorSceneImporter>();
	m_SceneExporter = std::make_unique<SIREditorSceneExporter>();
	registerImporter( *m_SceneImporter );
	registerExporter( *m_SceneExporter );
}

void SIREditorAssetManager::buildDispatchMaps( void )
{
	// Maps are built incrementally in registerImporter/Exporter
	// This is just a placeholder for any additional initialization
}
