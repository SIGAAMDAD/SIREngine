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

#include <Core/Memory/Allocators/SIRCacheAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <new>

SIRCacheAllocator::SIRCacheAllocator( void )
	: m_Buddy(),
	  m_pSegment( nullptr ),
	  m_pEntries( nullptr ),
	  m_pActiveIndices( nullptr ),
	  m_pBase( nullptr ),
	  m_nEntryCount( 0 ),
	  m_nPageSize( 0 ),
	  m_nFreshIndex( 0 ),
	  m_nFreeHead( SIR_CACHE_NONE ),
	  m_nClockHand( 0 ),
	  m_nLiveCount( 0 ),
	  m_nEvicted( 0 )
{
}

uint64_t SIRCacheAllocator::getRequiredMetadataBytes( uint64_t nSegmentBytes, uint64_t nMinimumBlockBytes, uint32_t nMaxEntries )
{
	if ( nSegmentBytes > UINT32_MAX || nMaxEntries == 0 ) {
		return 0;
	}
	const uint64_t nPageBytes = SIRVirtualMemory::getPageSize();
	const uint64_t nBuddy = SIRBuddyAllocator::getRequiredMetadataBytes( nSegmentBytes, nMinimumBlockBytes == 0 ? nPageBytes : nMinimumBlockBytes );
	if ( nBuddy == 0 ) {
		return 0;
	}
	// Entries and dense CLOCK indices share one recyclable metadata allocation.
	return nBuddy + SIR_ALIGN_UP( uint64_t( nMaxEntries ) * ( sizeof( SIRCacheDesc ) + 2 * sizeof( uint32_t ) ), nPageBytes );
}

bool SIRCacheAllocator::init( SIRMemorySegment *pSegment, uint32_t nMaxEntries, uint64_t nMinimumBlockBytes )
{
	if ( m_pEntries != nullptr || pSegment == nullptr || nMaxEntries == 0 || pSegment->getReservedBytes() > UINT32_MAX || m_nGenerationSeed == 0 ) {
		return false;
	}
	SIRMemoryManager *pManager = pSegment->getManager();
	if ( pManager == nullptr ) {
		return false;
	}

	const uint64_t nDescriptorBytes = static_cast<uint64_t>( nMaxEntries ) * sizeof( SIRCacheDesc );
	const uint64_t nTotalBytes = nDescriptorBytes + static_cast<uint64_t>( nMaxEntries ) * 2 * sizeof( uint32_t );
	uint8_t *pMetadata = static_cast<uint8_t *>( pManager->allocateRecyclableMetadata( nTotalBytes, pSegment->getDomain() ) );
	if ( pMetadata == nullptr ) {
		return false;
	}
	if ( !m_Buddy.init( pSegment, nMinimumBlockBytes ) ) {
		pManager->releaseRecyclableMetadata( pMetadata, nTotalBytes, pSegment->getDomain() );
		return false;
	}

	m_pSegment = pSegment;
	m_pEntries = reinterpret_cast<SIRCacheDesc *>( pMetadata );
	m_pActiveIndices = reinterpret_cast<uint32_t *>( pMetadata + nDescriptorBytes );
	m_pActiveSlots = m_pActiveIndices + nMaxEntries;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_nEntryCount = nMaxEntries;
	m_nPageSize = static_cast<uint32_t>( pSegment->getPageSize() );
	for ( uint32_t i = 0; i < nMaxEntries; ++i ) {
		m_pEntries[i].nGeneration = m_nGenerationSeed;
	}
	return true;
}

uint8_t *SIRCacheAllocator::entryAddress( const SIRCacheDesc& desc ) const
{
	return m_pBase + desc.nOffset;
}

SIRCacheDesc *SIRCacheAllocator::validate( SIRCacheHandle handle )
{
	if ( m_pEntries == nullptr || handle.nIndex >= m_nFreshIndex || handle.nGeneration == 0 ) {
		return nullptr;
	}
	SIRCacheDesc *pDesc = m_pEntries + handle.nIndex;
	return ( pDesc->nFlags & SIR_CACHE_LIVE ) != 0 && pDesc->nGeneration == handle.nGeneration ? pDesc : nullptr;
}

