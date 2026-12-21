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

#include <Core/Memory/Shared/SIRSharedHeapRegions.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <Core/Memory/Allocators/SIRTLSFAllocator.h>
#include <Core/Memory/Allocators/SIRPageRunAllocator.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <new>
#include <cstring>

struct alignas( 64 ) SIRSharedHeapRegions::Region
{
	SIRMemorySegment *pSegment = nullptr;
	mutable SIRMutex Mutex;
	RegionKind Kind = RegionKind::Neutral;
	uint32_t nLive = 0;
	bool bPagesInitialized = false;
	// Mutex protects lease transitions and the mailbox. Only the lease owner
	// may access backend state while bWorkerActive is true.
	bool bWorkerActive = false;
	std::atomic<uint32_t> nWorkerLive{ 0 };
	uint32_t nRemoteCount = 0;
	void *szRemote[REMOTE_FREE_CAPACITY]{};

	union MediumStorage
	{
		MediumStorage( void )
		{
		}

		~MediumStorage( void )
		{
		}

		SIRFreeListAllocator FreeList;
		SIRTLSFAllocator TLSF;
	} Medium;

	// Page-run backing retains its metadata across role changes.
	SIRPageRunAllocator Pages;
};

uint64_t SIRSharedHeapRegions::getRequiredMetadataBytes( uint32_t nCount, uint64_t nRegionBytes, uint64_t nPageBytes )
{
	const uint64_t nPageMetadata = SIRPageRunAllocator::getRequiredMetadataBytes( nRegionBytes, nPageBytes );
	uint64_t nController = 0;
	uint64_t nPerRegion = 0;
	if ( nPageMetadata == 0 || nCount == 0 || !SIRArithmeticOps::alignAddress( uint64_t( nCount ) * sizeof( Region ), nPageBytes, &nController ) ) {
		return 0;
	}
	if ( !SIRArithmeticOps::alignAddress( nPageMetadata, nPageBytes, &nPerRegion ) || nPerRegion > ( UINT64_MAX - nController ) / nCount ) {
		return 0;
	}
	return nController + nPerRegion * nCount;
}

