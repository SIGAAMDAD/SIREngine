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

#include "SIRAssetRegistry.h"
#include <Core/Strings/SIRStringView.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Diagnostics/Logging/SIRLogger.h>
#include <Core/Random/SIRRandom.h>
#include <Core/VFS/SIRVirtualFileSystem.h>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/VFS/SIRVFSFile.h>
#include <cstdint>
#include <cstring>

static constexpr uint32_t SIR_ASSET_CACHE_VERSION = 1;
static constexpr const char *SIR_ASSET_CACHE_MAGIC = "SIRASSET";
static constexpr const char *SIR_ASSET_META_EXTENSION = ".meta";

struct SIRAssetCacheHeader
{
	char szMagic[8];
	uint32_t nVersion;
	uint32_t nAssetCount;
};

static SIRVFSPath getCachePath()
{
	SIRVFSPath path;
	SIRVFSPathResult result = path.tryAssign( "cache://AssetCache.bin" );
	SIR_UNUSED( result );
	return path;
}

static SIRVFSPath getTempCachePath()
{
	SIRVFSPath path;
	SIRVFSPathResult result = path.tryAssign( "cache://AssetCache.bin.tmp" );
	SIR_UNUSED( result );
	return path;
}

static SIRVFSPath getMetaPath( const SIRStringView& sourcePath )
{
	SIRVFSPath path;
	SIRVFSPathResult result = path.tryAssign( SIRStringOps::format( "project://{}.meta", sourcePath ) );
	SIR_UNUSED( result );
	return path;
}

SIRAssetResult SIRAssetRegistry::initialize( void )
{
	return loadCache();
}

void SIRAssetRegistry::shutdown( void )
{
	saveCache();
	m_GUIDLookup.clear();
	m_PathLookup.clear();
	m_Assets.clear();
}

SIRAssetResult SIRAssetRegistry::loadCache( void )
{
	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return rebuildCache();

	SIRVFSPath cachePath = getCachePath();
	SIRVFSFile *pFile = nullptr;
	SIRFileResult openResult = pVFS->open( cachePath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
	if ( openResult != SIRFileResult::FileOk ) {
		return rebuildCache();
	}

	SIRAssetCacheHeader header;
	uint64_t bytesRead = 0;
	SIRFileResult readResult = pFile->read( &header, sizeof( header ), &bytesRead );
	if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( header ) ) {
		pVFS->close( &pFile );
		return rebuildCache();
	}

	if ( std::memcmp( header.szMagic, SIR_ASSET_CACHE_MAGIC, 8 ) != 0 || header.nVersion != SIR_ASSET_CACHE_VERSION ) {
		pVFS->close( &pFile );
		return rebuildCache();
	}

	m_Assets.reserve( header.nAssetCount );
	m_GUIDLookup.reserve( header.nAssetCount );
	m_PathLookup.reserve( header.nAssetCount );

	for ( uint32_t i = 0; i < header.nAssetCount; ++i ) {
		SIREditorAssetInfo info;

		uint64_t guidVal = 0;
		readResult = pFile->read( &guidVal, sizeof( guidVal ), &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( guidVal ) ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}
		info.asset.guid = SIRAssetGUID( guidVal );

		uint16_t typeVal = 0;
		readResult = pFile->read( &typeVal, sizeof( typeVal ), &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( typeVal ) ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}
		info.asset.eType = SIRAssetType( typeVal );

		readResult = pFile->read( &info.asset.nRevision, sizeof( info.asset.nRevision ), &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( info.asset.nRevision ) ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}

		uint32_t sourceLen = 0;
		readResult = pFile->read( &sourceLen, sizeof( sourceLen ), &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( sourceLen ) ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}

		info.sourcePath.resize( sourceLen );
		readResult = pFile->read( info.sourcePath.data(), sourceLen, &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != sourceLen ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}

		uint32_t importedLen = 0;
		readResult = pFile->read( &importedLen, sizeof( importedLen ), &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != sizeof( importedLen ) ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}

		info.importedPath.resize( importedLen );
		readResult = pFile->read( info.importedPath.data(), importedLen, &bytesRead );
		if ( readResult != SIRFileResult::FileOk || bytesRead != importedLen ) {
			pVFS->close( &pFile );
			return rebuildCache();
		}

		uint32_t index = static_cast<uint32_t>( m_Assets.size() );
		m_Assets.push_back( std::move( info ) );
		const SIREditorAssetInfo& ref = m_Assets.back();
		m_GUIDLookup.insert( ref.asset.guid, index );
		m_PathLookup.insert( ref.sourcePath, index );
	}

	pVFS->close( &pFile );
	return SIRAssetResult::Success;
}

