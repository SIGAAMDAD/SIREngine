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

#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Memory/Heaps/SIRGeneralHeap.h>
#include <Core/Memory/Shared/SIRSharedHeapRegions.h>
#include <Core/Memory/Allocators/SIRCompactBucketAllocator.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <Core/Memory/Allocators/SIRTLSFAllocator.h>
#include <Core/Memory/Allocators/SIRBuddyAllocator.h>
#include <Core/Memory/Allocators/SIRPageRunAllocator.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <cstring>
#include <limits>

SIRGeneralHeap::SIRGeneralHeap( void )
	: m_Config(),
	  m_bInitialized( false )
{
}

bool SIRGeneralHeap::overlap( const SIRMemorySegment *pA, const SIRMemorySegment *pB )
{
	if ( pA == nullptr || pB == nullptr ) {
		return false;
	}
	const uintptr_t nA = reinterpret_cast<uintptr_t>( pA->getBase() );
	const uintptr_t nB = reinterpret_cast<uintptr_t>( pB->getBase() );
	return ( nA <= nB && nB - nA < pA->getReservedBytes() ) || ( nB <= nA && nA - nB < pB->getReservedBytes() );
}

bool SIRGeneralHeap::init( const SIRGeneralHeapConfig& config )
{
	if ( m_bInitialized || config.pSmall == nullptr || config.pSmallSegment == nullptr ) {
		return false;
	}
	if ( config.nSmallMaximumBytes == 0 || config.nSmallMaximumBytes > config.pSmall->getMaximumBytes() ||
		 config.nLargeMinimumBytes <= config.nSmallMaximumBytes ) {
		return false;
	}
	if ( config.pSmall->m_pSegment != config.pSmallSegment ) {
		return false;
	}
	const bool bSharedOnly = config.pMediumSegment == nullptr && config.pLargeSegment == nullptr;
	if ( bSharedOnly ) {
		if ( config.pSharedRegions == nullptr || config.pFreeList != nullptr || config.pTLSF != nullptr ) {
			return false;
		}
		if ( config.pLarge != nullptr || config.pPageRuns != nullptr ) {
			return false;
		}
	} else {
		if ( config.pMediumSegment == nullptr || config.pLargeSegment == nullptr ) {
			return false;
		}
		if ( config.bUsePageRuns ? config.pPageRuns == nullptr : config.pLarge == nullptr ) {
			return false;
		}
		if ( config.bUseTLSF ? config.pTLSF == nullptr : config.pFreeList == nullptr ) {
			return false;
		}
		if ( overlap( config.pSmallSegment, config.pMediumSegment ) || overlap( config.pSmallSegment, config.pLargeSegment ) ||
			 overlap( config.pMediumSegment, config.pLargeSegment ) ) {
			return false;
		}
		if ( config.pSmallSegment->getManager() != config.pMediumSegment->getManager() ||
			 config.pSmallSegment->getManager() != config.pLargeSegment->getManager() ) {
			return false;
		}
		if ( config.pSmallSegment->getDomain() != config.pMediumSegment->getDomain() ||
			 config.pSmallSegment->getDomain() != config.pLargeSegment->getDomain() ) {
			return false;
		}
		const SIRMemorySegment *pMedium = config.bUseTLSF ? config.pTLSF->m_pSegment : config.pFreeList->m_pSegment;
		const SIRMemorySegment *pLarge = config.bUsePageRuns ? config.pPageRuns->m_pSegment : config.pLarge->m_pSegment;
		if ( pMedium != config.pMediumSegment || pLarge != config.pLargeSegment ) {
			return false;
		}
	}
	if ( config.pSharedRegions != nullptr ) {
		if ( !config.pSharedRegions->isConfiguredFor( config.pSmallSegment ) || config.pSharedRegions->overlaps( config.pSmallSegment ) ) {
			return false;
		}
		if ( config.pSharedRegions->overlaps( config.pMediumSegment ) || config.pSharedRegions->overlaps( config.pLargeSegment ) ||
			 config.pSharedRegions->overlaps( config.pPersistentSegment ) ) {
			return false;
		}
	}
	if ( config.pPersistentSegment != nullptr ) {
		if ( config.pPersistentSegment->getManager() != config.pSmallSegment->getManager() ||
			 config.pPersistentSegment->getDomain() != config.pSmallSegment->getDomain() ) {
			return false;
		}
		if ( overlap( config.pPersistentSegment, config.pSmallSegment ) || overlap( config.pPersistentSegment, config.pMediumSegment ) ||
			 overlap( config.pPersistentSegment, config.pLargeSegment ) ) {
			return false;
		}
		if ( config.bUseTLSF ) {
			if ( config.pPersistentTLSF == nullptr || config.pPersistentTLSF == config.pTLSF ||
				 config.pPersistentTLSF->m_pSegment != config.pPersistentSegment ) {
				return false;
			}
			if ( config.pPersistentFreeList != nullptr ) {
				return false;
			}
		} else if ( config.pPersistentFreeList == nullptr || config.pPersistentFreeList == config.pFreeList ||
					config.pPersistentFreeList->m_pSegment != config.pPersistentSegment ) {
			return false;
		}
		if ( !config.bUseTLSF && config.pPersistentTLSF != nullptr ) {
			return false;
		}
	} else if ( config.pPersistentFreeList != nullptr || config.pPersistentTLSF != nullptr ) {
		return false;
	}
	if ( !bSharedOnly && !config.bRetainMediumSmallReserve && config.nSmallMaximumBytes == SIRFixedSlotStorage::MAX_BLOCK_BYTES ) {
		// Backends are externally owned. Release only a pristine reservation;
		// if already in use, keep the original configuration intact.
		if ( config.bUseTLSF ) {
			config.pTLSF->releaseUnusedSmallReservation();
		} else {
			config.pFreeList->releaseUnusedSmallReservation();
		}
	}
	m_Config = config;
	m_SmallRange = { reinterpret_cast<uintptr_t>( config.pSmallSegment->getBase() ), config.pSmallSegment->getReservedBytes() };
	m_nSmallAlignment = config.pSmall->getMinimumAlignment();
	buildRoutes();
	m_bInitialized = true;
	return true;
}