bool SIRSharedHeapRegions::init( SIRMemorySegment *const *ppSegments, uint32_t nCount, const SIRHeapRegionConfig& config )
{
	if ( m_pRegions != nullptr || ppSegments == nullptr || nCount == 0 ) {
		return false;
	}
	if ( ppSegments[0] == nullptr || config.nLargeMinimumBytes == 0 ) {
		return false;
	}
	SIRMemorySegment *pFirst = ppSegments[0];
	const uint64_t nBytes = pFirst->getReservedBytes();
	if ( !SIR_IS_POWER_OF_TWO( nBytes ) || nBytes >= UINT32_MAX || nBytes < pFirst->getPageSize() ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( pFirst->getBase() );
	if ( nBytes > ( UINTPTR_MAX - nBase ) / nCount ) {
		return false;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		SIRMemorySegment *pSegment = ppSegments[i];
		if ( pSegment == nullptr || pSegment->getManager() != pFirst->getManager() || pSegment->getDomain() != pFirst->getDomain() ) {
			return false;
		}
		if ( pSegment->getReservedBytes() != nBytes || reinterpret_cast<uintptr_t>( pSegment->getBase() ) != nBase + uint64_t( i ) * nBytes ||
			 pSegment->getCommittedBytes() != 0 ) {
			return false;
		}
	}
	uint32_t nClaimed = 0;
	for ( ; nClaimed < nCount; ++nClaimed ) {
		if ( !ppSegments[nClaimed]->tryClaimAllocator( this ) ) {
			while ( nClaimed != 0 ) {
				ppSegments[--nClaimed]->releaseAllocator( this );
			}
			return false;
		}
	}
	Region *pRegions = static_cast<Region *>( pFirst->getManager()->allocateRecyclableMetadata( uint64_t( nCount ) * sizeof( Region ), pFirst->getDomain() ) );
	if ( pRegions == nullptr ) {
		while ( nClaimed != 0 ) {
			ppSegments[--nClaimed]->releaseAllocator( this );
		}
		return false;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		new ( pRegions + i ) Region();
		pRegions[i].pSegment = ppSegments[i];
		if ( config.bUseTLSF ) {
			new ( &pRegions[i].Medium.TLSF ) SIRTLSFAllocator();
		} else {
			new ( &pRegions[i].Medium.FreeList ) SIRFreeListAllocator();
		}
	}
	m_pRegions = pRegions;
	m_nBase = nBase;
	m_nRegionCount = nCount;
	m_nRegionBytes = nBytes;
	m_nTotalBytes = nBytes * nCount;
	m_nRegionShift = 0;
	for ( uint64_t n = nBytes; n > 1; n >>= 1 ) {
		++m_nRegionShift;
	}
	m_nNextMedium.store( 0, std::memory_order_relaxed );
	m_nNextLarge.store( 0, std::memory_order_relaxed );
	m_Config = config;
	return true;
}

uint32_t SIRSharedHeapRegions::indexFor( const void *pMemory ) const
{
	const uint64_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - m_nBase;
	return m_pRegions != nullptr && nOffset < m_nTotalBytes ? static_cast<uint32_t>( nOffset >> m_nRegionShift ) : UINT32_MAX;
}

bool SIRSharedHeapRegions::owns( const void *pMemory ) const
{
	return indexFor( pMemory ) != UINT32_MAX;
}

bool SIRSharedHeapRegions::overlaps( const SIRMemorySegment *pSegment ) const
{
	if ( m_pRegions == nullptr || pSegment == nullptr ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( pSegment->getBase() );
	return nBase >= m_nBase ? nBase - m_nBase < m_nTotalBytes : m_nBase - nBase < pSegment->getReservedBytes();
}

bool SIRSharedHeapRegions::isConfiguredFor( const SIRMemorySegment *pSegment ) const
{
	return m_pRegions != nullptr && pSegment != nullptr && m_pRegions[0].pSegment->getManager() == pSegment->getManager() &&
		   m_pRegions[0].pSegment->getDomain() == pSegment->getDomain();
}

bool SIRSharedHeapRegions::neutralize( Region& region )
{
	if ( region.nLive != 0 ) {
		return false;
	}
	if ( region.Kind == RegionKind::Medium ) {
		if ( !( m_Config.bUseTLSF ? region.Medium.TLSF.shutdown() : region.Medium.FreeList.shutdown() ) ) {
			return false;
		}
	} else if ( region.Kind == RegionKind::Large ) {
		if ( !region.Pages.trimUnusedPages() ) {
			return false;
		}
	}
	region.Kind = RegionKind::Neutral;
	return true;
}

bool SIRSharedHeapRegions::assign( Region& region, RegionKind kind )
{
	if ( region.Kind == kind ) {
		return true;
	}
	if ( !neutralize( region ) ) {
		return false;
	}
	if ( kind == RegionKind::Medium ) {
		if ( !( m_Config.bUseTLSF ? region.Medium.TLSF.initForOwner( region.pSegment, this ) : region.Medium.FreeList.initForOwner( region.pSegment, this ) ) ) {
			return false;
		}
	} else if ( kind == RegionKind::Large && !region.bPagesInitialized ) {
		if ( !region.Pages.initForOwner( region.pSegment, this ) ) {
			return false;
		}
		region.bPagesInitialized = true;
	}
	region.Kind = kind;
	return true;
}

void *SIRSharedHeapRegions::allocateFrom( Region& region, size_t nBytes, size_t nAlignment )
{
	void *pMemory = nullptr;
	if ( region.Kind == RegionKind::Medium && nAlignment <= UINT32_MAX ) {
		pMemory = m_Config.bUseTLSF ? region.Medium.TLSF.alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) )
									: region.Medium.FreeList.alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) );
	} else if ( region.Kind == RegionKind::Large ) {
		pMemory = region.Pages.alloc( nBytes, nAlignment );
	}
	if ( pMemory != nullptr ) {
		++region.nLive;
	}
	return pMemory;
}

