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
#include <Core/Strings/SIRStringView.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Strings/SIRString.h>
#include <Core/Memory/Pointers/SIRUniquePtr.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/Files/SIRVFSFile.h>

static uint8_t getImporterPriority( SIRAssetType type ) noexcept
{
	switch ( type ) {
	case SIRAssetType::Shader:
		return 0;
	case SIRAssetType::Geometry:
		return 1;
	case SIRAssetType::Material:
		return 2;
	case SIRAssetType::Texture:
		return 3;
	case SIRAssetType::Animation:
		return 4;
	case SIRAssetType::Skeleton:
		return 5;
	case SIRAssetType::Audio:
		return 6;
	case SIRAssetType::Font:
		return 7;
	case SIRAssetType::Script:
		return 8;
	case SIRAssetType::Scene:
		return 9;
	default:
		return std::numeric_limits<uint8_t>::max();
	}
}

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
	for ( size_t i = 0; i < str.getSize(); i++ ) {
		char& c = str[i];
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

SIREditorAssetManager::SIREditorAssetManager( void ) noexcept
{
}

SIREditorAssetManager::~SIREditorAssetManager() noexcept
{
}

SIRAssetResult SIREditorAssetManager::initialize( void ) noexcept
{
	if ( m_bInitialized ) {
		return SIRAssetResult::Success;
	}

	SIRAssetResult result = m_Registry.initialize();
	if ( result != SIRAssetResult::Success ) {
		return result;
	}
	SIREditorAssetHandlerRegistry::registerBuiltins();

	SIRVector<SIRUniquePtr<SIREditorAssetImporter>> importers;
	for ( const SIREditorAssetHandlerRegistry::ImporterFactoryEntry *pEntry = SIREditorAssetHandlerRegistry::getImporterFactories(); pEntry != nullptr;
		pEntry = pEntry->pNext ) {
		SIRUniquePtr<SIREditorAssetImporter> importer = pEntry->pFactory();
		if ( importer == nullptr || !importers.push_back( static_cast<SIRUniquePtr<SIREditorAssetImporter>&&>( importer ) ) ) {
			m_Registry.shutdown();
			return SIRAssetResult::OutOfMemory;
		}
	}
	for ( uint32_t i = 1; i < importers.size(); i++ ) {
		SIRUniquePtr<SIREditorAssetImporter> importer = static_cast<SIRUniquePtr<SIREditorAssetImporter>&&>( importers[i] );
		const uint8_t nPriority = getImporterPriority( importer->getAssetType() );
		uint32_t j = i;
		while ( j > 0 && getImporterPriority( importers[j - 1]->getAssetType() ) > nPriority ) {
			importers[j] = static_cast<SIRUniquePtr<SIREditorAssetImporter>&&>( importers[j - 1] );
			j--;
		}
		importers[j] = static_cast<SIRUniquePtr<SIREditorAssetImporter>&&>( importer );
	}
	for ( uint32_t i = 0; i < importers.size(); i++ ) {
		SIRAssetResult registerResult = registerImporter( static_cast<SIRUniquePtr<SIREditorAssetImporter>&&>( importers[i] ) );
		if ( registerResult != SIRAssetResult::Success ) {
			shutdown();
			return registerResult;
		}
	}

	for ( const SIREditorAssetHandlerRegistry::ExporterFactoryEntry *pEntry = SIREditorAssetHandlerRegistry::getExporterFactories(); pEntry != nullptr;
		pEntry = pEntry->pNext ) {
		SIRAssetResult registerResult = registerExporter( pEntry->pFactory() );
		if ( registerResult != SIRAssetResult::Success ) {
			shutdown();
			return registerResult;
		}
	}

	m_bInitialized = true;

	return SIRAssetResult::Success;
}

void SIREditorAssetManager::shutdown( void ) noexcept
{
	m_Registry.saveCache();
	m_ImportDispatch.clear();
	m_ExportDispatch.clear();
	m_Importers.clear();
	m_Exporters.clear();
	m_bInitialized = false;

	m_Registry.shutdown();
}

SIRAssetResult SIREditorAssetManager::registerImporter( SIRUniquePtr<SIREditorAssetImporter> pImporter ) noexcept
{
	if ( pImporter == nullptr )
		return SIRAssetResult::InvalidArgument;

	if ( !m_Importers.push_back( static_cast<SIRUniquePtr<SIREditorAssetImporter>&&>( pImporter ) ) )
		return SIRAssetResult::OutOfMemory;
	registerImporterReference( *m_Importers[m_Importers.size() - 1] );
	return SIRAssetResult::Success;
}

SIRAssetResult SIREditorAssetManager::registerExporter( SIRUniquePtr<SIREditorAssetExporter> pExporter ) noexcept
{
	if ( pExporter == nullptr )
		return SIRAssetResult::InvalidArgument;

	if ( !m_Exporters.push_back( static_cast<SIRUniquePtr<SIREditorAssetExporter>&&>( pExporter ) ) )
		return SIRAssetResult::OutOfMemory;

	registerExporterReference( *m_Exporters[m_Exporters.size() - 1] );
	return SIRAssetResult::Success;
}

void SIREditorAssetManager::registerImporterReference( SIREditorAssetImporter& rImporter )
{
	SIRAssetType type = rImporter.getAssetType();
	SIRSpan<const SIRStringView> extensions = rImporter.getSupportedExtensions();
	uint32_t nExtCount = static_cast<uint32_t>( extensions.size() );

	for ( uint32_t i = 0; i < nExtCount; i++ ) {
		const SIRStringView& ext = extensions[i];
		SIRString normalizedExt = ext;
		SIRStringOps::toLowerInPlace( normalizedExt );
		if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
			normalizedExt = "." + normalizedExt;
		}

		SIREditorImportDispatchEntry entry{ type, &rImporter };
		bool result = m_ImportDispatch.insert( normalizedExt, entry );
		if ( !result ) {
			SIR_LOG_WARNING( "Asset", "Duplicate importer registration for extension: {}", normalizedExt );
		}
	}
}

void SIREditorAssetManager::registerExporterReference( SIREditorAssetExporter& rExporter )
{
	SIRAssetType type = rExporter.getAssetType();
	SIRSpan<const SIRStringView> extensions = rExporter.getSupportedExtensions();
	uint32_t nExtCount = static_cast<uint32_t>( extensions.size() );

	for ( uint32_t i = 0; i < nExtCount; i++ ) {
		const SIRStringView& ext = extensions[i];
		SIRString normalizedExt = ext;
		SIRStringOps::toLowerInPlace( normalizedExt );
		if ( !normalizedExt.empty() && normalizedExt[0] != '.' ) {
			normalizedExt = "." + normalizedExt;
		}

		SIREditorExportDispatchEntry entry{ type, normalizedExt, &rExporter };
		SIRString key = SIRStringOps::format( "{}:{}", static_cast<uint16_t>( type ), normalizedExt );
		bool result = m_ExportDispatch.insert( key, entry );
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
	SIREditorImportDispatchEntry *it = m_ImportDispatch.find( normalizedExt );
	if ( it == nullptr )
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

	SIREditorImportDispatchEntry *it = m_ImportDispatch.find( normalizedExt );
	if ( it == nullptr )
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
	SIREditorExportDispatchEntry *it = m_ExportDispatch.find( key );
	if ( it == nullptr )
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
	SIREditorImportDispatchEntry *it = m_ImportDispatch.find( normalizedExt );
	if ( it != nullptr && it->eType != assetInfo->asset.eType )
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