bool SIRGeneralHeap::isConfiguredForDomain( SIRMemoryDomain eDomain ) const noexcept
{
	return m_bInitialized && eDomain < SIRMemoryDomain::MemoryDomainCount && m_Config.pSmallSegment->getDomain() == eDomain &&
		   ( m_Config.pMediumSegment == nullptr || m_Config.pMediumSegment->getDomain() == eDomain ) &&
		   ( m_Config.pLargeSegment == nullptr || m_Config.pLargeSegment->getDomain() == eDomain ) &&
		   ( m_Config.pPersistentSegment == nullptr || m_Config.pPersistentSegment->getDomain() == eDomain );
}

const SIRMemorySegment *SIRGeneralHeap::getBudgetSegment( void ) const noexcept
{
	return m_bInitialized ? m_Config.pSmallSegment : nullptr;
}

bool SIRGeneralHeap::attachThread( void )
{
	return m_bInitialized && m_Config.pSmall->attach();
}

bool SIRGeneralHeap::detachThread( void )
{
	return m_bInitialized && m_Config.pSmall->detach();
}

const SIRMemorySegment *SIRGeneralHeap::segmentForRoute( uint32_t iRoute ) const noexcept
{
	switch ( iRoute ) {
	case 0: return m_Config.pSmallSegment;
	case 1: return m_Config.pMediumSegment;
	case 2: return m_Config.pLargeSegment;
	case 3: return m_Config.pPersistentSegment;
	default: return nullptr;
	}
}

bool SIRGeneralHeap::routeContains( uint32_t iRoute, uintptr_t nPointer ) const noexcept
{
	const SIRMemorySegment *pSegment = segmentForRoute( iRoute );
	return pSegment != nullptr && nPointer - reinterpret_cast<uintptr_t>( pSegment->getBase() ) < pSegment->getReservedBytes();
}