void *SIRSharedHeapRegions::alloc( size_t nBytes, size_t nAlignment )
{
	if ( m_pRegions == nullptr || nBytes == 0 || nBytes > m_nRegionBytes ) {
		return nullptr;
	}
	if ( !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}
	const RegionKind kind = nBytes >= m_Config.nLargeMinimumBytes ? RegionKind::Large : RegionKind::Medium;

	struct RegionBinding
	{
		const SIRSharedHeapRegions *pOwner;
		uint32_t nMedium;
		uint32_t nLarge;
	};

	static thread_local RegionBinding binding{ nullptr, UINT32_MAX, UINT32_MAX };
	if ( binding.pOwner != this ) {
		binding = { this, UINT32_MAX, UINT32_MAX };
	}
	uint32_t& nPreferred = kind == RegionKind::Medium ? binding.nMedium : binding.nLarge;
	// Separate initial affinities prevent mixed medium/large requests from
	// directing every new worker to the first region of either role. Regions
	// remain borrowable: the split is only a preference, not a capacity limit.
	uint32_t nFirst = nPreferred;
	if ( nFirst >= m_nRegionCount ) {
		const uint32_t nMediumCount = ( m_nRegionCount + 1 ) / 2;
		if ( kind == RegionKind::Medium || m_nRegionCount == 1 ) {
			nFirst = m_nNextMedium.fetch_add( 1, std::memory_order_relaxed ) % nMediumCount;
		} else {
			nFirst = nMediumCount + m_nNextLarge.fetch_add( 1, std::memory_order_relaxed ) % ( m_nRegionCount - nMediumCount );
		}
	}
	// A successful allocation touches only the cached region and its lock.
	{
		Region& region = m_pRegions[nFirst];
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		if ( !region.bWorkerActive && ( region.Kind == kind || ( region.Kind == RegionKind::Neutral && assign( region, kind ) ) ) ) {
			void *pMemory = allocateFrom( region, nBytes, nAlignment );
			if ( pMemory != nullptr ) {
				nPreferred = nFirst;
				return pMemory;
			}
		}
	}
	// Search existing assigned regions before transferring an empty region.
	for ( uint32_t nPass = 0; nPass < 2; ++nPass ) {
		uint32_t nIndex = nFirst;
		for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
			if ( ++nIndex == m_nRegionCount ) {
				nIndex = 0;
			}
			if ( nPass == 0 && nIndex == nFirst ) {
				continue;
			}
			Region& region = m_pRegions[nIndex];
			SIRScopedLock<SIRMutex> lock( region.Mutex );
			if ( region.bWorkerActive ) {
				continue;
			}
			if ( region.Kind != kind ) {
				if ( nPass == 0 || !assign( region, kind ) ) {
					continue;
				}
			} else if ( nPass != 0 ) {
				continue;
			}
			void *pMemory = allocateFrom( region, nBytes, nAlignment );
			if ( pMemory != nullptr ) {
				nPreferred = nIndex;
				return pMemory;
			}
		}
	}
	return nullptr;
}

bool SIRSharedHeapRegions::free( void *pMemory )
{
	if ( pMemory == nullptr ) {
		return true;
	}
	const uint32_t nIndex = indexFor( pMemory );
	if ( nIndex == UINT32_MAX ) {
		return false;
	}
	Region& region = m_pRegions[nIndex];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
	return !region.bWorkerActive && freeFrom( region, pMemory );
}

bool SIRSharedHeapRegions::freeFrom( Region& region, void *pMemory )
{
	if ( region.nLive == 0 ) {
		return false;
	}
	bool bFreed = false;
	if ( region.Kind == RegionKind::Medium ) {
		bFreed = m_Config.bUseTLSF ? region.Medium.TLSF.free( pMemory ) : region.Medium.FreeList.free( pMemory );
	} else if ( region.Kind == RegionKind::Large ) {
		bFreed = region.Pages.free( pMemory );
	}
	if ( bFreed ) {
		--region.nLive;
	}
	return bFreed;
}

uint32_t SIRSharedHeapRegions::allocMany( void **ppMemory, uint32_t nCount, size_t nBytes, size_t nAlignment )
{
	if ( ppMemory == nullptr || nCount == 0 ) {
		return 0;
	}
	constexpr uint32_t MAX_BATCH = 64;
	uint32_t nAllocated = 0;
	while ( nAllocated < nCount ) {
		void *pMemory = alloc( nBytes, nAlignment );
		if ( pMemory == nullptr ) {
			break;
		}
		ppMemory[nAllocated++] = pMemory;
		if ( nAllocated == nCount ) {
			break;
		}
		Region& region = m_pRegions[indexFor( pMemory )];
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		if ( region.bWorkerActive ) {
			break;
		}
		const uint32_t nEnd = nCount - nAllocated >= MAX_BATCH ? nAllocated + MAX_BATCH - 1 : nCount;
		for ( ; nAllocated < nEnd; ++nAllocated ) {
			pMemory = allocateFrom( region, nBytes, nAlignment );
			if ( pMemory == nullptr ) {
				break;
			}
			ppMemory[nAllocated] = pMemory;
		}
	}
	return nAllocated;
}

