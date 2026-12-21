/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================*/

#include <Core/VFS/Sources/SIRVFSPackSource.h>
#include <Core/VFS/Files/SIRVFSPackFile.h>
#include <new>
#include <Core/VFS/SIRVFSPath.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

#include <string.h>
#include <stdio.h>

static bool sirVFSParseResourceKey( SIRStringView path, SIRResourceKey& key ) noexcept
{
	unsigned long long nAssetId = 0;
	unsigned int nTypeId = 0;
	unsigned int nVariantId = 0;
	if ( sscanf( path.getData(), "%llu_%u_%u", &nAssetId, &nTypeId, &nVariantId ) != 3 ) {
		return false;
	}
	key.nAssetId = nAssetId;
	key.nTypeId = nTypeId;
	key.nVariantId = nVariantId;
	return true;
}

SIRVFSPackSource::SIRVFSPackSource( void ) noexcept
	: m_pMountTable( nullptr ),
	  m_MountLease{},
	  m_Descriptor{},
	  m_bReady( false ),
	  m_bRetired( false )
{
}

SIRVFSPackSource::~SIRVFSPackSource( void ) noexcept
{
	static_cast<void>( close() );
}

bool SIRVFSPackSource::isOpen( void ) const noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	return m_bReady;
}

SIRVFSResult SIRVFSPackSource::fileResult( SIRFileResult eResult ) noexcept
{
	switch ( eResult ) {
	case SIRFileResult::FileOk:
		return SIRVFSResult::VfsOk;
	case SIRFileResult::FileNotFound:
		return SIRVFSResult::VfsNotFound;
	case SIRFileResult::FileAccessDenied:
		return SIRVFSResult::VfsForbidden;
	case SIRFileResult::FileInvalidArgument:
		return SIRVFSResult::VfsInvalidArgument;
	case SIRFileResult::FileClosed:
		return SIRVFSResult::VfsStopped;
	case SIRFileResult::FileNoSpace:
		return SIRVFSResult::VfsNoCapacity;
	default:
		return SIRVFSResult::VfsIoError;
	}
}

SIRVFSResult SIRVFSPackSource::packResult( SIRPackResult eResult ) noexcept
{
	switch ( eResult ) {
	case SIRPackResult::PackOk:
		return SIRVFSResult::VfsOk;
	case SIRPackResult::PackNotFound:
		return SIRVFSResult::VfsNotFound;
	case SIRPackResult::PackInvalidArgument:
		return SIRVFSResult::VfsInvalidArgument;
	case SIRPackResult::PackBusy:
		return SIRVFSResult::VfsBusy;
	case SIRPackResult::PackIoError:
	case SIRPackResult::PackTruncated:
	case SIRPackResult::PackBadDigest:
	case SIRPackResult::PackStaleSource:
	default:
		return SIRVFSResult::VfsIoError;
	}
}

SIRVFSResult SIRVFSPackSource::bind( SIRVFSMountTable& table, SIRVFSMountLease lease, const SIRPackOpenDesc& packDesc ) noexcept
{
	if ( packDesc.pRoot == nullptr || packDesc.pszCatalogPath == nullptr || packDesc.ppszShardPaths == nullptr || packDesc.pShardStorage == nullptr ||
		 packDesc.pCatalogStorage == nullptr ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bRetired || m_bReady ) {
		return SIRVFSResult::VfsStopped;
	}
	// Authenticate the mount slot and generation against the live lease pool.
	SIRVFSMountCandidate retained{};
	const SIRVFSResult eRetain = table.retain( lease, &retained );
	if ( eRetain != SIRVFSResult::VfsOk ) {
		return eRetain;
	}
	if ( retained.descriptor.eKind != SIRVFSBackendKind::VfsBackendSirpack ||
		 ( retained.descriptor.nAllowedOps & static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) == 0 ) {
		static_cast<void>( table.release( retained.lease ) );
		return SIRVFSResult::VfsForbidden;
	}
	const SIRPackResult ePackOpen = m_Pack.open( packDesc );
	if ( ePackOpen != SIRPackResult::PackOk ) {
		static_cast<void>( table.release( retained.lease ) );
		return packResult( ePackOpen );
	}
	m_pMountTable = &table;
	m_MountLease = retained.lease;
	m_Descriptor = retained.descriptor;
	m_bReady = true;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRVFSPackSource::close( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_bRetired ) {
		return SIRVFSResult::VfsStopped;
	}
	m_bRetired = true;
	m_bReady = false;
	const SIRPackResult ePackClose = m_Pack.close();
	if ( m_pMountTable != nullptr ) {
		const SIRVFSResult eRelease = m_pMountTable->release( m_MountLease );
		m_pMountTable = nullptr;
		m_MountLease = {};
		if ( eRelease != SIRVFSResult::VfsOk ) {
			return eRelease;
		}
	}
	return packResult( ePackClose );
}

