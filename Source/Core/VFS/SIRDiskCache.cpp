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

#include <Core/VFS/SIRDiskCache.h>

#include <Core/Hashing/SIRHashOps.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Files/SIRPlatformFile.h>
#include <Core/Platform/Shared/Files/SIRPlatformFileMapping.h>
#include <stdio.h>
#include <algorithm>
#include <string.h>

constexpr uint32_t CACHE_HEADER_BYTES = 32;
constexpr uint32_t CACHE_MAX_KEY_BYTES = 65536;
constexpr char CACHE_MAGIC[8] = { 'S', 'I', 'R', 'C', 'A', 'C', 'H', '1' };

static void cacheWrite64( uint8_t *pBytes, uint64_t nValue ) noexcept
{
	for ( uint32_t i = 0; i < 8; ++i ) {
		pBytes[i] = (uint8_t)( nValue >> ( i * 8 ) );
	}
}

static uint64_t cacheRead64( const uint8_t *pBytes ) noexcept
{
	uint64_t nValue = 0;
	for ( uint32_t i = 0; i < 8; ++i ) {
		nValue |= (uint64_t)pBytes[i] << ( i * 8 );
	}
	return nValue;
}

static bool cachePath( const SIRVFSPath& rRoot, uint64_t nHash, SIRVFSPath& rPath ) noexcept
{
	char szName[21];
	const int nLength = snprintf( szName, sizeof( szName ), "%016llx.bin", (unsigned long long)nHash );
	return nLength == 20 && rRoot.tryJoin( { szName, 20 }, rPath ) == SIRVFSPathResult::VfsPathOk;
}

static bool cacheFileHash( SIRStringView name, uint64_t& nHash ) noexcept
{
	if ( name.size() != 20 || !name.ends_with( ".bin" ) ) {
		return false;
	}
	nHash = 0;
	for ( uint32_t i = 0; i < 16; ++i ) {
		const char ch = name[i];
		if ( ch >= '0' && ch <= '9' ) {
			nHash = ( nHash << 4 ) | (uint64_t)( ch - '0' );
		} else if ( ch >= 'a' && ch <= 'f' ) {
			nHash = ( nHash << 4 ) | (uint64_t)( ch - 'a' + 10 );
		} else {
			return false;
		}
	}
	return true;
}

SIRCacheLease::~SIRCacheLease( void ) noexcept
{
	static_cast<void>( release() );
}

const uint8_t *SIRCacheLease::data( void ) const noexcept
{
	return isValid() ? m_Mapping.getData() + m_nOffset : nullptr;
}

SIRVFSResult SIRCacheLease::release( void ) noexcept
{
	if ( m_Mapping.isMapped() && m_Mapping.unmap() != SIRFileResult::FileOk ) {
		return SIRVFSResult::VfsIoError;
	}
	const SIRVFSResult eResult = m_pFile ? m_pVFS->close( &m_pFile ) : SIRVFSResult::VfsOk;
	if ( !m_pFile ) {
		m_pVFS = nullptr;
		m_nOffset = 0;
		m_nBytes = 0;
	}
	return eResult;
}

SIRDiskCache::~SIRDiskCache( void ) noexcept
{
	const SIRVFSResult eResult = shutdown();
	SIR_CHECK( eResult == SIRVFSResult::VfsOk );
}

