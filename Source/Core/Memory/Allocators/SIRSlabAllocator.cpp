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

#include <Core/Memory/Allocators/SIRSlabAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>

#include <cstring>
#include <limits>

SIRSlabAllocator::SIRSlabAllocator( void )
	: m_pSegment( nullptr ),
	  m_pDescs( nullptr ),
	  m_pBase( nullptr ),
	  m_nSlabBytes( 0 ),
	  m_nStride( 0 ),
	  m_nSlabShift( 0 ),
	  m_nStrideShift( 0 ),
	  m_nSlabCount( 0 ),
	  m_nSlotsPerSlab( 0 ),
	  m_nNextDormant( 0 ),
	  m_nActiveSlab( SIR_SLAB_NONE ),
	  m_nCommittedSlabs( 0 ),
	  m_nColdActivations( 0 ),
	  m_nLiveSlots( 0 ),
	  m_nEmptyHead( SIR_SLAB_NONE ),
	  m_nPartialHead( SIR_SLAB_NONE ),
	  m_nDormantHead( SIR_SLAB_NONE ),
	  m_pLiveBits( nullptr )
{
}

uint64_t SIRSlabAllocator::getRequiredMetadataBytes( uint64_t nSegmentBytes, uint64_t nSlabBytes, uint32_t nObjectBytes, uint32_t nAlignment )
{
	if ( nSlabBytes == 0 || nObjectBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > nSlabBytes || nSegmentBytes / nSlabBytes > UINT32_MAX ) {
		return 0;
	}
	uint64_t nStride = 0;
	const uint64_t nMinimum = nObjectBytes < 4 ? 4 : nObjectBytes;
	if ( !SIRArithmeticOps::alignAddress( nMinimum, nAlignment, &nStride ) ) {
		return 0;
	}
	if ( nStride > nSlabBytes ) {
		return 0;
	}
	const uint64_t nSlabs = nSegmentBytes / nSlabBytes;
	const uint64_t nSlots = nSlabs * ( nSlabBytes / nStride );
	if ( nSlabs == 0 || nSlots > UINT32_MAX ) {
		return 0;
	}
	uint64_t nBytes = nSlabs * sizeof( SIRSlabDesc );
	nBytes += ( SIR_ROUND_UP_MULTIPLE( nSlots, 64ull ) / 64 ) * sizeof( uint64_t ) + 8;
	return SIR_ALIGN_UP( nBytes, SIRVirtualMemory::getPageSize() );
}

bool SIRSlabAllocator::init( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment, uint64_t nSlabBytes )
{
	return initInternal( pSegment, nObjectBytes, nAlignment, nSlabBytes, true );
}

bool SIRSlabAllocator::initInternal( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment, uint64_t nSlabBytes, bool bTrackLive )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || nObjectBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > pSegment->getPageSize() ||
		 nSlabBytes < pSegment->getPageSize() || nSlabBytes % pSegment->getPageSize() != 0 || nSlabBytes > UINT32_MAX ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}
	uint64_t nStride = 0;
	const uint64_t nMinimum = nObjectBytes < 4 ? 4 : nObjectBytes;
	if ( !SIRArithmeticOps::alignAddress( nMinimum, nAlignment, &nStride ) ) {
		return false;
	}
	if ( nStride > nSlabBytes || nStride > UINT32_MAX ) {
		return false;
	}
	const uint64_t nSlabs = pSegment->getReservedBytes() / nSlabBytes;
	const uint64_t nSlotsPerSlab = nSlabBytes / nStride;
	if ( nSlabs == 0 || nSlabs > UINT32_MAX || nSlabs * nSlotsPerSlab > UINT32_MAX || nSlotsPerSlab == 0 ) {
		return false;
	}
	const uint64_t nDescBytes = SIR_ALIGN_UP( nSlabs * sizeof( SIRSlabDesc ), alignof( uint64_t ) );
	const uint64_t nBitBytes = bTrackLive ? ( SIR_ROUND_UP_MULTIPLE( nSlabs * nSlotsPerSlab, 64ull ) / 64 ) * sizeof( uint64_t ) : 0;
	SIRSlabDesc *pDescs = static_cast<SIRSlabDesc *>( pSegment->getManager()->allocateRecyclableMetadata( nDescBytes + nBitBytes, pSegment->getDomain() ) );
	if ( pDescs == nullptr ) {
		return false;
	}
	for ( uint32_t i = 0; i < nSlabs; ++i ) {
		pDescs[i].nNext = SIR_SLAB_NONE;
		pDescs[i].nPrev = SIR_SLAB_NONE;
		pDescs[i].nFreeHead = SIR_SLAB_NONE;
		pDescs[i].nMagazineCount = 0;
		pDescs[i].nState = static_cast<uint32_t>( SIRSlabState::SlabDormant );
	}
	uint64_t *pLiveBits = bTrackLive ? reinterpret_cast<uint64_t *>( reinterpret_cast<uint8_t *>( pDescs ) + nDescBytes ) : nullptr;
	m_pLiveBits = pLiveBits;
	m_pSegment = pSegment;
	m_pDescs = pDescs;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_nSlabBytes = nSlabBytes;
	m_nStride = static_cast<uint32_t>( nStride );
	m_nSlabShift = SIR_IS_POWER_OF_TWO( nSlabBytes ) ? SIRBitOps::firstBit( nSlabBytes ) : 0;
	m_nStrideShift = SIR_IS_POWER_OF_TWO( nStride ) ? SIRBitOps::firstBit( nStride ) : 0;
	m_nSlabCount = static_cast<uint32_t>( nSlabs );
	m_nSlotsPerSlab = static_cast<uint32_t>( nSlotsPerSlab );
	claim.retain();
	return true;
}