void SIRGeneralHeap::buildRoutes( void )
{
	SIRRouteRange szRanges[4]{};
	for ( uint32_t i = 0; i < 4; ++i ) {
		const SIRMemorySegment *pSegment = segmentForRoute( i );
		if ( pSegment != nullptr ) {
			szRanges[i] = { reinterpret_cast<uintptr_t>( pSegment->getBase() ), pSegment->getReservedBytes() };
		}
	}
	uintptr_t nFirst = szRanges[0].nBase;
	uintptr_t nLast = nFirst + szRanges[0].nBytes;
	for ( uint32_t i = 1; i < 4; ++i ) {
		if ( szRanges[i].nBytes == 0 ) {
			continue;
		}
		if ( szRanges[i].nBase < nFirst ) {
			nFirst = szRanges[i].nBase;
		}
		const uintptr_t nEnd = szRanges[i].nBase + szRanges[i].nBytes;
		if ( nEnd > nLast ) {
			nLast = nEnd;
		}
	}
	m_nRouteBase = nFirst;
	m_nRouteSpan = nLast - nFirst;
	m_nRouteShift = 0;
	while ( ( ( m_nRouteSpan - 1 ) >> m_nRouteShift ) >= 256 ) {
		++m_nRouteShift;
	}
	const uint64_t nBucketBytes = uint64_t( 1 ) << m_nRouteShift;
	for ( uint32_t i = 0; i < 256; ++i ) {
		const uint64_t nStart = uint64_t( i ) * nBucketBytes;
		uint8_t nRoute = 0;
		for ( uint32_t j = 0; j < 4; ++j ) {
			if ( szRanges[j].nBytes == 0 ) {
				continue;
			}
			const uint64_t nBase = szRanges[j].nBase - nFirst;
			if ( nStart < nBase + szRanges[j].nBytes && nBase < nStart + nBucketBytes ) {
				const uint32_t nFull = nStart >= nBase && nStart + nBucketBytes <= nBase + szRanges[j].nBytes ? 0 : 128;
				nRoute = nRoute == 0 ? static_cast<uint8_t>( nFull + j + 1 ) : 255;
			}
		}
		m_RouteTable[i] = nRoute;
	}
}

SIRHeapRoute SIRGeneralHeap::routePointer( const void *pMemory ) const
{
	if ( !m_bInitialized ) {
		return SIRHeapRoute::HeapNone;
	}
	const uintptr_t nPointer = reinterpret_cast<uintptr_t>( pMemory );
	if ( nPointer - m_SmallRange.nBase < m_SmallRange.nBytes ) {
		return SIRHeapRoute::HeapSmall;
	}
	const uint64_t nOffset = nPointer - m_nRouteBase;
	if ( nOffset >= m_nRouteSpan ) {
		return m_Config.pSharedRegions != nullptr && m_Config.pSharedRegions->owns( pMemory ) ? SIRHeapRoute::HeapShared : SIRHeapRoute::HeapNone;
	}
	const uint32_t nRoute = m_RouteTable[nOffset >> m_nRouteShift];
	if ( nRoute == 0 ) {
		return m_Config.pSharedRegions != nullptr && m_Config.pSharedRegions->owns( pMemory ) ? SIRHeapRoute::HeapShared : SIRHeapRoute::HeapNone;
	}
	if ( nRoute <= 4 ) {
		return static_cast<SIRHeapRoute>( nRoute );
	}
	if ( nRoute >= 129 && nRoute <= 132 ) {
		if ( routeContains( nRoute - 129, nPointer ) ) {
			return static_cast<SIRHeapRoute>( nRoute - 128 );
		}
		return m_Config.pSharedRegions != nullptr && m_Config.pSharedRegions->owns( pMemory ) ? SIRHeapRoute::HeapShared : SIRHeapRoute::HeapNone;
	}
	// Only a bucket crossing a segment boundary needs exact comparisons.
	for ( uint32_t i = 0; i < 4; ++i ) {
		if ( routeContains( i, nPointer ) ) {
			return static_cast<SIRHeapRoute>( i + 1 );
		}
	}
	return m_Config.pSharedRegions != nullptr && m_Config.pSharedRegions->owns( pMemory ) ? SIRHeapRoute::HeapShared : SIRHeapRoute::HeapNone;
}

void *SIRGeneralHeap::allocMedium( size_t nBytes, size_t nAlignment )
{
	if ( m_Config.pMediumSegment == nullptr || nBytes > UINT32_MAX || nAlignment > UINT32_MAX ) {
		return nullptr;
	}
	SIRScopedLock<SIRMutex> lock( m_MediumMutex );
	return m_Config.bUseTLSF ? m_Config.pTLSF->alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) )
							 : m_Config.pFreeList->alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) );
}