bool SIRCacheAllocator::acquireIndex( uint32_t *pIndex )
{
	if ( m_nFreeHead != SIR_CACHE_NONE ) {
		*pIndex = m_nFreeHead;
		m_nFreeHead = m_pEntries[m_nFreeHead].nNextFree;
		return true;
	}
	if ( m_nFreshIndex == m_nEntryCount ) {
		return false;
	}
	*pIndex = m_nFreshIndex++;
	return true;
}

void SIRCacheAllocator::returnIndex( uint32_t nIndex )
{
	SIRCacheDesc& desc = m_pEntries[nIndex];
	desc.nNextFree = m_nFreeHead;
	m_nFreeHead = nIndex;
}

void SIRCacheAllocator::swapActive( uint32_t iFirst, uint32_t iSecond ) noexcept
{
	if ( iFirst == iSecond ) {
		return;
	}
	const uint32_t nFirst = m_pActiveIndices[iFirst];
	const uint32_t nSecond = m_pActiveIndices[iSecond];
	m_pActiveIndices[iFirst] = nSecond;
	m_pActiveIndices[iSecond] = nFirst;
	m_pActiveSlots[nFirst] = iSecond;
	m_pActiveSlots[nSecond] = iFirst;
}

void SIRCacheAllocator::normalizeClock( void ) noexcept
{
	if ( m_nClockHand >= m_nEvictableCount ) {
		m_nClockHand = 0;
	}
}

bool SIRCacheAllocator::evictIndex( uint32_t nIndex, bool bEvicted )
{
	SIRCacheDesc& desc = m_pEntries[nIndex];
	if ( ( desc.nFlags & SIR_CACHE_LIVE ) == 0 || desc.nPinCount != 0 ) {
		return false;
	}
	const uint32_t nLeaf = desc.nOffset >> m_Buddy.m_nMinShift;
	const uint8_t nOrder = m_Buddy.m_pAllocatedOrders[nLeaf];
	SIR_ASSERT( nOrder <= m_Buddy.m_nRootOrder );
	SIR_ASSERT( m_Buddy.m_pFreeNext[nLeaf] == nIndex );
	m_Buddy.freeOwnedLeaf( nLeaf, nOrder );
	// The eligible prefix excludes every pinned allocation. Remove in O(1).
	swapActive( m_pActiveSlots[nIndex], --m_nEvictableCount );
	swapActive( m_nEvictableCount, --m_nLiveCount );
	normalizeClock();

	// The free-list uses nNextFree in place of nOffset. Offset and pin count
	// are inaccessible until the entry is fully initialized on reuse.
	desc.nFlags = 0;
	++desc.nGeneration;
	if ( desc.nGeneration != 0 ) {
		returnIndex( nIndex );
	}
	if ( bEvicted ) {
		++m_nEvicted;
	}
	return true;
}

bool SIRCacheAllocator::evictOne( void )
{
	return evictBounded( UINT32_MAX );
}

bool SIRCacheAllocator::evictBounded( uint32_t nMaximumCandidates )
{
	if ( m_pEntries == nullptr || m_nEvictableCount == 0 ) {
		return false;
	}
	// One revolution suffices. Remember the first entry whose reference bit
	// was cleared: it is exactly the entry a second CLOCK revolution would
	// evict if the first revolution finds no unreferenced, unpinned entry.
	const uint32_t nScanCount = nMaximumCandidates < m_nEvictableCount ? nMaximumCandidates : m_nEvictableCount;
	uint32_t nFirstSecondChance = SIR_CACHE_NONE;
	uint32_t nFirstSecondChanceSlot = 0;
	for ( uint32_t nScan = 0; nScan < nScanCount; ++nScan ) {
		const uint32_t nSlot = m_nClockHand;
		const uint32_t nIndex = m_pActiveIndices[nSlot];
		if ( ++m_nClockHand == m_nEvictableCount ) {
			m_nClockHand = 0;
		}
		SIRCacheDesc& desc = m_pEntries[nIndex];
		if ( ( desc.nFlags & SIR_CACHE_REFERENCED ) != 0 ) {
			desc.nFlags &= ~SIR_CACHE_REFERENCED;
			if ( nFirstSecondChance == SIR_CACHE_NONE ) {
				nFirstSecondChance = nIndex;
				nFirstSecondChanceSlot = nSlot;
			}
			continue;
		}
		return evictIndex( nIndex, true );
	}
	if ( nFirstSecondChance == SIR_CACHE_NONE || nScanCount < m_nEvictableCount ) {
		return false;
	}
	m_nClockHand = nFirstSecondChanceSlot + 1;
	if ( m_nClockHand == m_nEvictableCount ) {
		m_nClockHand = 0;
	}
	return evictIndex( nFirstSecondChance, true );
}