bool SIRVFSPackSource::supportsFileStorage( const SIRPoolAllocator& rPool ) const noexcept
{
	return rPool.supportsStorage( sizeof( SIRVFSPackFile ), alignof( SIRVFSPackFile ) );
}

SIRFileResult SIRVFSPackSource::open( const SIRVFSPath& rCanonicalPath, uint32_t nGrantedFlags, SIRSpan<uint8_t> storage, SIRVFSFile **ppFile ) noexcept
{
	if ( ppFile == nullptr || *ppFile != nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	if ( !fitsFileStorage<SIRVFSPackFile>( storage ) ) {
		return SIRFileResult::FileNoSpace;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRFileResult::FileClosed;
	}
	if ( nGrantedFlags != static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) ) {
		return SIRFileResult::FileAccessDenied;
	}

	// The canonical path is namespace://relative/path. Pack resources are
	// identified by SIRResourceKey, not by name. The relative path encodes
	// the resource key as "<assetId>_<typeId>_<variantId>".
	if ( !rCanonicalPath.isValid() || rCanonicalPath.isRoot() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRResourceKey key{};
	if ( !sirVFSParseResourceKey( rCanonicalPath.getRelativePath(), key ) ) {
		return SIRFileResult::FileNotFound;
	}

	SIRPackResource resource{};
	const SIRPackResult eFind = m_Pack.findResource( key, &resource );
	if ( eFind != SIRPackResult::PackOk ) {
		return packResult( eFind ) == SIRVFSResult::VfsNotFound ? SIRFileResult::FileNotFound : SIRFileResult::FileIoError;
	}

	SIRPackChunkSource source{};
	const SIRPackResult eResolve = m_Pack.resolveChunk( key, 0, &source );
	if ( eResolve != SIRPackResult::PackOk ) {
		return packResult( eResolve ) == SIRVFSResult::VfsNotFound ? SIRFileResult::FileNotFound : SIRFileResult::FileIoError;
	}

	SIRVFSPackFile *pPackFile = ::new ( static_cast<void *>( storage.data() ) ) SIRVFSPackFile();
	const SIRFileResult eBind = pPackFile->bind( &m_Pack, resource, source );
	if ( eBind != SIRFileResult::FileOk ) {
		pPackFile->~SIRVFSPackFile();
		return eBind;
	}
	*ppFile = pPackFile;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackSource::query( const SIRVFSPath& rCanonicalPath, SIRVFSFileInfo *pInfo ) noexcept
{
	if ( pInfo == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRFileResult::FileClosed;
	}

	if ( !rCanonicalPath.isValid() || rCanonicalPath.isRoot() ) {
		return SIRFileResult::FileInvalidArgument;
	}
	SIRResourceKey key{};
	if ( !sirVFSParseResourceKey( rCanonicalPath.getRelativePath(), key ) ) {
		return SIRFileResult::FileNotFound;
	}

	SIRPackResource resource{};
	const SIRPackResult eFind = m_Pack.findResource( key, &resource );
	if ( eFind != SIRPackResult::PackOk ) {
		return packResult( eFind ) == SIRVFSResult::VfsNotFound ? SIRFileResult::FileNotFound : SIRFileResult::FileIoError;
	}

	pInfo->nSizeBytes = resource.nLogicalBytes;
	pInfo->nModifiedNanoseconds = 0;
	pInfo->bRegularFile = true;
	pInfo->bDirectory = false;
	pInfo->bSymlink = false;
	return SIRFileResult::FileOk;
}

SIRFileResult SIRVFSPackSource::enumerate( const SIRVFSPath& rCanonicalDirectory, sirVFSVisitor_t pfnVisitor, void *pContext ) noexcept
{
	if ( pfnVisitor == nullptr ) {
		return SIRFileResult::FileInvalidArgument;
	}
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_bReady ) {
		return SIRFileResult::FileClosed;
	}

	if ( !rCanonicalDirectory.isValid() || rCanonicalDirectory.isRoot() ) {
		return SIRFileResult::FileInvalidArgument;
	}

	const uint32_t nResourceCount = m_Pack.getCatalog().getResourceCount();
	for ( uint32_t iResource = 0; iResource < nResourceCount; ++iResource ) {
		SIRPackResource resource{};
		const SIRPackResult eResource = m_Pack.getCatalog().resourceAt( iResource, &resource );
		if ( eResource != SIRPackResult::PackOk ) {
			continue;
		}

		char szName[64] = {};
		snprintf(
			szName, sizeof( szName ), "%llu_%u_%u", static_cast<unsigned long long>( resource.key.nAssetId ), resource.key.nTypeId, resource.key.nVariantId );

		SIRVFSFileInfo info{};
		info.nSizeBytes = resource.nLogicalBytes;
		info.nModifiedNanoseconds = 0;
		info.bRegularFile = true;
		info.bDirectory = false;
		info.bSymlink = false;

		if ( !pfnVisitor( SIRStringView::fromCString( szName ), &info, pContext ) ) {
			break;
		}
	}
	return SIRFileResult::FileOk;
}