void *SIRGeneralHeap::allocLarge( size_t nBytes, size_t nAlignment )
{
	if ( m_Config.pLargeSegment == nullptr ) {
		return nullptr;
	}
	SIRScopedLock<SIRMutex> lock( m_LargeMutex );
	return m_Config.bUsePageRuns ? m_Config.pPageRuns->alloc( static_cast<uint64_t>( nBytes ), static_cast<uint64_t>( nAlignment ) )
								 : m_Config.pLarge->alloc( static_cast<uint64_t>( nBytes ), static_cast<uint64_t>( nAlignment ) );
}

void *SIRGeneralHeap::allocRaw( size_t nBytes, size_t nAlignment )
{
	if ( !m_bInitialized || nBytes == 0 || nAlignment == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}
	if ( nBytes <= m_Config.nSmallMaximumBytes && nAlignment <= m_nSmallAlignment ) {
		uint32_t nSeat = UINT32_MAX;
		void *pMemory = m_Config.pSmall->allocAttached( static_cast<uint32_t>( nBytes ), &nSeat );
		if ( pMemory != nullptr ) {
			return pMemory;
		}
		if ( nSeat == UINT32_MAX && m_Config.pSmall->attach( &nSeat ) ) {
			pMemory = m_Config.pSmall->allocSeat( nSeat, static_cast<uint32_t>( nBytes ) );
			if ( pMemory != nullptr ) {
				return pMemory;
			}
		}
		if ( nSeat != UINT32_MAX ) {
			// Bounded service on exhaustion, never on a successful local allocation.
			if ( m_Config.pSmall->hasPendingOrphans() ) {
				m_Config.pSmall->serviceOrphans( 128 );
			}
			if ( m_Config.pSmall->servicePending( 128 ) != 0 ) {
				pMemory = m_Config.pSmall->allocSeat( nSeat, static_cast<uint32_t>( nBytes ) );
				if ( pMemory != nullptr ) {
					return pMemory;
				}
			}
		}
	}
	if ( m_Config.pSharedRegions != nullptr ) {
		void *pMemory = m_Config.pSharedRegions->alloc( nBytes, nAlignment );
		if ( pMemory != nullptr || m_Config.pMediumSegment == nullptr ) {
			return pMemory;
		}
	}
	// Never hold two backend locks. Pointer classification routes release to
	// the actual allocator, independent of the original requested size.
	if ( nBytes < m_Config.nLargeMinimumBytes ) {
		void *pMemory = allocMedium( nBytes, nAlignment );
		return pMemory != nullptr || !m_Config.bAllowCapacityBorrowing ? pMemory : allocLarge( nBytes, nAlignment );
	}
	void *pMemory = allocLarge( nBytes, nAlignment );
	return pMemory != nullptr || !m_Config.bAllowCapacityBorrowing ? pMemory : allocMedium( nBytes, nAlignment );
}

void *SIRGeneralHeap::alloc( size_t nBytes )
{
	return allocRaw( nBytes, 16 );
}

void *SIRGeneralHeap::allocAligned( size_t nBytes, size_t nAlignment )
{
	return allocRaw( nBytes, nAlignment );
}

void *SIRGeneralHeap::allocPersistent( size_t nBytes, size_t nAlignment )
{
	if ( !m_bInitialized || m_Config.pPersistentSegment == nullptr || nBytes == 0 ) {
		return nullptr;
	}
	if ( nBytes > UINT32_MAX || nAlignment > UINT32_MAX || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}
	SIRScopedLock<SIRMutex> lock( m_PersistentMutex );
	return m_Config.bUseTLSF ? m_Config.pPersistentTLSF->alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) )
							 : m_Config.pPersistentFreeList->alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) );
}

void *SIRGeneralHeap::allocZeroed( size_t nCount, size_t nBytes )
{
	if ( nBytes != 0 && nCount > SIZE_MAX / nBytes ) {
		return nullptr;
	}
	const size_t nTotal = nCount * nBytes;
	void *pMemory = alloc( nTotal );
	if ( pMemory != nullptr ) {
		std::memset( pMemory, 0, nTotal );
	}
	return pMemory;
}