void *SIRCacheAllocator::allocateWithEviction( uint32_t nBytes, bool bNeedsIndex )
{
	constexpr uint32_t MAXIMUM_SCAN = 4096;
	constexpr uint32_t MAXIMUM_VICTIMS = 64;
	uint64_t nBlockBytes = m_Buddy.getMinimumBlockBytes();
	while ( nBlockBytes < nBytes ) {
		nBlockBytes <<= 1;
	}
	const uint32_t nLeaves = static_cast<uint32_t>( nBlockBytes >> m_Buddy.m_nMinShift );
	uint32_t nWork = 0;
	for ( uint32_t i = 0; i < m_nEvictableCount && nWork < MAXIMUM_SCAN; ++i ) {
		++nWork;
		const SIRCacheDesc& candidate = m_pEntries[m_pActiveIndices[m_nClockHand]];
		if ( ++m_nClockHand == m_nEvictableCount ) {
			m_nClockHand = 0;
		}
		const uint64_t nStart = candidate.nOffset & ~( nBlockBytes - 1 );
		const uint32_t nLeaf = static_cast<uint32_t>( nStart >> m_Buddy.m_nMinShift );
		const uint32_t nEnd = nLeaf + nLeaves;
		uint32_t szVictims[MAXIMUM_VICTIMS];
		uint32_t nVictims = 0;
		bool bReusable = !bNeedsIndex;
		uint32_t j = nLeaf;
		// A candidate is a live block within this aligned buddy interval. The
		// partition headers let us skip entire free runs and allocated blocks.
		// Allocated leaves reuse their otherwise inactive free-next word as
		// the descriptor index. No extra allocation or global descriptor scan.
		while ( j < nEnd && nWork < MAXIMUM_SCAN ) {
			++nWork;
			const uint8_t nAllocated = m_Buddy.m_pAllocatedOrders[j];
			if ( nAllocated <= m_Buddy.m_nRootOrder ) {
				const uint32_t nIndex = m_Buddy.m_pFreeNext[j];
				const SIRCacheDesc& desc = m_pEntries[nIndex];
				if ( desc.nPinCount != 0 || nVictims == MAXIMUM_VICTIMS ) {
					break;
				}
				bReusable |= desc.nGeneration != UINT32_MAX;
				szVictims[nVictims++] = nIndex;
				j += 1u << nAllocated;
			} else {
				const uint8_t nFree = m_Buddy.m_pFreeOrders[j];
				if ( nFree > m_Buddy.m_nRootOrder ) {
					break;
				}
				j += 1u << nFree;
			}
		}
		if ( j < nEnd || nVictims == 0 || !bReusable ) {
			continue;
		}
		// Reserve backing before invalidating any existing cache handle.
		if ( !m_pSegment->commit( nStart, nBlockBytes ) ) {
			continue;
		}
		m_Buddy.setCommitState( ( m_Buddy.m_nLeafCount + nLeaf ) / nLeaves, SIRBuddyAllocator::SIR_COMMIT_FULL );
		m_Buddy.setLeafCommitRange( nLeaf, nLeaves, true );
		for ( uint32_t k = 0; k < nVictims; ++k ) {
			if ( !evictIndex( szVictims[k], true ) ) {
				return nullptr;
			}
		}
		return m_Buddy.allocPreparedCacheBlock( nStart, nBlockBytes );
	}
	return nullptr;
}