void SIRSlabAllocator::unlink( uint32_t nIndex )
{
	SIRSlabDesc& desc = m_pDescs[nIndex];
	if ( desc.nState == static_cast<uint32_t>( SIRSlabState::SlabEmpty ) ) {
		--m_nEmptyCount;
	}
	uint32_t *pHead = desc.nState == static_cast<uint32_t>( SIRSlabState::SlabPartial ) ? &m_nPartialHead
					  : desc.nState == static_cast<uint32_t>( SIRSlabState::SlabEmpty ) ? &m_nEmptyHead
																						: &m_nDormantHead;
	if ( desc.nPrev == SIR_SLAB_NONE ) {
		*pHead = desc.nNext;
	} else {
		m_pDescs[desc.nPrev].nNext = desc.nNext;
	}
	if ( desc.nNext != SIR_SLAB_NONE ) {
		m_pDescs[desc.nNext].nPrev = desc.nPrev;
	}
	desc.nNext = SIR_SLAB_NONE;
	desc.nPrev = SIR_SLAB_NONE;
}

void SIRSlabAllocator::link( uint32_t nIndex, uint32_t nState )
{
	SIRSlabDesc& desc = m_pDescs[nIndex];
	if ( nState == static_cast<uint32_t>( SIRSlabState::SlabEmpty ) ) {
		++m_nEmptyCount;
	}
	uint32_t *pHead = nState == static_cast<uint32_t>( SIRSlabState::SlabPartial ) ? &m_nPartialHead
					  : nState == static_cast<uint32_t>( SIRSlabState::SlabEmpty ) ? &m_nEmptyHead
																				   : &m_nDormantHead;
	desc.nState = nState;
	desc.nPrev = SIR_SLAB_NONE;
	desc.nNext = *pHead;
	if ( *pHead != SIR_SLAB_NONE ) {
		m_pDescs[*pHead].nPrev = nIndex;
	}
	*pHead = nIndex;
}

bool SIRSlabAllocator::activateSlab( uint32_t nIndex )
{
	SIRSlabDesc& desc = m_pDescs[nIndex];
	if ( desc.nState != static_cast<uint32_t>( SIRSlabState::SlabDormant ) && desc.nState != static_cast<uint32_t>( SIRSlabState::SlabDecommitted ) ) {
		return false;
	}
	if ( !m_pSegment->commit( static_cast<uint64_t>( nIndex ) * m_nSlabBytes, m_nSlabBytes ) ) {
		return false;
	}
	if ( desc.nState == static_cast<uint32_t>( SIRSlabState::SlabDecommitted ) ) {
		unlink( nIndex );
	}
	desc.nFresh = 0;
	desc.nLive = 0;
	desc.nFreeHead = SIR_SLAB_NONE;
	desc.nMagazineCount = 0;
	link( nIndex, static_cast<uint32_t>( SIRSlabState::SlabEmpty ) );
	++m_nCommittedSlabs;
	++m_nColdActivations;
	return true;
}