size_t SIRGeneralHeap::getUsableSize( const void *pMemory ) const
{
	switch ( routePointer( pMemory ) ) {
	case SIRHeapRoute::HeapShared:
		return m_Config.pSharedRegions->getUsableSize( pMemory );
	case SIRHeapRoute::HeapSmall:
		return m_Config.pSmall->getUsableSize( pMemory );
	case SIRHeapRoute::HeapMedium: {
		SIRScopedLock<SIRMutex> lock( m_MediumMutex );
		return m_Config.bUseTLSF ? m_Config.pTLSF->getUsableSize( pMemory ) : m_Config.pFreeList->getUsableSize( pMemory );
	}
	case SIRHeapRoute::HeapLarge: {
		SIRScopedLock<SIRMutex> lock( m_LargeMutex );
		return ( ( size_t )( m_Config.bUsePageRuns ? m_Config.pPageRuns->getUsableSize( pMemory ) : m_Config.pLarge->getUsableSize( pMemory ) ) );
	}
	case SIRHeapRoute::HeapPersistent: {
		SIRScopedLock<SIRMutex> lock( m_PersistentMutex );
		return m_Config.bUseTLSF ? m_Config.pPersistentTLSF->getUsableSize( pMemory ) : m_Config.pPersistentFreeList->getUsableSize( pMemory );
	}
	default:
		return 0;
	}
}

bool SIRGeneralHeap::owns( const void *pMemory ) const
{
	return routePointer( pMemory ) != SIRHeapRoute::HeapNone;
}

bool SIRGeneralHeap::tryFree( void *pMemory )
{
	if ( pMemory == nullptr ) {
		return true;
	}
	switch ( routePointer( pMemory ) ) {
	case SIRHeapRoute::HeapShared:
		return m_Config.pSharedRegions->free( pMemory );
	case SIRHeapRoute::HeapSmall: {
		const bool bFreed = m_Config.pSmall->free( pMemory );
		if ( bFreed ) {
			if ( m_Config.pSmall->hasPendingOrphans() ) {
				m_Config.pSmall->serviceOrphans( 128 );
			}
		}
		return bFreed;
	}
	case SIRHeapRoute::HeapMedium: {
		SIRScopedLock<SIRMutex> lock( m_MediumMutex );
		return m_Config.bUseTLSF ? m_Config.pTLSF->free( pMemory ) : m_Config.pFreeList->free( pMemory );
	}
	case SIRHeapRoute::HeapLarge: {
		SIRScopedLock<SIRMutex> lock( m_LargeMutex );
		return m_Config.bUsePageRuns ? m_Config.pPageRuns->free( pMemory ) : m_Config.pLarge->free( pMemory );
	}
	case SIRHeapRoute::HeapPersistent: {
		SIRScopedLock<SIRMutex> lock( m_PersistentMutex );
		return m_Config.bUseTLSF ? m_Config.pPersistentTLSF->free( pMemory ) : m_Config.pPersistentFreeList->free( pMemory );
	}
	default:
		return false;
	}
}

void SIRGeneralHeap::free( void *pMemory )
{
	static_cast<void>( tryFree( pMemory ) );
}

void *SIRGeneralHeap::realloc( void *pMemory, size_t nNewBytes )
{
	return reallocAligned( pMemory, nNewBytes, 16 );
}