void *SIRCacheAllocator::alloc( uint32_t nBytes, uint32_t nAlignment, SIRCacheHandle *pHandle )
{
	// Reject requests Buddy can never satisfy before evicting any live data.
	if ( m_pEntries == nullptr || pHandle == nullptr || nBytes == 0 || nBytes > m_Buddy.getCapacity() || !SIR_IS_POWER_OF_TWO( nAlignment ) ||
		 nAlignment > m_nPageSize ) {
		return nullptr;
	}

	uint32_t nIndex = SIR_CACHE_NONE;
	const bool bReserved = acquireIndex( &nIndex );
	if ( !bReserved && m_nEvictableCount == 0 ) {
		return nullptr;
	}
	void *pMemory = m_Buddy.alloc( nBytes, nAlignment );
	if ( pMemory == nullptr ) {
		pMemory = allocateWithEviction( nBytes, !bReserved );
	}
	if ( pMemory == nullptr ) {
		if ( bReserved ) {
			returnIndex( nIndex );
		}
		return nullptr;
	}
	if ( !bReserved && !acquireIndex( &nIndex ) ) {
		bool bEvicted = false;
		for ( uint32_t i = 0; i < m_nEvictableCount && i < 4096; ++i ) {
			const uint32_t nVictim = m_pActiveIndices[m_nClockHand];
			if ( ++m_nClockHand == m_nEvictableCount ) {
				m_nClockHand = 0;
			}
			const SIRCacheDesc& desc = m_pEntries[nVictim];
			if ( desc.nPinCount == 0 && desc.nGeneration != UINT32_MAX ) {
				bEvicted = evictIndex( nVictim, true );
				break;
			}
		}
		if ( !bEvicted || !acquireIndex( &nIndex ) ) {
			m_Buddy.free( pMemory );
			return nullptr;
		}
	}

	SIRCacheDesc& desc = m_pEntries[nIndex];
	desc.nOffset = static_cast<uint32_t>( reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase ) );
	desc.nPinCount = 0;
	m_pActiveSlots[nIndex] = m_nLiveCount;
	desc.nFlags = SIR_CACHE_LIVE | SIR_CACHE_REFERENCED;
	m_pActiveIndices[m_nLiveCount++] = nIndex;
	if ( m_pActiveSlots[nIndex] != m_nEvictableCount ) {
		swapActive( m_pActiveSlots[nIndex], m_nEvictableCount );
	}
	++m_nEvictableCount;
	m_Buddy.m_pFreeNext[desc.nOffset >> m_Buddy.m_nMinShift] = nIndex;
	pHandle->nIndex = nIndex;
	pHandle->nGeneration = desc.nGeneration;
	return pMemory;
}

void *SIRCacheAllocator::resolve( SIRCacheHandle handle )
{
	SIRCacheDesc *pDesc = validate( handle );
	if ( pDesc == nullptr ) {
		return nullptr;
	}
	if ( ( pDesc->nFlags & SIR_CACHE_REFERENCED ) == 0 ) {
		pDesc->nFlags |= SIR_CACHE_REFERENCED;
	}
	return entryAddress( *pDesc );
}

uint64_t SIRCacheAllocator::getUsableSize( SIRCacheHandle handle )
{
	SIRCacheDesc *pDesc = validate( handle );
	return pDesc != nullptr ? m_Buddy.getUsableSize( entryAddress( *pDesc ) ) : 0;
}

uint32_t SIRCacheAllocator::resolveMany( const SIRCacheHandle *pHandles, void **ppMemory, uint32_t nCount )
{
	if ( pHandles == nullptr || ppMemory == nullptr ) {
		return 0;
	}
	uint32_t nResolved = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		ppMemory[i] = resolve( pHandles[i] );
		nResolved += ppMemory[i] != nullptr;
	}
	return nResolved;
}

void *SIRCacheAllocator::pin( SIRCacheHandle handle )
{
	SIRCacheDesc *pDesc = validate( handle );
	if ( pDesc == nullptr || pDesc->nPinCount == UINT32_MAX ) {
		return nullptr;
	}
	if ( pDesc->nPinCount++ == 0 ) {
		swapActive( m_pActiveSlots[handle.nIndex], --m_nEvictableCount );
		normalizeClock();
	}
	if ( ( pDesc->nFlags & SIR_CACHE_REFERENCED ) == 0 ) {
		pDesc->nFlags |= SIR_CACHE_REFERENCED;
	}
	return entryAddress( *pDesc );
}

bool SIRCacheAllocator::touch( SIRCacheHandle handle )
{
	SIRCacheDesc *pDesc = validate( handle );
	if ( pDesc == nullptr ) {
		return false;
	}
	if ( ( pDesc->nFlags & SIR_CACHE_REFERENCED ) == 0 ) {
		pDesc->nFlags |= SIR_CACHE_REFERENCED;
	}
	return true;
}