uint32_t SIRSlabAllocator::selectActiveSlab( void )
{
	uint32_t nSlab = SIR_SLAB_NONE;
	nSlab = m_nPartialHead != SIR_SLAB_NONE ? m_nPartialHead : m_nEmptyHead;
	if ( nSlab == SIR_SLAB_NONE ) {
		nSlab = m_nDormantHead != SIR_SLAB_NONE ? m_nDormantHead : m_nNextDormant;
		if ( nSlab >= m_nSlabCount || !activateSlab( nSlab ) ) {
			return SIR_SLAB_NONE;
		}
		if ( nSlab == m_nNextDormant ) {
			++m_nNextDormant;
		}
	}
	// Keep a single warm slab out of partial/empty lists. Switching from
	// empty to partial on every alloc/free pair would otherwise relink it.
	unlink( nSlab );
	m_pDescs[nSlab].nState = static_cast<uint32_t>( SIRSlabState::SlabActive );
	m_nActiveSlab = nSlab;
	return nSlab;
}

bool SIRSlabAllocator::free( void *pMemory )
{
	if ( m_pSegment == nullptr || pMemory == nullptr || m_nLiveSlots == 0 ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	const uintptr_t nPtr = reinterpret_cast<uintptr_t>( pMemory );
	if ( nPtr < nBase || ( static_cast<uint64_t>( nPtr - nBase ) ) >= static_cast<uint64_t>( m_nSlabCount ) * m_nSlabBytes ) {
		return false;
	}
	const uint64_t nOffset = nPtr - nBase;
	const uint32_t nSlab = m_nSlabShift != 0 ? ( static_cast<uint32_t>( nOffset >> m_nSlabShift ) ) : ( static_cast<uint32_t>( nOffset / m_nSlabBytes ) );
	const uint64_t nInside = m_nSlabShift != 0 ? nOffset & ( m_nSlabBytes - 1 ) : nOffset % m_nSlabBytes;
	uint32_t nSlot = 0;
	if ( m_nStrideShift != 0 ) {
		if ( ( nInside & ( m_nStride - 1 ) ) != 0 ) {
			return false;
		}
		nSlot = static_cast<uint32_t>( nInside >> m_nStrideShift );
	} else {
		if ( nInside % m_nStride != 0 ) {
			return false;
		}
		nSlot = static_cast<uint32_t>( nInside / m_nStride );
	}
	return freeDecoded( pMemory, nSlab, nSlot );
}

template <bool bTrackLive>
bool SIRSlabAllocator::freeSlot( void *pMemory, uint32_t nSlab, uint32_t nSlot )
{
	if ( nSlot >= m_pDescs[nSlab].nFresh ) {
		return false;
	}
	SIRSlabDesc& desc = m_pDescs[nSlab];
	if ( desc.nState != static_cast<uint32_t>( SIRSlabState::SlabPartial ) && desc.nState != static_cast<uint32_t>( SIRSlabState::SlabFull ) &&
		 desc.nState != static_cast<uint32_t>( SIRSlabState::SlabActive ) ) {
		return false;
	}
	if constexpr ( bTrackLive ) {
		// Validate liveness before modifying the intrusive free list in every build.
		const uint32_t nFlat = nSlab * m_nSlotsPerSlab + nSlot;
		if ( !SIRFixedSlotStorage::clearLive( m_pLiveBits, nFlat ) ) {
			return false;
		}
	}
	releaseValidated( pMemory, nSlab, nSlot );
	return true;
}

void SIRSlabAllocator::releaseValidated( void *pMemory, uint32_t nSlab, uint32_t nSlot )
{
	SIRSlabDesc& desc = m_pDescs[nSlab];
	const uint32_t nOldState = desc.nState;
	if ( desc.nMagazineCount < 8 && nSlot <= UINT16_MAX ) {
		desc.nMagazine[desc.nMagazineCount++] = static_cast<uint16_t>( nSlot );
	} else {
		SIRFixedSlotStorage::push( desc.nFreeHead, pMemory, nSlot );
	}
	--desc.nLive;
	--m_nLiveSlots;
	if ( nOldState == static_cast<uint32_t>( SIRSlabState::SlabActive ) ) {
		// Retain an empty active slab so immediate reuse is just a free-list pop.
		return;
	}
	if ( nOldState == static_cast<uint32_t>( SIRSlabState::SlabFull ) ) {
		link( nSlab, desc.nLive == 0 ? static_cast<uint32_t>( SIRSlabState::SlabEmpty ) : static_cast<uint32_t>( SIRSlabState::SlabPartial ) );
	} else if ( desc.nLive == 0 ) {
		unlink( nSlab );
		link( nSlab, static_cast<uint32_t>( SIRSlabState::SlabEmpty ) );
	}
	return;
}

bool SIRSlabAllocator::freeDecoded( void *pMemory, uint32_t nSlab, uint32_t nSlot )
{
	return freeSlot<true>( pMemory, nSlab, nSlot );
}

bool SIRSlabAllocator::freeClaimed( void *pMemory, uint32_t nSlab, uint32_t nSlot )
{
	return freeSlot<false>( pMemory, nSlab, nSlot );
}

bool SIRSlabAllocator::precommitSlabs( uint32_t nSlabCount )
{
	if ( m_pSegment == nullptr || nSlabCount > m_nSlabCount ) {
		return false;
	}
	while ( m_nCommittedSlabs < nSlabCount ) {
		const uint32_t nIndex = m_nDormantHead != SIR_SLAB_NONE ? m_nDormantHead : m_nNextDormant;
		if ( nIndex == m_nSlabCount || !activateSlab( nIndex ) ) {
			return false;
		}
		if ( nIndex == m_nNextDormant ) {
			++m_nNextDormant;
		}
	}
	return true;
}

bool SIRSlabAllocator::trimEmptySlabs( void )
{
	return trimEmptySlabsTo( 0 );
}

bool SIRSlabAllocator::trimEmptySlabsTo( uint32_t nKeepWarm )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}
	if ( m_nActiveSlab != SIR_SLAB_NONE && m_pDescs[m_nActiveSlab].nLive == 0 ) {
		const uint32_t nEmpty = m_nActiveSlab;
		m_nActiveSlab = SIR_SLAB_NONE;
		link( nEmpty, static_cast<uint32_t>( SIRSlabState::SlabEmpty ) );
	}
	while ( m_nEmptyCount > nKeepWarm && m_nEmptyHead != SIR_SLAB_NONE ) {
		constexpr uint32_t BATCH = 32;
		SIRPageRange szRanges[BATCH];
		uint32_t szIndices[BATCH];
		uint32_t nCount = 0;
		uint32_t nIndex = m_nEmptyHead;
		const uint32_t nLimit = m_nEmptyCount - nKeepWarm;
		while ( nIndex != SIR_SLAB_NONE && nCount < BATCH && nCount < nLimit ) {
			szIndices[nCount] = nIndex;
			szRanges[nCount++] = { uint64_t( nIndex ) * m_nSlabBytes, m_nSlabBytes };
			nIndex = m_pDescs[nIndex].nNext;
		}
		const uint32_t nDone = m_pSegment->decommitBatch( szRanges, nCount );
		for ( uint32_t i = 0; i < nDone; ++i ) {
			nIndex = szIndices[i];
			unlink( nIndex );
			m_pDescs[nIndex].nFresh = 0;
			m_pDescs[nIndex].nFreeHead = SIR_SLAB_NONE;
			m_pDescs[nIndex].nMagazineCount = 0;
			link( nIndex, static_cast<uint32_t>( SIRSlabState::SlabDecommitted ) );
			--m_nCommittedSlabs;
		}
		if ( nDone != nCount ) {
			return false;
		}
	}
	return true;
}