void *SIRGeneralHeap::reallocAligned( void *pMemory, size_t nNewBytes, size_t nAlignment )
{
	if ( pMemory == nullptr ) {
		return allocAligned( nNewBytes, nAlignment );
	}
	if ( nNewBytes == 0 ) {
		free( pMemory );
		return nullptr;
	}
	if ( !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}
	const SIRHeapRoute eRoute = routePointer( pMemory );
	if ( ( reinterpret_cast<uintptr_t>( pMemory ) & ( nAlignment - 1 ) ) == 0 ) {
		switch ( eRoute ) {
		case SIRHeapRoute::HeapShared:
			if ( m_Config.pSharedRegions->resizeInPlace( pMemory, nNewBytes ) ) {
				return pMemory;
			}
			break;
		case SIRHeapRoute::HeapMedium: {
			SIRScopedLock<SIRMutex> lock( m_MediumMutex );
			if ( nNewBytes <= UINT32_MAX && ( m_Config.bUseTLSF ? m_Config.pTLSF->resizeInPlace( pMemory, static_cast<uint32_t>( nNewBytes ) )
																: m_Config.pFreeList->resizeInPlace( pMemory, static_cast<uint32_t>( nNewBytes ) ) ) ) {
				return pMemory;
			}
			break;
		}
		case SIRHeapRoute::HeapPersistent: {
			SIRScopedLock<SIRMutex> lock( m_PersistentMutex );
			if ( nNewBytes <= UINT32_MAX &&
				 ( m_Config.bUseTLSF ? m_Config.pPersistentTLSF->resizeInPlace( pMemory, static_cast<uint32_t>( nNewBytes ) )
									 : m_Config.pPersistentFreeList->resizeInPlace( pMemory, static_cast<uint32_t>( nNewBytes ) ) ) ) {
				return pMemory;
			}
			break;
		}
		case SIRHeapRoute::HeapLarge: {
			if ( m_Config.bUsePageRuns ) {
				SIRScopedLock<SIRMutex> lock( m_LargeMutex );
				if ( m_Config.pPageRuns->resizeInPlace( pMemory, nNewBytes ) ) {
					return pMemory;
				}
			}
			break;
		}
		default:
			break;
		}
	}
	const size_t nOldCapacity = getUsableSize( pMemory );
	if ( nOldCapacity == 0 ) {
		return nullptr;
	}
	if ( nNewBytes <= nOldCapacity && ( reinterpret_cast<uintptr_t>( pMemory ) & ( nAlignment - 1 ) ) == 0 ) {
		return pMemory;
	}
	void *pNew = eRoute == SIRHeapRoute::HeapPersistent ? allocPersistent( nNewBytes, nAlignment ) : allocAligned( nNewBytes, nAlignment );
	if ( pNew == nullptr ) {
		return nullptr;
	}
	std::memcpy( pNew, pMemory, nOldCapacity < nNewBytes ? nOldCapacity : nNewBytes );
	if ( !tryFree( pMemory ) ) {
		tryFree( pNew );
		return nullptr;
	}
	return pNew;
}

uint32_t SIRGeneralHeap::serviceThread( uint32_t nMaximum )
{
	if ( !m_bInitialized || nMaximum == 0 ) {
		return 0;
	}
	return m_Config.pSmall->servicePending( nMaximum );
}

uint32_t SIRGeneralHeap::drainRemote( void )
{
	return m_bInitialized ? m_Config.pSmall->drainRemote() : 0;
}

bool SIRGeneralHeap::shutdown( void )
{
	if ( !m_bInitialized ) {
		return true;
	}
	// Backend lifetimes are external; live objects must be freed before teardown.
	if ( m_Config.pSmall->getLiveCount() != 0 ) {
		return false;
	}
	if ( m_Config.pSharedRegions != nullptr && m_Config.pSharedRegions->getLiveCount() != 0 ) {
		return false;
	}
	if ( m_Config.pMediumSegment != nullptr ) {
		SIRScopedLock<SIRMutex> lock( m_MediumMutex );
		if ( m_Config.bUseTLSF ? m_Config.pTLSF->getAllocationCount() != 0 : m_Config.pFreeList->getAllocationCount() != 0 ) {
			return false;
		}
	}
	if ( m_Config.pLargeSegment != nullptr ) {
		SIRScopedLock<SIRMutex> lock( m_LargeMutex );
		if ( ( m_Config.bUsePageRuns ? m_Config.pPageRuns->getAllocationCount() : m_Config.pLarge->getAllocationCount() ) != 0 ) {
			return false;
		}
	}
	if ( m_Config.pPersistentSegment != nullptr ) {
		SIRScopedLock<SIRMutex> lock( m_PersistentMutex );
		if ( m_Config.bUseTLSF ? m_Config.pPersistentTLSF->getAllocationCount() != 0 : m_Config.pPersistentFreeList->getAllocationCount() != 0 ) {
			return false;
		}
	}
	m_bInitialized = false;
	return true;
}