SIRAssetResult SIRAssetRegistry::saveCache( void )
{
	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	SIRVFSPath cachePath = getCachePath();
	SIRVFSPath tempPath = getTempCachePath();

	SIRVFSFile *pFile = nullptr;
	SIRFileResult openResult = pVFS->open(
		tempPath,
		static_cast<uint32_t>( SIRFileOpenFlag::FileOpenWrite ) | static_cast<uint32_t>( SIRFileOpenFlag::FileOpenCreate ) |
			static_cast<uint32_t>( SIRFileOpenFlag::FileOpenTruncate ),
		&pFile
	);

	if ( openResult != SIRFileResult::FileOk ) {
		return SIRAssetResult::WriteFailed;
	}

	SIRAssetCacheHeader header;
	std::memcpy( header.szMagic, SIR_ASSET_CACHE_MAGIC, 8 );
	header.nVersion = SIR_ASSET_CACHE_VERSION;
	header.nAssetCount = static_cast<uint32_t>( m_Assets.size() );

	uint64_t bytesWritten = 0;
	SIRFileResult writeResult = pFile->write( &header, sizeof( header ), &bytesWritten );
	if ( writeResult != SIRFileResult::FileOk || bytesWritten != sizeof( header ) ) {
		pVFS->close( &pFile );
		return SIRAssetResult::WriteFailed;
	}

	for ( const auto& info : m_Assets ) {
		uint64_t guidVal = static_cast<uint64_t>( info.asset.guid );
		writeResult = pFile->write( &guidVal, sizeof( guidVal ), &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != sizeof( guidVal ) ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}

		uint16_t typeVal = static_cast<uint16_t>( info.asset.eType );
		writeResult = pFile->write( &typeVal, sizeof( typeVal ), &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != sizeof( typeVal ) ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}

		writeResult = pFile->write( &info.asset.nRevision, sizeof( info.asset.nRevision ), &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != sizeof( info.asset.nRevision ) ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}

		uint32_t sourceLen = static_cast<uint32_t>( info.sourcePath.size() );
		writeResult = pFile->write( &sourceLen, sizeof( sourceLen ), &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != sizeof( sourceLen ) ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}

		writeResult = pFile->write( info.sourcePath.c_str(), sourceLen, &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != sourceLen ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}

		uint32_t importedLen = static_cast<uint32_t>( info.importedPath.size() );
		writeResult = pFile->write( &importedLen, sizeof( importedLen ), &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != sizeof( importedLen ) ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}

		writeResult = pFile->write( info.importedPath.c_str(), importedLen, &bytesWritten );
		if ( writeResult != SIRFileResult::FileOk || bytesWritten != importedLen ) {
			pVFS->close( &pFile );
			return SIRAssetResult::WriteFailed;
		}
	}

	pFile->flush();
	pVFS->close( &pFile );

	SIRVFSAtomicWriteRequest request{};
	request.Destination = cachePath;
	request.Temporary = tempPath;
	request.Bytes = SIRSpan<const uint8_t>();
	const SIRVFSResult result = pVFS->writeAtomically( request );
	return ( result == SIRVFSResult::VfsOk || result == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

static SIRAssetResult readMetaFile( SIRVirtualFileSystem *pVFS, const SIRVFSPath& metaPath, SIREditorAssetInfo& outInfo )
{
	SIRVFSFile *pFile = nullptr;
	SIRFileResult openResult = pVFS->open( metaPath, static_cast<uint32_t>( SIRFileOpenFlag::FileOpenRead ), &pFile );
	if ( openResult != SIRFileResult::FileOk )
		return SIRAssetResult::ReadFailed;

	uint64_t fileSize = 0;
	pFile->getSize( &fileSize );
	if ( fileSize == 0 ) {
		pVFS->close( &pFile );
		return SIRAssetResult::CorruptedData;
	}

	SIRString metaContent;
	metaContent.resize( static_cast<size_t>( fileSize ) );
	uint64_t bytesRead = 0;
	SIRFileResult readResult = pFile->read( metaContent.data(), fileSize, &bytesRead );
	pVFS->close( &pFile );

	if ( readResult != SIRFileResult::FileOk && readResult != SIRFileResult::FileEndOfFile )
		return SIRAssetResult::ReadFailed;

	// Parse metadata: GUID|TYPE|REVISION|IMPORTED_PATH
	size_t pos = 0;
	size_t nextPos = metaContent.find( '|', pos );
	if ( nextPos == SIRString::npos )
		return SIRAssetResult::CorruptedData;

	SIRString guidStr = metaContent.substr( pos, nextPos - pos );
	if ( guidStr.size() != 16 )
		return SIRAssetResult::CorruptedData;

	uint64_t guidVal = 0;
	for ( char c : guidStr ) {
		guidVal <<= 4;
		if ( c >= '0' && c <= '9' )
			guidVal |= c - '0';
		else if ( c >= 'a' && c <= 'f' )
			guidVal |= c - 'a' + 10;
		else if ( c >= 'A' && c <= 'F' )
			guidVal |= c - 'A' + 10;
		else
			return SIRAssetResult::CorruptedData;
	}

	pos = nextPos + 1;
	nextPos = metaContent.find( '|', pos );
	if ( nextPos == SIRString::npos )
		return SIRAssetResult::CorruptedData;

	uint32_t typeVal = 0;
	for ( size_t i = pos; i < nextPos; ++i ) {
		char c = metaContent[i];
		if ( c < '0' || c > '9' )
			return SIRAssetResult::CorruptedData;
		typeVal = typeVal * 10 + ( c - '0' );
	}

	pos = nextPos + 1;
	nextPos = metaContent.find( '|', pos );
	if ( nextPos == SIRString::npos )
		return SIRAssetResult::CorruptedData;

	uint64_t revision = 0;
	for ( size_t i = pos; i < nextPos; ++i ) {
		char c = metaContent[i];
		if ( c < '0' || c > '9' )
			return SIRAssetResult::CorruptedData;
		revision = revision * 10 + ( c - '0' );
	}

	pos = nextPos + 1;
	SIRString importedPath = metaContent.substr( pos );

	outInfo.asset.guid = SIRAssetGUID( guidVal );
	outInfo.asset.eType = SIRAssetType( typeVal );
	outInfo.asset.nRevision = revision;
	outInfo.importedPath = importedPath;

	return SIRAssetResult::Success;
}

SIRAssetResult SIRAssetRegistry::rebuildCache( void )
{
	m_GUIDLookup.clear();
	m_PathLookup.clear();
	m_Assets.clear();

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Enumerate project:// for .meta files
	SIRVFSPath projectRoot;
	SIRVFSPathResult result = projectRoot.tryAssignRoot( "project" );
	if ( result != SIRVFSPathResult::VfsPathOk )
		return SIRAssetResult::InvalidPath;

	SIRFileResult enumResult = pVFS->enumerate( projectRoot, []( SIRStringView name, const SIRVFSFileInfo *pInfo, void *pContext ) -> bool {
		SIRAssetRegistry *pRegistry = static_cast<SIRAssetRegistry *>( pContext );
		if ( !pInfo->bRegularFile )
			return true;

		SIRStringView ext = SIRStringOps::getExtension( name );
		if ( ext.size() < 5 || ext.substr( 0, 5 ) != SIR_ASSET_META_EXTENSION )
			return true;

		SIRString sourcePath( name.getData(), name.getSize() - 5 );
		SIRVFSPath metaPath;
		SIRVFSPathResult metaResult = metaPath.tryAssign( SIRStringOps::format( "project://{}.meta", sourcePath ) );
		if ( metaResult != SIRVFSPathResult::VfsPathOk )
			return true;

		SIREditorAssetInfo info;
		SIRAssetResult readResult = readMetaFile( SIRVirtualFileSystem::getSingleton(), metaPath, info );
		if ( readResult != SIRAssetResult::Success )
			return true;

		info.sourcePath = sourcePath;
		SIRString normalizedPath = SIRStringOps::normalizePath( sourcePath );
		uint32_t index = static_cast<uint32_t>( pRegistry->m_Assets.size() );
		pRegistry->m_Assets.push_back( std::move( info ) );
		const SIREditorAssetInfo& ref = pRegistry->m_Assets.back();
		pRegistry->m_GUIDLookup.insert( ref.asset.guid, index );
		pRegistry->m_PathLookup.insert( normalizedPath, index );

		return true;
	}, this );

	if ( enumResult != SIRFileResult::FileOk )
		return SIRAssetResult::ReadFailed;

	return SIRAssetResult::Success;
}

static SIRString normalizePath( const SIRStringView& path )
{
	// Normalize path separators and remove redundant components
	SIRString normalized( path.getData(), path.getSize() );
	// Replace backslashes with forward slashes
	for ( char& c : normalized ) {
		if ( c == '\\' )
			c = '/';
	}
	// Convert to lowercase for case-insensitive lookup
	for ( char& c : normalized ) {
		if ( c >= 'A' && c <= 'Z' )
			c = c - 'A' + 'a';
	}
	return normalized;
}

static SIRAssetResult writeMetaFileAtomic( SIRVirtualFileSystem *pVFS, const SIRVFSPath& metaPath, const SIRString& content )
{
	SIRVFSPath tempPath;
	SIRVFSPathResult tempResult = tempPath.tryAssign( SIRStringOps::format( "{}.tmp", metaPath.getView() ) );
	if ( tempResult != SIRVFSPathResult::VfsPathOk )
		return SIRAssetResult::InvalidPath;

	SIRVFSAtomicWriteRequest request{};
	request.Destination = metaPath;
	request.Temporary = tempPath;
	request.Bytes = SIRSpan<const uint8_t>( reinterpret_cast<const uint8_t *>( content.c_str() ), content.size() );

	const SIRVFSResult result = pVFS->writeAtomically( request );
	return ( result == SIRVFSResult::VfsOk || result == SIRVFSResult::VfsCommittedNotDurable ) ? SIRAssetResult::Success : SIRAssetResult::WriteFailed;
}

SIRAssetResult SIRAssetRegistry::registerAsset( const SIRStringView& rPath, SIRAssetType eType, SIRAssetGUID& rGUID )
{
	if ( rPath.empty() || eType == SIRAssetType::Unknown )
		return SIRAssetResult::InvalidArgument;

	SIRString normalized = normalizePath( rPath );

	// Check if already registered
	auto itPath = m_PathLookup.find( normalized );
	if ( itPath != m_PathLookup.end() ) {
		const SIREditorAssetInfo *existing = &m_Assets[*itPath];
		if ( existing->asset.eType == eType ) {
			rGUID = existing->asset.guid;
			return SIRAssetResult::Success;
		}
		return SIRAssetResult::TypeMismatch;
	}

	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	// Generate unique GUID
	SIRAssetGUID guid = generateGUID();
	while ( m_GUIDLookup.find( guid ) != m_GUIDLookup.end() ) {
		guid = generateGUID();
	}

	SIREditorAssetInfo info;
	info.asset.guid = guid;
	info.asset.eType = eType;
	info.asset.nRevision = 0;
	info.sourcePath = normalized;
	info.importedPath.clear();

	uint32_t index = static_cast<uint32_t>( m_Assets.size() );
	m_Assets.push_back( std::move( info ) );
	const SIREditorAssetInfo& ref = m_Assets.back();
	m_GUIDLookup.insert( ref.asset.guid, index );
	m_PathLookup.insert( normalized, index );

	// Write metadata file
	SIRVFSPath metaPath = getMetaPath( ref.sourcePath );

	SIRStringBuilder builder;
	builder.appendFormat( "{:016x}|{}|{}|{}", static_cast<uint64_t>( guid ), static_cast<uint16_t>( eType ), 0ull, SIRStringView( "" ) );

	SIRAssetResult writeResult = writeMetaFileAtomic( pVFS, metaPath, builder );
	if ( writeResult != SIRAssetResult::Success ) {
		// Rollback
		m_Assets.pop_back();
		m_GUIDLookup.erase( guid );
		m_PathLookup.erase( normalized );
		return writeResult;
	}

	rGUID = guid;
	return SIRAssetResult::Success;
}

SIRAssetResult SIRAssetRegistry::unregisterAsset( SIRAssetGUID guid )
{
	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	auto itGuid = m_GUIDLookup.find( guid );
	if ( itGuid == m_GUIDLookup.end() )
		return SIRAssetResult::NotFound;

	uint32_t index = *itGuid;
	const SIREditorAssetInfo& info = m_Assets[index];

	// Remove metadata file
	SIRVFSPath metaPath = getMetaPath( info.sourcePath );
	SIRVFSResult removeResult = pVFS->remove( metaPath );
	if ( removeResult != SIRVFSResult::VfsOk )
		return SIRAssetResult::WriteFailed;

	// Remove from indices
	m_GUIDLookup.erase( guid );
	m_PathLookup.erase( info.sourcePath );

	// Remove from vector (swap with last)
	uint32_t lastIndex = static_cast<uint32_t>( m_Assets.size() ) - 1;
	if ( index != lastIndex ) {
		m_Assets[index] = std::move( m_Assets[lastIndex] );
		const SIREditorAssetInfo& moved = m_Assets[index];
		m_GUIDLookup[moved.asset.guid] = index;
		m_PathLookup[moved.sourcePath] = index;
	}
	m_Assets.pop_back();

	return SIRAssetResult::Success;
}

SIRAssetResult SIRAssetRegistry::updateAssetPath( SIRAssetGUID guid, const SIRStringView& rPath )
{
	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	auto itGuid = m_GUIDLookup.find( guid );
	if ( itGuid == m_GUIDLookup.end() )
		return SIRAssetResult::InvalidGUID;

	if ( rPath.empty() )
		return SIRAssetResult::InvalidPath;

	SIRString normalized = normalizePath( rPath );

	// Check for path collision
	auto itPath = m_PathLookup.find( normalized );
	if ( itPath != m_PathLookup.end() && *itPath != *itGuid )
		return SIRAssetResult::PathCollision;

	uint32_t index = *itGuid;
	SIREditorAssetInfo& info = m_Assets[index];

	SIRString oldSourcePath = info.sourcePath;
	SIRVFSPath oldMetaPath = getMetaPath( oldSourcePath );
	SIRVFSPath newMetaPath = getMetaPath( normalized );

	// The manager moves the source and sidecar before updating this index.
	SIRVFSResult renameResult = pVFS->rename( oldMetaPath, newMetaPath );
	if ( renameResult != SIRVFSResult::VfsOk ) {
		return SIRAssetResult::WriteFailed;
	}

	m_PathLookup.erase( oldSourcePath );
	info.sourcePath = normalized;
	m_PathLookup.insert( normalized, index );

	return SIRAssetResult::Success;
}

SIRAssetResult SIRAssetRegistry::commitImport( SIRAssetGUID guid, const SIRStringView& rImportedPath, uint64_t nExpectedRevision )
{
	SIRVirtualFileSystem *pVFS = SIRVirtualFileSystem::getSingleton();
	if ( pVFS == nullptr )
		return SIRAssetResult::NotInitialized;

	auto itGuid = m_GUIDLookup.find( guid );
	if ( itGuid == m_GUIDLookup.end() )
		return SIRAssetResult::InvalidGUID;

	uint32_t index = *itGuid;
	SIREditorAssetInfo& info = m_Assets[index];

	if ( info.asset.nRevision != nExpectedRevision )
		return SIRAssetResult::RevisionMismatch;

	SIRString normalizedImported = normalizePath( rImportedPath );
	// Publish the sidecar before changing the in-memory record. A failed write
	// must leave the last successful import visible.
	SIRVFSPath metaPath = getMetaPath( info.sourcePath );
	SIRStringBuilder builder;
	builder.appendFormat(
		"{:016x}|{}|{}|{}", static_cast<uint64_t>( info.asset.guid ), static_cast<uint16_t>( info.asset.eType ), nExpectedRevision + 1, normalizedImported
	);

	SIRAssetResult writeResult = writeMetaFileAtomic( pVFS, metaPath, builder );
	if ( writeResult != SIRAssetResult::Success ) {
		return writeResult;
	}

	info.importedPath = normalizedImported;
	info.asset.nRevision = nExpectedRevision + 1;

	return SIRAssetResult::Success;
}

const SIREditorAssetInfo *SIRAssetRegistry::findAsset( SIRAssetGUID guid ) const noexcept
{
	auto it = m_GUIDLookup.find( guid );
	if ( it == m_GUIDLookup.end() )
		return nullptr;
	return &m_Assets[*it];
}

const SIREditorAssetInfo *SIRAssetRegistry::findAsset( const SIRStringView& rPath ) const noexcept
{
	SIRString normalized = normalizePath( rPath );
	auto it = m_PathLookup.find( normalized );
	if ( it == m_PathLookup.end() )
		return nullptr;
	return &m_Assets[*it];
}

SIRAssetGUID SIRAssetRegistry::getGUID( const SIRStringView& rPath ) const noexcept
{
	SIRString normalized = normalizePath( rPath );
	auto it = m_PathLookup.find( normalized );
	if ( it == m_PathLookup.end() )
		return SIRAssetGUID::Invalid;
	return m_Assets[*it].asset.guid;
}

SIRStringView SIRAssetRegistry::getPath( SIRAssetGUID guid ) const noexcept
{
	auto it = m_GUIDLookup.find( guid );
	if ( it == m_GUIDLookup.end() )
		return SIRStringView();
	return m_Assets[*it].sourcePath;
}

uint32_t SIRAssetRegistry::getAssetCount( void ) const noexcept
{
	return static_cast<uint32_t>( m_Assets.size() );
}

SIRAssetGUID SIRAssetRegistry::generateGUID( void )
{
	uint64_t guid = 0;
	SIRRandom::generateBytes( reinterpret_cast<uint8_t *>( &guid ), sizeof( guid ) );
	guid |= 1; // Ensure non-zero
	return SIRAssetGUID( guid );
}