uint32_t SIRSharedHeapRegions::freeMany( void *const *ppMemory, uint32_t nCount )
{
	if ( ppMemory == nullptr ) {
		return 0;
	}
	constexpr uint32_t MAX_BATCH = 64;
	uint32_t nFreed = 0;
	uint32_t i = 0;
	while ( i < nCount ) {
		const uint32_t nRegion = indexFor( ppMemory[i] );
		if ( nRegion == UINT32_MAX ) {
			nFreed += ppMemory[i++] == nullptr;
			continue;
		}
		Region& region = m_pRegions[nRegion];
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		const uint32_t nEnd = nCount - i > MAX_BATCH ? i + MAX_BATCH : nCount;
		do {
			nFreed += !region.bWorkerActive && freeFrom( region, ppMemory[i] );
			++i;
		} while ( i < nEnd && indexFor( ppMemory[i] ) == nRegion );
	}
	return nFreed;
}

size_t SIRSharedHeapRegions::getUsableSize( const void *pMemory ) const
{
	const uint32_t nIndex = indexFor( pMemory );
	if ( nIndex == UINT32_MAX ) {
		return 0;
	}
	const Region& region = m_pRegions[nIndex];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
	return region.bWorkerActive ? 0 : usableFrom( region, pMemory );
}

size_t SIRSharedHeapRegions::usableFrom( const Region& region, const void *pMemory ) const
{
	if ( region.Kind == RegionKind::Medium ) {
		return m_Config.bUseTLSF ? region.Medium.TLSF.getUsableSize( pMemory ) : region.Medium.FreeList.getUsableSize( pMemory );
	}
	return region.Kind == RegionKind::Large ? static_cast<size_t>( region.Pages.getUsableSize( pMemory ) ) : 0;
}

bool SIRSharedHeapRegions::resizeInPlace( void *pMemory, size_t nBytes )
{
	const uint32_t nIndex = indexFor( pMemory );
	if ( nIndex == UINT32_MAX || nBytes == 0 || nBytes > m_nRegionBytes ) {
		return false;
	}
	Region& region = m_pRegions[nIndex];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
	return !region.bWorkerActive && resizeFrom( region, pMemory, nBytes );
}

bool SIRSharedHeapRegions::resizeFrom( Region& region, void *pMemory, size_t nBytes )
{
	if ( region.Kind == RegionKind::Medium ) {
		return m_Config.bUseTLSF ? region.Medium.TLSF.resizeInPlace( pMemory, static_cast<uint32_t>( nBytes ) )
								 : region.Medium.FreeList.resizeInPlace( pMemory, static_cast<uint32_t>( nBytes ) );
	}
	return region.Kind == RegionKind::Large && region.Pages.resizeInPlace( pMemory, nBytes );
}

uint64_t SIRSharedHeapRegions::getLiveCount( void ) const
{
	uint64_t nLive = 0;
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		SIRScopedLock<SIRMutex> lock( m_pRegions[i].Mutex );
		nLive += m_pRegions[i].bWorkerActive ? m_pRegions[i].nWorkerLive.load( std::memory_order_relaxed ) : m_pRegions[i].nLive;
	}
	return nLive;
}

uint32_t SIRSharedHeapRegions::trimEmpty( void )
{
	uint32_t nTrimmed = 0;
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		Region& region = m_pRegions[i];
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		if ( !region.bWorkerActive && region.Kind != RegionKind::Neutral && neutralize( region ) ) {
			++nTrimmed;
		}
	}
	return nTrimmed;
}