bool SIRSlabAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nLiveSlots != 0 ) {
		return false;
	}
	if ( !trimEmptySlabs() ) {
		return false;
	}
	const uint64_t nDescBytes = SIR_ALIGN_UP( uint64_t( m_nSlabCount ) * sizeof( SIRSlabDesc ), alignof( uint64_t ) );
	const uint64_t nBitBytes =
		m_pLiveBits != nullptr ? ( SIR_ROUND_UP_MULTIPLE( uint64_t( m_nSlabCount ) * m_nSlotsPerSlab, 64ull ) / 64 ) * sizeof( uint64_t ) : 0;
	if ( !m_pSegment->getManager()->releaseRecyclableMetadata( m_pDescs, nDescBytes + nBitBytes, m_pSegment->getDomain() ) ) {
		return false;
	}
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_pDescs = nullptr;
	m_pBase = nullptr;
	m_nSlabCount = 0;
	m_nActiveSlab = SIR_SLAB_NONE;
	m_nCommittedSlabs = 0;
	m_nEmptyCount = 0;
	m_nEmptyHead = SIR_SLAB_NONE;
	m_nPartialHead = SIR_SLAB_NONE;
	m_nDormantHead = SIR_SLAB_NONE;
	m_nNextDormant = 0;
	m_pLiveBits = nullptr;
	return true;
}