bool SIRCacheAllocator::unpin( SIRCacheHandle handle )
{
	SIRCacheDesc *pDesc = validate( handle );
	if ( pDesc == nullptr || pDesc->nPinCount == 0 ) {
		return false;
	}
	if ( --pDesc->nPinCount == 0 ) {
		swapActive( m_pActiveSlots[handle.nIndex], m_nEvictableCount++ );
	}
	return true;
}

bool SIRCacheAllocator::release( SIRCacheHandle handle )
{
	return validate( handle ) != nullptr && evictIndex( handle.nIndex, false );
}

uint64_t SIRCacheAllocator::evictUntilFree( uint64_t nBytes )
{
	uint64_t nFreed = 0;
	while ( nFreed < nBytes ) {
		const uint64_t nOldAllocated = m_Buddy.getAllocatedBytes();
		if ( !evictOne() ) {
			break;
		}
		nFreed += nOldAllocated - m_Buddy.getAllocatedBytes();
	}
	return nFreed;
}

SIRCachePressureResult SIRCacheAllocator::reclaimCold( uint64_t nTargetCommittedBytes, uint32_t nMaximumVictims )
{
	SIRCachePressureResult result{};

	if ( m_pEntries == nullptr || nTargetCommittedBytes == 0 || nMaximumVictims == 0 ) {
		return result;
	}
	const uint64_t nInitialCommitted = m_pSegment->getCommittedBytes();
	uint64_t nNextTrimAt = nTargetCommittedBytes;
	for ( uint32_t i = 0; i < nMaximumVictims; ++i ) {
		const uint64_t nOldAllocated = m_Buddy.getAllocatedBytes();
		if ( !evictOne() ) {
			break;
		}
		++result.nEvicted;
		result.nFreedBlockBytes += nOldAllocated - m_Buddy.getAllocatedBytes();
		if ( result.nFreedBlockBytes >= nNextTrimAt ) {
			if ( !m_Buddy.trimUnusedPages() ) {
				break;
			}
			result.nReclaimedPagesBytes = nInitialCommitted - m_pSegment->getCommittedBytes();
			if ( result.nReclaimedPagesBytes >= nTargetCommittedBytes ) {
				return result;
			}
			const uint64_t nMissing = nTargetCommittedBytes - result.nReclaimedPagesBytes;
			nNextTrimAt = result.nFreedBlockBytes + nMissing;
		}
	}
	m_Buddy.trimUnusedPages();
	result.nReclaimedPagesBytes = nInitialCommitted - m_pSegment->getCommittedBytes();
	return result;
}

bool SIRCacheAllocator::trimUnusedPages( void )
{
	return m_pEntries != nullptr && m_Buddy.trimUnusedPages();
}

bool SIRCacheAllocator::shutdown( void )
{
	if ( m_pEntries == nullptr || m_nLiveCount != 0 || !m_Buddy.shutdown() ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nFreshIndex; ++i ) {
		const uint32_t nGeneration = m_pEntries[i].nGeneration;
		if ( nGeneration == 0 ) {
			m_nGenerationSeed = 0;
			break;
		}
		if ( nGeneration > m_nGenerationSeed ) {
			m_nGenerationSeed = nGeneration;
		}
	}
	const uint64_t nBytes = uint64_t( m_nEntryCount ) * ( sizeof( SIRCacheDesc ) + 2 * sizeof( uint32_t ) );
	const bool bReleased = m_pSegment->getManager()->releaseRecyclableMetadata( m_pEntries, nBytes, m_pSegment->getDomain() );
	m_pSegment = nullptr;
	m_pEntries = nullptr;
	m_pActiveIndices = nullptr;
	m_pActiveSlots = nullptr;
	m_pBase = nullptr;
	m_nEntryCount = 0;
	m_nPageSize = 0;
	m_nFreshIndex = 0;
	m_nFreeHead = SIR_CACHE_NONE;
	m_nClockHand = 0;
	m_nLiveCount = 0;
	m_nEvictableCount = 0;
	m_nEvicted = 0;
	return bReleased;
}

uint32_t SIRCacheAllocator::getLiveCount( void ) const
{
	return m_nLiveCount;
}

uint64_t SIRCacheAllocator::getEvictedCount( void ) const
{
	return m_nEvicted;
}