bool SIRSharedHeapRegions::shutdown( void )
{
	// Caller quiesces workers before shutdown, as with other engine heaps.
	if ( m_pRegions == nullptr || getLiveCount() != 0 ) {
		return false;
	}
	trimEmpty();
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		if ( m_pRegions[i].bWorkerActive || m_pRegions[i].Kind != RegionKind::Neutral ) {
			return false;
		}
	}
	SIRMemoryManager *pManager = m_pRegions[0].pSegment->getManager();
	const SIRMemoryDomain eDomain = m_pRegions[0].pSegment->getDomain();
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		if ( m_pRegions[i].bPagesInitialized && !m_pRegions[i].Pages.shutdown() ) {
			return false;
		}
		m_pRegions[i].bPagesInitialized = false;
	}
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		if ( m_Config.bUseTLSF ) {
			m_pRegions[i].Medium.TLSF.~SIRTLSFAllocator();
		} else {
			m_pRegions[i].Medium.FreeList.~SIRFreeListAllocator();
		}
		m_pRegions[i].pSegment->releaseAllocator( this );
		m_pRegions[i].~Region();
	}
	const bool bReleased = pManager->releaseRecyclableMetadata( m_pRegions, uint64_t( m_nRegionCount ) * sizeof( Region ), eDomain );
	m_pRegions = nullptr;
	m_nRegionCount = 0;
	m_nTotalBytes = 0;
	return bReleased;
}

const void *SIRSharedHeapRegions::currentThreadToken( void ) noexcept
{
	static thread_local uint8_t s_nToken = 0;
	return &s_nToken;
}

bool SIRSharedHeapRegions::tryAcquireWorkerRegion( uint32_t iRegion, bool bLarge, WorkerLease& rLease ) noexcept
{
	if ( iRegion >= m_nRegionCount || rLease.m_pHeap != nullptr ) {
		return false;
	}
	Region& region = m_pRegions[iRegion];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
	if ( region.bWorkerActive || region.nLive != 0 || !assign( region, bLarge ? RegionKind::Large : RegionKind::Medium ) ) {
		return false;
	}
	region.nWorkerLive.store( 0, std::memory_order_relaxed );
	region.bWorkerActive = true;
	rLease.m_pHeap = this;
	rLease.m_pThread = currentThreadToken();
	rLease.m_iRegion = iRegion;
	return true;
}

uint32_t SIRSharedHeapRegions::enqueueRemoteFrees( void *const *ppMemory, uint32_t nCount ) noexcept
{
	if ( ppMemory == nullptr || nCount == 0 ) {
		return 0;
	}
	const uint32_t iRegion = indexFor( ppMemory[0] );
	if ( iRegion == UINT32_MAX ) {
		return 0;
	}
	Region& region = m_pRegions[iRegion];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
	if ( !region.bWorkerActive ) {
		return 0;
	}
	uint32_t nAccepted = 0;
	while ( nAccepted < nCount && region.nRemoteCount < REMOTE_FREE_CAPACITY ) {
		void *pMemory = ppMemory[nAccepted];
		if ( indexFor( pMemory ) != iRegion ) {
			break;
		}
		bool bDuplicate = false;
		for ( uint32_t i = 0; i < region.nRemoteCount; ++i ) {
			if ( region.szRemote[i] == pMemory ) {
				bDuplicate = true;
				break;
			}
		}
		if ( bDuplicate ) {
			break;
		}
		region.szRemote[region.nRemoteCount++] = pMemory;
		++nAccepted;
	}
	return nAccepted;
}

bool SIRSharedHeapRegions::tryEnqueueRemoteFree( void *pMemory ) noexcept
{
	return enqueueRemoteFrees( &pMemory, 1 ) == 1;
}

SIRHeapRemoteFreeProgress SIRSharedHeapRegions::drainRemoteLocked( Region& region, uint32_t nMaximum )
{
	SIRHeapRemoteFreeProgress progress{};
	const uint32_t nCount = nMaximum < region.nRemoteCount ? nMaximum : region.nRemoteCount;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		progress.nRejected += !freeFrom( region, region.szRemote[i] );
		++progress.nProcessed;
	}
	region.nRemoteCount -= nCount;
	if ( nCount != 0 && region.nRemoteCount != 0 ) {
		std::memmove( region.szRemote, region.szRemote + nCount, region.nRemoteCount * sizeof( void * ) );
	}
	region.nWorkerLive.store( region.nLive, std::memory_order_relaxed );
	return progress;
}

