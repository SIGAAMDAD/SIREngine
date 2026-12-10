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
#include <Core/Math/SIRMath.h>
#include <new>

struct alignas( 64 ) SIRSharedHeapRegions::Region
{
	SIRMemorySegment *pSegment = nullptr;
	mutable SIRMutex Mutex;
	RegionKind Kind = RegionKind::Neutral;
	uint32_t nLive = 0;
	bool bPagesInitialized = false;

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
	if ( nPageMetadata == 0 || nCount == 0 || nPageMetadata > UINT64_MAX - sizeof( Region ) - 64 ) {
		return 0;
	}
	const uint64_t nPerRegion = nPageMetadata + sizeof( Region ) + 64;
	return nPerRegion <= UINT64_MAX / nCount ? nPerRegion * nCount : 0;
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
	Region *pRegions =
		static_cast<Region *>( pFirst->getManager()->allocateMetadata( uint64_t( nCount ) * sizeof( Region ), alignof( Region ), pFirst->getDomain() ) );
	if ( pRegions == nullptr ) {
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
		if ( !( m_Config.bUseTLSF ? region.Medium.TLSF.init( region.pSegment, 65536, 0 ) : region.Medium.FreeList.init( region.pSegment, 65536, 0 ) ) ) {
			return false;
		}
	} else if ( kind == RegionKind::Large && !region.bPagesInitialized ) {
		if ( !region.Pages.init( region.pSegment ) ) {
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

	static thread_local uint8_t nWorkerMarker = 0;
	static thread_local RegionBinding binding{ nullptr, UINT32_MAX, UINT32_MAX };
	if ( binding.pOwner != this ) {
		binding = { this, UINT32_MAX, UINT32_MAX };
	}
	uint32_t& nPreferred = kind == RegionKind::Medium ? binding.nMedium : binding.nLarge;
	const uint32_t nFirst =
		nPreferred < m_nRegionCount
			? nPreferred
			: static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( &nWorkerMarker ) >> 12 ) ^ ( reinterpret_cast<uintptr_t>( &nWorkerMarker ) >> 19 ) ) %
				  m_nRegionCount;
	// A successful allocation touches only the cached region and its lock.
	{
		Region& region = m_pRegions[nFirst];
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		if ( region.Kind == kind ) {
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

size_t SIRSharedHeapRegions::getUsableSize( const void *pMemory ) const
{
	const uint32_t nIndex = indexFor( pMemory );
	if ( nIndex == UINT32_MAX ) {
		return 0;
	}
	const Region& region = m_pRegions[nIndex];
	SIRScopedLock<SIRMutex> lock( region.Mutex );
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
		nLive += m_pRegions[i].nLive;
	}
	return nLive;
}

uint32_t SIRSharedHeapRegions::trimEmpty( void )
{
	uint32_t nTrimmed = 0;
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		Region& region = m_pRegions[i];
		SIRScopedLock<SIRMutex> lock( region.Mutex );
		if ( region.Kind != RegionKind::Neutral && neutralize( region ) ) {
			++nTrimmed;
		}
	}
	return nTrimmed;
}

bool SIRSharedHeapRegions::shutdown( void )
{
	// Caller quiesces workers before shutdown, as with other engine heaps.
	if ( getLiveCount() != 0 ) {
		return false;
	}
	trimEmpty();
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		if ( m_pRegions[i].Kind != RegionKind::Neutral ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < m_nRegionCount; ++i ) {
		if ( m_Config.bUseTLSF ) {
			m_pRegions[i].Medium.TLSF.~SIRTLSFAllocator();
		} else {
			m_pRegions[i].Medium.FreeList.~SIRFreeListAllocator();
		}
		m_pRegions[i].~Region();
	}
	m_pRegions = nullptr;
	m_nRegionCount = 0;
	m_nTotalBytes = 0;
	return true;
}