SIRVFSResult SIRDiskCache::initialize( SIRVirtualFileSystem& rVFS, uint64_t nBudgetBytes, uint32_t nMaximumEntries ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( m_pVFS || nBudgetBytes < CACHE_HEADER_BYTES || !nMaximumEntries ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( m_Root.tryAssign( "cache://artifacts" ) != SIRVFSPathResult::VfsPathOk ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	if ( !m_Entries.reserve( nMaximumEntries ) || !m_Scan.reserve( nMaximumEntries ) ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const SIRVFSResult eCreate = rVFS.createDirectory( m_Root, true );
	if ( eCreate != SIRVFSResult::VfsOk ) {
		return eCreate;
	}
	SIRVFSPath lockPath;
	if ( m_Root.tryJoin( ".cache.lock", lockPath ) != SIRVFSPathResult::VfsPathOk ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRVFSResult eLock = rVFS.lockDirectoryFile( lockPath, m_Lock );
	if ( eLock != SIRVFSResult::VfsOk ) {
		return eLock;
	}
	if ( rVFS.open( lockPath, 1u, &m_pRootPin ) != SIRFileResult::FileOk ) {
		m_Lock.unlock();
		return SIRVFSResult::VfsIoError;
	}
	m_pVFS = &rVFS;
	m_nBudget = nBudgetBytes;
	m_nMaximumEntries = nMaximumEntries;
	const SIRVFSResult eRefresh = refresh();
	if ( eRefresh != SIRVFSResult::VfsOk ) {
		static_cast<void>( rVFS.close( &m_pRootPin ) );
		m_Lock.unlock();
		m_pVFS = nullptr;
	}
	return eRefresh;
}

bool SIRDiskCache::visit( SIRStringView name, const SIRVFSFileInfo *pInfo, void *pContext ) noexcept
{
	SIRDiskCache& rCache = *static_cast<SIRDiskCache *>( pContext );
	uint64_t nHash = 0;
	if ( !pInfo->bRegularFile || !cacheFileHash( name, nHash ) ) {
		return true;
	}
	if ( rCache.m_Scan.size() == rCache.m_nMaximumEntries || pInfo->nSizeBytes > UINT64_MAX - rCache.m_nBytes ) {
		rCache.m_bScanFailed = true;
		return false;
	}
	SIREntry entry{ nHash, pInfo->nSizeBytes, pInfo->nModifiedNanoseconds, 0 };
	if ( !rCache.m_Scan.push_back( entry ) ) {
		rCache.m_bScanFailed = true;
		return false;
	}
	rCache.m_nBytes += entry.nBytes;
	return true;
}

SIRVFSResult SIRDiskCache::refresh( void ) noexcept
{
	m_Scan.clear();
	m_nBytes = 0;
	m_bScanFailed = false;
	const SIRFileResult eResult = m_pVFS->enumerate( m_Root, visit, this );
	if ( m_bScanFailed || eResult != SIRFileResult::FileOk ) {
		return m_bScanFailed ? SIRVFSResult::VfsNoCapacity : SIRVFSResult::VfsIoError;
	}
	if ( m_Scan.size() > 1 ) {
		std::sort( m_Scan.begin(), m_Scan.end(), entryLess );
	}
	uint32_t iOld = 0;
	for ( SIREntry& rEntry : m_Scan ) {
		while ( iOld < m_Entries.size() && m_Entries[iOld].nHash < rEntry.nHash ) {
			++iOld;
		}
		if ( iOld < m_Entries.size() && m_Entries[iOld].nHash == rEntry.nHash && m_Entries[iOld].nModified == rEntry.nModified ) {
			rEntry.nLastUse = m_Entries[iOld].nLastUse;
		}
	}
	m_Entries.swap( m_Scan );
	return SIRVFSResult::VfsOk;
}

void SIRDiskCache::touch( uint64_t nHash ) noexcept
{
	for ( SIREntry& rEntry : m_Entries ) {
		if ( rEntry.nHash == nHash ) {
			rEntry.nLastUse = ++m_nSequence;
			break;
		}
	}
}

SIRVFSResult SIRDiskCache::readEntry( SIRStringView key, SIRCacheLease& rLease, bool bVerifyPayload ) noexcept
{
	if ( rLease.isValid() || key.empty() || key.size() > CACHE_MAX_KEY_BYTES ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const uint64_t nHash = SIRHashOps::fnv64( key.data(), key.size() );
	SIRVFSPath path;
	if ( !cachePath( m_Root, nHash, path ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const SIRFileResult eOpen = m_pVFS->open( path, 1u, &rLease.m_pFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		return eOpen == SIRFileResult::FileNotFound ? SIRVFSResult::VfsNotFound : SIRVFSResult::VfsIoError;
	}
	rLease.m_pVFS = m_pVFS;
	uint64_t nSize = 0;
	if ( rLease.m_pFile->getSize( &nSize ) != SIRFileResult::FileOk || nSize < CACHE_HEADER_BYTES || nSize > SIZE_MAX ) {
		static_cast<void>( rLease.release() );
		return SIRVFSResult::VfsIoError;
	}
	if ( rLease.m_pFile->mapReadOnly( 0, nSize, rLease.m_Mapping ) != SIRFileResult::FileOk ) {
		static_cast<void>( rLease.release() );
		return SIRVFSResult::VfsIoError;
	}
	const uint8_t *pData = rLease.m_Mapping.getData();
	const uint64_t nKeyBytes = cacheRead64( pData + 8 );
	const uint64_t nPayloadBytes = cacheRead64( pData + 16 );
	const uint64_t nDigest = cacheRead64( pData + 24 );
	if ( memcmp( pData, CACHE_MAGIC, 8 ) || nKeyBytes > nSize - CACHE_HEADER_BYTES || nPayloadBytes != nSize - CACHE_HEADER_BYTES - nKeyBytes ) {
		static_cast<void>( rLease.release() );
		return SIRVFSResult::VfsIoError;
	}
	if ( nKeyBytes != key.size() || memcmp( pData + CACHE_HEADER_BYTES, key.data(), key.size() ) ) {
		static_cast<void>( rLease.release() );
		return SIRVFSResult::VfsBusy; // Hash collision: do not overwrite a different key.
	}
	const uint64_t nOffset = CACHE_HEADER_BYTES + nKeyBytes;
	if ( bVerifyPayload && SIRHashOps::fnv64( pData + nOffset, (size_t)nPayloadBytes ) != nDigest ) {
		static_cast<void>( rLease.release() );
		return SIRVFSResult::VfsIoError;
	}
	rLease.m_nOffset = nOffset;
	rLease.m_nBytes = nPayloadBytes;
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRDiskCache::lookup( SIRStringView key, SIRCacheLease& rLease ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_pVFS ) {
		return SIRVFSResult::VfsStopped;
	}
	const SIRVFSResult eResult = readEntry( key, rLease, true );
	if ( eResult == SIRVFSResult::VfsOk ) {
		touch( SIRHashOps::fnv64( key.data(), key.size() ) );

		// Apply storage-aware hints: sequential for large sequential reads, random for small random access
		SIRPlatformStorageObservation observation{};
		SIRPlatformStorageResult eStorageResult = queryStorage( observation );
		if ( eStorageResult == SIRPlatformStorageResult::PlatformStorageOk || eStorageResult == SIRPlatformStorageResult::PlatformStoragePartial ) {
			SIRStorageAdvice eAdvice = SIRStorageAdvice::StorageAdviceNormal;
			if ( observation.eMedium == SIRStorageMedium::StorageMediumRotational ) {
				// HDD: use sequential for better throughput
				eAdvice = SIRStorageAdvice::StorageAdviceSequential;
			} else if ( observation.eMedium == SIRStorageMedium::StorageMediumSolidState &&
					   ( observation.eBus == SIRStorageBus::StorageBusNVMe ) ) {
				// NVMe: random is fine, but sequential hint can help with prefetching
				eAdvice = SIRStorageAdvice::StorageAdviceWillNeed;
			}
			applyStorageHints( rLease, eAdvice );
		}
	}
	return eResult;
}

SIRVFSResult SIRDiskCache::trimLocked( uint64_t nTargetBytes, uint32_t nMaxEntries, uint64_t nProtectedHash, bool bProtect ) noexcept
{
	while ( m_nBytes > nTargetBytes && nMaxEntries ) {
		uint32_t iVictim = UINT32_MAX;
		SIRVFSPath victim;
		for ( uint32_t i = 0; i < m_Entries.size(); ++i ) {
			const SIREntry& rEntry = m_Entries[i];
			if ( bProtect && rEntry.nHash == nProtectedHash ) {
				continue;
			}
			if ( iVictim != UINT32_MAX ) {
				const SIREntry& rPrior = m_Entries[iVictim];
				if ( rEntry.nLastUse > rPrior.nLastUse || ( rEntry.nLastUse == rPrior.nLastUse && rEntry.nModified >= rPrior.nModified ) ) {
					continue;
				}
			}
			SIRVFSPath path;
			if ( !cachePath( m_Root, rEntry.nHash, path ) || m_pVFS->isPathOpen( path ) ) {
				continue;
			}
			iVictim = i;
			victim = path;
		}
		if ( iVictim == UINT32_MAX ) {
			return SIRVFSResult::VfsBusy;
		}
		const SIRVFSResult eRemove = m_pVFS->removeClosed( victim );
		if ( eRemove != SIRVFSResult::VfsOk ) {
			return eRemove;
		}
		m_nBytes -= m_Entries[iVictim].nBytes;
		static_cast<void>( m_Entries.erase( iVictim ) );
		--nMaxEntries;
	}
	return m_nBytes <= nTargetBytes ? SIRVFSResult::VfsOk : SIRVFSResult::VfsNoCapacity;
}

SIRVFSResult SIRDiskCache::trim( uint64_t nTargetBytes, uint32_t nMaxEntries ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_pVFS ) {
		return SIRVFSResult::VfsStopped;
	}
	const SIRVFSResult eRefresh = refresh();
	return eRefresh == SIRVFSResult::VfsOk ? trimLocked( nTargetBytes, nMaxEntries, 0, false ) : eRefresh;
}

SIRVFSResult SIRDiskCache::store( SIRStringView key, SIRSpan<const uint8_t> bytes ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_pVFS ) {
		return SIRVFSResult::VfsStopped;
	}
	if ( key.empty() || key.size() > CACHE_MAX_KEY_BYTES || ( !bytes.data() && bytes.size() ) ) {
		return SIRVFSResult::VfsInvalidArgument;
	}
	const uint64_t nOverhead = CACHE_HEADER_BYTES + key.size();
	if ( nOverhead > m_nBudget || bytes.size() > m_nBudget - nOverhead ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint64_t nHash = SIRHashOps::fnv64( key.data(), key.size() );
	SIRVFSPath path;
	if ( !cachePath( m_Root, nHash, path ) || m_pVFS->isPathOpen( path ) ) {
		return SIRVFSResult::VfsBusy;
	}
	SIRCacheLease previous;
	const SIRVFSResult ePrior = readEntry( key, previous, false );
	if ( ePrior != SIRVFSResult::VfsOk && ePrior != SIRVFSResult::VfsNotFound ) {
		return ePrior;
	}
	if ( previous.release() != SIRVFSResult::VfsOk ) {
		return SIRVFSResult::VfsIoError;
	}
	SIRVFSResult eResult = refresh();
	if ( eResult != SIRVFSResult::VfsOk ) {
		return eResult;
	}
	if ( ePrior == SIRVFSResult::VfsNotFound && m_Entries.size() >= m_nMaximumEntries ) {
		return SIRVFSResult::VfsNoCapacity;
	}
	const uint64_t nTotal = nOverhead + bytes.size();
	eResult = trimLocked( m_nBudget - nTotal, m_nMaximumEntries, nHash, true );
	if ( eResult != SIRVFSResult::VfsOk ) {
		return eResult;
	}
	SIRTemporaryFile staged;
	eResult = staged.createSiblingStage( *m_pVFS, path );
	if ( eResult != SIRVFSResult::VfsOk ) {
		return eResult;
	}
	uint8_t szHeader[CACHE_HEADER_BYTES];
	memcpy( szHeader, CACHE_MAGIC, 8 );
	cacheWrite64( szHeader + 8, key.size() );
	cacheWrite64( szHeader + 16, bytes.size() );
	cacheWrite64( szHeader + 24, SIRHashOps::fnv64( bytes.data(), bytes.size() ) );
	uint64_t nWritten = 0;
	SIRVFSFile *pFile = staged.getFile();
	if ( pFile->write( szHeader, sizeof( szHeader ), &nWritten ) != SIRFileResult::FileOk || nWritten != sizeof( szHeader ) ) {
		return SIRVFSResult::VfsIoError;
	}
	if ( pFile->write( key.data(), key.size(), &nWritten ) != SIRFileResult::FileOk || nWritten != key.size() ) {
		return SIRVFSResult::VfsIoError;
	}
	if ( bytes.size() && ( pFile->write( bytes.data(), bytes.size(), &nWritten ) != SIRFileResult::FileOk || nWritten != bytes.size() ) ) {
		return SIRVFSResult::VfsIoError;
	}
	eResult = staged.commit();
	if ( eResult == SIRVFSResult::VfsOk || eResult == SIRVFSResult::VfsCommittedNotDurable ) {
		if ( refresh() == SIRVFSResult::VfsOk ) {
			touch( nHash );
		}
	}
	return eResult;
}

SIRVFSResult SIRDiskCache::invalidate( SIRStringView key ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_pVFS ) {
		return SIRVFSResult::VfsStopped;
	}
	const uint64_t nHash = SIRHashOps::fnv64( key.data(), key.size() );
	SIRVFSPath path;
	if ( !cachePath( m_Root, nHash, path ) || m_pVFS->isPathOpen( path ) ) {
		return SIRVFSResult::VfsBusy;
	}
	SIRCacheLease lease;
	const SIRVFSResult eResult = readEntry( key, lease, false );
	if ( eResult != SIRVFSResult::VfsOk ) {
		return eResult;
	}
	if ( lease.release() != SIRVFSResult::VfsOk ) {
		return SIRVFSResult::VfsIoError;
	}
	return m_pVFS->removeClosed( path );
}

SIRVFSResult SIRDiskCache::shutdown( void ) noexcept
{
	const SIRScopedLock<SIRMutex> guard( m_Mutex );
	if ( !m_pVFS ) {
		return SIRVFSResult::VfsOk;
	}
	const SIRVFSResult eRefresh = refresh();
	if ( eRefresh != SIRVFSResult::VfsOk ) {
		return eRefresh;
	}
	for ( const SIREntry& rEntry : m_Entries ) {
		SIRVFSPath path;
		if ( cachePath( m_Root, rEntry.nHash, path ) && m_pVFS->isPathOpen( path ) ) {
			return SIRVFSResult::VfsBusy;
		}
	}
	const SIRVFSResult eClose = m_pVFS->close( &m_pRootPin );
	if ( eClose != SIRVFSResult::VfsOk ) {
		return eClose;
	}
	m_Lock.unlock();
	m_pVFS = nullptr;
	m_Entries.clear();
	m_Scan.clear();
	return SIRVFSResult::VfsOk;
}

SIRVFSResult SIRDiskCache::applyStorageHints( SIRCacheLease& rLease, SIRStorageAdvice eAdvice ) noexcept
{
	if ( !rLease.isValid() ) {
		return SIRVFSResult::VfsInvalidArgument;
	}

	SIRPlatformFileMapping& mapping = rLease.m_Mapping;
	return mapping.advise( rLease.m_nOffset, rLease.m_nBytes, eAdvice ) == SIRPlatformStorageResult::PlatformStorageOk
			   ? SIRVFSResult::VfsOk
			   : SIRVFSResult::VfsIoError;
}

SIRPlatformStorageResult SIRDiskCache::queryStorage( SIRPlatformStorageObservation& rObservation ) noexcept
{
	if ( !m_pVFS ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}

	// Open the cache directory to get a native file handle for storage discovery
	SIRVFSFile *pDirFile = nullptr;
	const SIRFileResult eOpen = m_pVFS->open( m_Root, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &pDirFile );
	if ( eOpen != SIRFileResult::FileOk ) {
		return SIRPlatformStorageResult::PlatformStorageInvalid;
	}

	// Get native handle from the file (SIRVFSNativeFile provides getNativeHandle)
	void *pNativeHandle = pDirFile->getNativeHandle();
	if ( pNativeHandle == nullptr ) {
		m_pVFS->close( &pDirFile );
		return SIRPlatformStorageResult::PlatformStorageUnsupported;
	}

	SIRPlatformStorageResult eStorageResult;
#if SIR_PLATFORM_WIN32
	eStorageResult = SIRPlatformStorageQuery::queryNativeFile( static_cast<HANDLE>( pNativeHandle ), &rObservation );
#elif PlatformLinux
	eStorageResult = SIRPlatformStorageQuery::queryNativeFile( static_cast<int>( reinterpret_cast<uintptr_t>( pNativeHandle ) ), &rObservation );
#endif

	m_pVFS->close( &pDirFile );
	return eStorageResult;
}