SIRSharedHeapRegions::WorkerLease::~WorkerLease( void )
{
	// A lease is an explicit worker-lifetime contract, not a movable owner.
	SIR_CHECK( m_pHeap == nullptr && "Release worker region before destroying its lease" );
}

bool SIRSharedHeapRegions::WorkerLease::isOwnerThread( void ) const noexcept
{
	return m_pHeap != nullptr && m_pThread == currentThreadToken();
}

void *SIRSharedHeapRegions::WorkerLease::alloc( size_t nBytes, size_t nAlignment )
{
	if ( !isOwnerThread() || nBytes == 0 || nBytes > m_pHeap->m_nRegionBytes ) {
		return nullptr;
	}
	if ( !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}
	Region& region = m_pHeap->m_pRegions[m_iRegion];
	void *pMemory = m_pHeap->allocateFrom( region, nBytes, nAlignment );
	region.nWorkerLive.store( region.nLive, std::memory_order_relaxed );
	return pMemory;
}

bool SIRSharedHeapRegions::WorkerLease::free( void *pMemory )
{
	if ( !isOwnerThread() ) {
		return false;
	}
	if ( pMemory == nullptr ) {
		return true;
	}
	if ( m_pHeap->indexFor( pMemory ) != m_iRegion ) {
		return false;
	}
	Region& region = m_pHeap->m_pRegions[m_iRegion];
	const bool bFreed = m_pHeap->freeFrom( region, pMemory );
	region.nWorkerLive.store( region.nLive, std::memory_order_relaxed );
	return bFreed;
}

size_t SIRSharedHeapRegions::WorkerLease::getUsableSize( const void *pMemory ) const
{
	if ( !isOwnerThread() || m_pHeap->indexFor( pMemory ) != m_iRegion ) {
		return 0;
	}
	return m_pHeap->usableFrom( m_pHeap->m_pRegions[m_iRegion], pMemory );
}

bool SIRSharedHeapRegions::WorkerLease::resizeInPlace( void *pMemory, size_t nBytes )
{
	if ( !isOwnerThread() || m_pHeap->indexFor( pMemory ) != m_iRegion || nBytes == 0 ) {
		return false;
	}
	if ( nBytes > m_pHeap->m_nRegionBytes ) {
		return false;
	}
	return m_pHeap->resizeFrom( m_pHeap->m_pRegions[m_iRegion], pMemory, nBytes );
}

SIRHeapRemoteFreeProgress SIRSharedHeapRegions::WorkerLease::serviceRemoteFrees( uint32_t nMaximum )
{
	if ( !isOwnerThread() || nMaximum == 0 ) {
		return {};
	}
	Region& region = m_pHeap->m_pRegions[m_iRegion];
	void *szPending[REMOTE_FREE_CAPACITY];
	uint32_t nCount = 0;
	{
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		nCount = nMaximum < region.nRemoteCount ? nMaximum : region.nRemoteCount;
		std::memcpy( szPending, region.szRemote, nCount * sizeof( void * ) );
		region.nRemoteCount -= nCount;
		if ( nCount != 0 && region.nRemoteCount != 0 ) {
			std::memmove( region.szRemote, region.szRemote + nCount, region.nRemoteCount * sizeof( void * ) );
		}
	}
	SIRHeapRemoteFreeProgress progress{ nCount, 0 };
	for ( uint32_t i = 0; i < nCount; ++i ) {
		progress.nRejected += !m_pHeap->freeFrom( region, szPending[i] );
	}
	region.nWorkerLive.store( region.nLive, std::memory_order_relaxed );
	return progress;
}

bool SIRSharedHeapRegions::WorkerLease::tryRelease( SIRHeapRemoteFreeProgress& rProgress ) noexcept
{
	if ( !isOwnerThread() ) {
		return false;
	}
	Region& region = m_pHeap->m_pRegions[m_iRegion];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
	rProgress = m_pHeap->drainRemoteLocked( region, REMOTE_FREE_CAPACITY );
	region.bWorkerActive = false;
	m_pHeap = nullptr;
	m_pThread = nullptr;
	m_iRegion = UINT32_MAX;
	return true;
}