uint32_t SIRSlabAllocator::getLiveSlots( void ) const
{
	return m_nLiveSlots;
}

uint32_t SIRSlabAllocator::getSlotsPerSlab( void ) const
{
	return m_nSlotsPerSlab;
}

uint32_t SIRSlabAllocator::getSlabCount( void ) const
{
	return m_nSlabCount;
}

uint32_t SIRSlabAllocator::getCommittedSlabs( void ) const
{
	return m_nCommittedSlabs;
}

bool SIRSlabAllocator::containsSlotAddress( const void *pMemory ) const
{
	if ( m_pBase == nullptr || pMemory == nullptr ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	const uintptr_t nPointer = reinterpret_cast<uintptr_t>( pMemory );
	if ( nPointer < nBase ) {
		return false;
	}
	const uint64_t nOffset = nPointer - nBase;
	if ( nOffset >= static_cast<uint64_t>( m_nSlabCount ) * m_nSlabBytes ) {
		return false;
	}
	const uint64_t nInside = m_nSlabShift != 0 ? nOffset & ( m_nSlabBytes - 1 ) : nOffset % m_nSlabBytes;
	const uint64_t nSlot = SIRFixedSlotStorage::index( nInside, m_nStride, m_nStrideShift );
	return nSlot < m_nSlotsPerSlab && nSlot * m_nStride == nInside;
}

bool SIRSlabAllocator::getSlotIndex( const void *pMemory, uint64_t *pIndex ) const
{
	if ( pIndex == nullptr || m_pBase == nullptr || pMemory == nullptr ) {
		return false;
	}
	const uint64_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase );
	if ( nOffset >= static_cast<uint64_t>( m_nSlabCount ) * m_nSlabBytes ) {
		return false;
	}
	const uint32_t nSlab = static_cast<uint32_t>( m_nSlabShift != 0 ? nOffset >> m_nSlabShift : nOffset / m_nSlabBytes );
	const uint64_t nInside = nOffset - static_cast<uint64_t>( nSlab ) * m_nSlabBytes;
	const uint64_t nSlot = SIRFixedSlotStorage::index( nInside, m_nStride, m_nStrideShift );
	if ( nSlot >= m_pDescs[nSlab].nFresh || nSlot * m_nStride != nInside ) {
		return false;
	}
	*pIndex = static_cast<uint64_t>( nSlab ) * m_nSlotsPerSlab + nSlot;
	return true;
}

bool SIRSlabAllocator::getGeometryIndex( const void *pMemory, uint64_t *pIndex ) const
{
	if ( pIndex == nullptr || m_pBase == nullptr || pMemory == nullptr ) {
		return false;
	}
	const uint64_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase );
	if ( nOffset >= static_cast<uint64_t>( m_nSlabCount ) * m_nSlabBytes ) {
		return false;
	}
	const uint32_t nSlab = static_cast<uint32_t>( m_nSlabShift != 0 ? nOffset >> m_nSlabShift : nOffset / m_nSlabBytes );
	const uint64_t nInside = nOffset - static_cast<uint64_t>( nSlab ) * m_nSlabBytes;
	const uint64_t nSlot = SIRFixedSlotStorage::index( nInside, m_nStride, m_nStrideShift );
	if ( nSlot >= m_nSlotsPerSlab || nSlot * m_nStride != nInside ) {
		return false;
	}
	*pIndex = static_cast<uint64_t>( nSlab ) * m_nSlotsPerSlab + nSlot;
	return true;
}

uint64_t SIRSlabAllocator::getSlotIndexCapacity( void ) const
{
	return static_cast<uint64_t>( m_nSlabCount ) * m_nSlotsPerSlab;
}

bool SIRSlabAllocator::owns( const void *pMemory ) const
{
	if ( !containsSlotAddress( pMemory ) ) {
		return false;
	}
	const uint64_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase );
	const uint32_t nSlab = static_cast<uint32_t>( m_nSlabShift != 0 ? nOffset >> m_nSlabShift : nOffset / m_nSlabBytes );
	return nOffset % m_nSlabBytes / m_nStride < m_pDescs[nSlab].nFresh && m_pDescs[nSlab].nLive != 0;
}

uint64_t SIRSlabAllocator::getColdActivations( void ) const
{
	return m_nColdActivations;
}