uint32_t SIRGeneralHeap::allocMany( void **ppMemory, uint32_t nCount, size_t nBytes, size_t nAlignment )
{
	if ( ppMemory == nullptr || !m_bInitialized || nBytes == 0 ) {
		return 0;
	}
	if ( !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return 0;
	}
	uint32_t nAllocated = 0;
	if ( nBytes <= m_Config.nSmallMaximumBytes && nAlignment <= m_nSmallAlignment ) {
		if ( m_Config.pSmall->getAttachedSeat() != UINT32_MAX || m_Config.pSmall->attach() ) {
			nAllocated = m_Config.pSmall->allocMany( ppMemory, nCount, static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) );
		}
	}
	// Amortize shared-region locking and affinity lookup for bulk requests.
	if ( m_Config.pSharedRegions != nullptr && nAllocated < nCount ) {
		nAllocated += m_Config.pSharedRegions->allocMany( ppMemory + nAllocated, nCount - nAllocated, nBytes, nAlignment );
	}
	// Fixed-route bulk work amortizes the facade lock.
	if ( m_Config.pSharedRegions == nullptr && nBytes > m_Config.nSmallMaximumBytes ) {
		const bool bMedium = nBytes < m_Config.nLargeMinimumBytes;
		while ( nAllocated < nCount ) {
			const uint32_t nEnd = nCount - nAllocated > 64 ? nAllocated + 64 : nCount;
			SIRScopedLock<SIRMutex> lock( bMedium ? m_MediumMutex : m_LargeMutex );
			for ( ; nAllocated < nEnd; ++nAllocated ) {
				void *pMemory = nullptr;
				if ( bMedium && nBytes <= UINT32_MAX && nAlignment <= UINT32_MAX ) {
					pMemory = m_Config.bUseTLSF ? m_Config.pTLSF->alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) )
												: m_Config.pFreeList->alloc( static_cast<uint32_t>( nBytes ), static_cast<uint32_t>( nAlignment ) );
				} else if ( !bMedium ) {
					pMemory = m_Config.bUsePageRuns ? m_Config.pPageRuns->alloc( nBytes, nAlignment ) : m_Config.pLarge->alloc( nBytes, nAlignment );
				}
				if ( pMemory == nullptr ) {
					break;
				}
				ppMemory[nAllocated] = pMemory;
			}
			if ( nAllocated != nEnd ) {
				break;
			}
		}
	}
	while ( nAllocated < nCount ) {
		void *pMemory = allocRaw( nBytes, nAlignment );
		if ( pMemory == nullptr ) {
			break;
		}
		ppMemory[nAllocated++] = pMemory;
	}
	return nAllocated;
}

uint32_t SIRGeneralHeap::freeMany( void *const *ppMemory, uint32_t nCount )
{
	if ( ppMemory == nullptr || !m_bInitialized ) {
		return 0;
	}
	uint32_t nFreed = 0;
	uint32_t i = 0;
	while ( i < nCount ) {
		const SIRHeapRoute eRoute = routePointer( ppMemory[i] );
		if ( eRoute == SIRHeapRoute::HeapMedium || eRoute == SIRHeapRoute::HeapLarge ) {
			const bool bMedium = eRoute == SIRHeapRoute::HeapMedium;
			const uint32_t nEnd = nCount - i > 64 ? i + 64 : nCount;
			SIRScopedLock<SIRMutex> lock( bMedium ? m_MediumMutex : m_LargeMutex );
			do {
				void *pMemory = ppMemory[i++];
				if ( bMedium ) {
					nFreed += m_Config.bUseTLSF ? m_Config.pTLSF->free( pMemory ) : m_Config.pFreeList->free( pMemory );
				} else {
					nFreed += m_Config.bUsePageRuns ? m_Config.pPageRuns->free( pMemory ) : m_Config.pLarge->free( pMemory );
				}
			} while ( i < nEnd && routePointer( ppMemory[i] ) == eRoute );
			continue;
		}
		if ( eRoute == SIRHeapRoute::HeapShared ) {
			const uint32_t nStart = i++;
			while ( i < nCount && routePointer( ppMemory[i] ) == SIRHeapRoute::HeapShared ) {
				++i;
			}
			nFreed += m_Config.pSharedRegions->freeMany( ppMemory + nStart, i - nStart );
			continue;
		}
		if ( eRoute != SIRHeapRoute::HeapSmall ) {
			nFreed += tryFree( ppMemory[i++] );
			continue;
		}
		const uint32_t nStart = i++;
		while ( i < nCount && routePointer( ppMemory[i] ) == SIRHeapRoute::HeapSmall ) {
			++i;
		}
		nFreed += m_Config.pSmall->freeMany( ppMemory + nStart, i - nStart );
	}
	if ( m_Config.pSmall->hasPendingOrphans() ) {
		m_Config.pSmall->serviceOrphans( 128 );
	}
	return nFreed;
}
