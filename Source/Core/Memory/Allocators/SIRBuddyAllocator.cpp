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

#include <Core/Memory/Allocators/SIRBuddyAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <Core/Base/SIRArithmeticOps.h>

#include <cstring>
#include <limits>

SIRBuddyAllocator::SIRBuddyAllocator( void )
	: m_pSegment( nullptr ),
	  m_pFreeOrders( nullptr ),
	  m_pAllocatedOrders( nullptr ),
	  m_pCommitTree( nullptr ),
	  m_pCommittedLeafBits( nullptr ),
	  m_nMinBlockBytes( 0 ),
	  m_nAllocatedBytes( 0 ),
	  m_nLeafCount( 0 ),
	  m_nAllocationCount( 0 ),
	  m_nRootOrder( 0 )
{
}

uint64_t SIRBuddyAllocator::getRequiredMetadataBytes( uint64_t nCapacityBytes, uint64_t nMinimumBlockBytes )
{
	if ( !SIR_IS_POWER_OF_TWO( nCapacityBytes ) || !SIR_IS_POWER_OF_TWO( nMinimumBlockBytes ) || nCapacityBytes < nMinimumBlockBytes ) {
		return 0;
	}

	const uint64_t nLeaves = nCapacityBytes / nMinimumBlockBytes;
	if ( nLeaves > ( std::numeric_limits<uint32_t>::max )() / 2 ) {
		return 0;
	}

	// Two 32-bit links and two order bytes per leaf, plus commitment tracking.
	return SIR_ALIGN_UP( 10 * nLeaves + ( nLeaves + 1 ) / 2 + ( ( nLeaves + 63 ) / 64 ) * sizeof( uint64_t ) + 7, SIRVirtualMemory::getPageSize() );
}

bool SIRBuddyAllocator::init( SIRMemorySegment *pSegment, uint64_t nMinimumBlockBytes )
{
	if ( pSegment == nullptr || m_pSegment != nullptr ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}

	const uint64_t nPageSize = pSegment->getPageSize();
	const uint64_t nMinimum = nMinimumBlockBytes != 0 ? nMinimumBlockBytes : nPageSize;
	const uint64_t nCapacity = pSegment->getReservedBytes();
	if ( nMinimum < nPageSize || nMinimum % nPageSize != 0 ) {
		return false;
	}

	const uint64_t nMetadataBytes = getRequiredMetadataBytes( nCapacity, nMinimum );
	if ( nMetadataBytes == 0 ) {
		return false;
	}

	uint8_t *pMetadata = ( static_cast<uint8_t *>( pSegment->getManager()->allocateRecyclableMetadata( nMetadataBytes, pSegment->getDomain() ) ) );
	if ( pMetadata == nullptr ) {
		return false;
	}

	const uint32_t nLeaves = static_cast<uint32_t>( nCapacity / nMinimum );
	uint8_t nRootOrder = 0;
	for ( uint32_t nRemaining = nLeaves; nRemaining > 1; nRemaining >>= 1 ) {
		++nRootOrder;
	}

	m_pSegment = pSegment;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_nCapacity = nCapacity;
	m_nPreferredPageBytes = pSegment->getPreferredPageBytes();
	m_pFreeNext = reinterpret_cast<uint32_t *>( pMetadata );
	m_pFreePrevious = m_pFreeNext + nLeaves;
	m_pFreeOrders = reinterpret_cast<uint8_t *>( m_pFreePrevious + nLeaves );
	m_pAllocatedOrders = m_pFreeOrders + nLeaves;
	m_pCommitTree = m_pAllocatedOrders + nLeaves;

	const uint64_t nTreeBytes = ( static_cast<uint64_t>( nLeaves ) + 1 ) / 2;
	const uintptr_t nBitsetStart = reinterpret_cast<uintptr_t>( m_pCommitTree ) + nTreeBytes;
	const uintptr_t nAlignedBitset = SIR_ALIGN_UP( nBitsetStart, 8ull );
	m_pCommittedLeafBits = reinterpret_cast<uint64_t *>( nAlignedBitset );
	m_nMinBlockBytes = nMinimum;
	m_nPageBytes = nPageSize;
	for ( uint64_t n = nMinimum; n > 1; n >>= 1 ) {
		++m_nMinShift;
	}
	m_nLeafCount = nLeaves;
	m_nRootOrder = nRootOrder;

	std::memset( m_pFreeOrders, SIR_BUDDY_FULL, nLeaves );
	std::memset( m_pAllocatedOrders, SIR_BUDDY_FULL, nLeaves );
	std::memset( m_nFreeHeads, 0xff, sizeof( m_nFreeHeads ) );
	linkFree( 0, nRootOrder );
	claim.retain();
	return true;
}

void *SIRBuddyAllocator::alloc( uint64_t nBytes, uint64_t nAlignment )
{
	if ( m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > m_nPageBytes ) {
		return nullptr;
	}
	const uint64_t nCapacity = m_nCapacity;
	if ( nBytes > nCapacity ) {
		return nullptr;
	}
	uint8_t nOrder = 0;
	uint32_t nRequested = static_cast<uint32_t>( ( nBytes - 1 ) >> m_nMinShift );
	if ( nRequested != 0 ) {
#if defined( __GNUC__ ) || defined( __clang__ )
		nOrder = static_cast<uint8_t>( 32u - __builtin_clz( nRequested ) );
#else
		while ( nRequested != 0 ) {
			++nOrder;
			nRequested >>= 1;
		}
#endif
	}
	uint32_t nAvailable = m_nFreeMask & ( std::numeric_limits<uint32_t>::max() << nOrder );
	if ( nAvailable == 0 && m_nDeferredLeaf != UINT32_MAX ) {
		coalesceEmpty();
		nAvailable = m_nFreeMask & ( std::numeric_limits<uint32_t>::max() << nOrder );
	}
	if ( nAvailable == 0 ) {
		return nullptr;
	}
	uint8_t nSourceOrder = nOrder;
#if defined( __GNUC__ ) || defined( __clang__ )
	nSourceOrder = static_cast<uint8_t>( __builtin_ctz( nAvailable ) );
#else
	while ( ( nAvailable & ( 1u << nSourceOrder ) ) == 0 ) {
		++nSourceOrder;
	}
#endif
	uint32_t nFirstLeaf = m_nFreeHeads[nSourceOrder];
	const uint64_t nRequestedBlock = m_nMinBlockBytes << nOrder;
	if ( m_nPreferredPageBytes > nRequestedBlock && m_nPreferredPageBytes > m_nPageBytes ) {
		uint64_t nScore = m_pSegment->preferredPlacementScore( uint64_t( nFirstLeaf ) << m_nMinShift, nRequestedBlock );
		uint32_t nCandidate = m_pFreeNext[nFirstLeaf];
		for ( uint32_t i = 0; i < 8 && nCandidate != std::numeric_limits<uint32_t>::max(); ++i ) {
			const uint64_t nCandidateScore = m_pSegment->preferredPlacementScore( uint64_t( nCandidate ) << m_nMinShift, nRequestedBlock );
			if ( nCandidateScore > nScore ) {
				nScore = nCandidateScore;
				nFirstLeaf = nCandidate;
			}
			nCandidate = m_pFreeNext[nCandidate];
		}
	}
	if ( m_nDeferredLeaf != UINT32_MAX ) {
		if ( nFirstLeaf != m_nDeferredLeaf || nSourceOrder != nOrder ) {
			coalesceEmpty();
			return alloc( nBytes, nAlignment );
		}
	}
	const uint32_t nLeafCount = 1u << nOrder;
	const uint64_t nOffset = static_cast<uint64_t>( nFirstLeaf ) << m_nMinShift;
	const uint64_t nBlockBytes = m_nMinBlockBytes << nOrder;
	const uint32_t nNode = ( 1u << ( m_nRootOrder - nOrder ) ) + ( nFirstLeaf >> nOrder );
	bool bWarm = false;
	if ( nOrder <= 6 ) {
		const uint64_t nMask = ( nLeafCount == 64 ? UINT64_MAX : ( ( 1ull << nLeafCount ) - 1 ) ) << ( nFirstLeaf & 63 );
		bWarm = ( m_pCommittedLeafBits[nFirstLeaf >> 6] & nMask ) == nMask;
	} else {
		bWarm = effectiveCommitState( nNode ) == SIR_COMMIT_FULL;
	}
	if ( !bWarm ) {
		if ( !m_pSegment->commit( nOffset, nBlockBytes ) ) {
			return nullptr;
		}
		setCommitState( nNode, SIR_COMMIT_FULL );
		setLeafCommitRange( nFirstLeaf, nLeafCount, true );
	}
	unlinkFree( nFirstLeaf, nSourceOrder );
	m_nDeferredLeaf = UINT32_MAX;
	while ( nSourceOrder > nOrder ) {
		--nSourceOrder;
		linkFree( nFirstLeaf + ( 1u << nSourceOrder ), nSourceOrder );
	}
	m_pAllocatedOrders[nFirstLeaf] = nOrder;
	m_nAllocatedBytes += nBlockBytes;
	++m_nAllocationCount;
	return m_pBase + nOffset;
}

uint64_t SIRBuddyAllocator::getUsableSize( const void *pMemory ) const
{
	if ( m_pSegment == nullptr || pMemory == nullptr ) {
		return 0;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	const uintptr_t nUser = reinterpret_cast<uintptr_t>( pMemory );
	if ( nUser < nBase || nUser - nBase >= m_nCapacity ) {
		return 0;
	}
	const uint64_t nOffset = nUser - nBase;
	if ( ( ( nOffset & ( m_nMinBlockBytes - 1 ) ) ) != 0 ) {
		return 0;
	}
	const uint32_t nIndex = static_cast<uint32_t>( ( nOffset >> m_nMinShift ) );
	const uint8_t nOrder = m_pAllocatedOrders[nIndex];
	if ( nOrder > m_nRootOrder ) {
		return 0;
	}
	const uint64_t nSize = m_nMinBlockBytes << nOrder;
	return ( ( nOffset & ( nSize - 1 ) ) ) == 0 ? nSize : 0;
}

bool SIRBuddyAllocator::free( void *pMemory )
{
	if ( m_pSegment == nullptr || pMemory == nullptr ) {
		return false;
	}

	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	const uintptr_t nAddress = reinterpret_cast<uintptr_t>( pMemory );
	if ( nAddress < nBase || nAddress - nBase >= m_nCapacity ) {
		return false;
	}

	const uint64_t nOffset = nAddress - nBase;
	if ( ( nOffset & ( m_nMinBlockBytes - 1 ) ) != 0 ) {
		return false;
	}

	const uint32_t nLeafIndex = static_cast<uint32_t>( ( nOffset >> m_nMinShift ) );
	const uint8_t nOrder = m_pAllocatedOrders[nLeafIndex];
	if ( nOrder == SIR_BUDDY_FULL || nOrder > m_nRootOrder ) {
		return false;
	}

	const uint64_t nBlockBytes = m_nMinBlockBytes << nOrder;
	if ( ( nOffset & ( nBlockBytes - 1 ) ) != 0 ) {
		return false;
	}

	freeOwnedLeaf( nLeafIndex, nOrder );
	return true;
}

void SIRBuddyAllocator::freeOwnedLeaf( uint32_t nLeafIndex, uint8_t nOrder )
{
	const uint64_t nBlockBytes = m_nMinBlockBytes << nOrder;
	m_pAllocatedOrders[nLeafIndex] = SIR_BUDDY_FULL;
	if ( m_nAllocationCount == 1 ) {
		linkFree( nLeafIndex, nOrder );
		m_nDeferredLeaf = nLeafIndex;
		m_nDeferredOrder = nOrder;
		m_nAllocatedBytes = 0;
		m_nAllocationCount = 0;
		return;
	}
	uint32_t nFirst = nLeafIndex;
	uint8_t nMergedOrder = nOrder;
	while ( nMergedOrder < m_nRootOrder ) {
		const uint32_t nBuddy = nFirst ^ ( 1u << nMergedOrder );
		if ( m_pFreeOrders[nBuddy] != nMergedOrder ) {
			break;
		}
		unlinkFree( nBuddy, nMergedOrder );
		nFirst = nFirst < nBuddy ? nFirst : nBuddy;
		++nMergedOrder;
	}
	linkFree( nFirst, nMergedOrder );
	m_nAllocatedBytes -= nBlockBytes;
	--m_nAllocationCount;
}

void *SIRBuddyAllocator::allocPreparedCacheBlock( uint64_t nOffset, uint64_t nBlockBytes )
{
	coalesceEmpty();
	const uint32_t nLeaf = static_cast<uint32_t>( nOffset >> m_nMinShift );
	uint8_t nOrder = 0;
	for ( uint64_t n = nBlockBytes / m_nMinBlockBytes; n > 1; n >>= 1 ) {
		++nOrder;
	}
	for ( uint8_t nSource = nOrder; nSource <= m_nRootOrder; ++nSource ) {
		uint32_t nFirst = nLeaf & ~( ( 1u << nSource ) - 1 );
		if ( m_pFreeOrders[nFirst] != nSource ) {
			continue;
		}
		unlinkFree( nFirst, nSource );
		while ( nSource > nOrder ) {
			--nSource;
			const uint32_t nRight = nFirst + ( 1u << nSource );
			if ( nLeaf < nRight ) {
				linkFree( nRight, nSource );
			} else {
				linkFree( nFirst, nSource );
				nFirst = nRight;
			}
		}
		m_pAllocatedOrders[nLeaf] = nOrder;
		m_nAllocatedBytes += nBlockBytes;
		++m_nAllocationCount;
		return m_pBase + nOffset;
	}
	return nullptr;
}

void SIRBuddyAllocator::coalesceEmpty( void )
{
	if ( m_nDeferredLeaf == UINT32_MAX ) {
		return;
	}
	uint32_t nFirst = m_nDeferredLeaf;
	uint8_t nOrder = m_nDeferredOrder;
	m_nDeferredLeaf = UINT32_MAX;
	unlinkFree( nFirst, nOrder );
	while ( nOrder < m_nRootOrder ) {
		const uint32_t nBuddy = nFirst ^ ( 1u << nOrder );
		if ( m_pFreeOrders[nBuddy] != nOrder ) {
			break;
		}
		unlinkFree( nBuddy, nOrder );
		nFirst = nFirst < nBuddy ? nFirst : nBuddy;
		++nOrder;
	}
	linkFree( nFirst, nOrder );
}

void SIRBuddyAllocator::linkFree( uint32_t nLeaf, uint8_t nOrder )
{
	const uint32_t nHead = m_nFreeHeads[nOrder];
	m_pFreeOrders[nLeaf] = nOrder;
	m_pFreePrevious[nLeaf] = std::numeric_limits<uint32_t>::max();
	m_pFreeNext[nLeaf] = nHead;
	if ( nHead != std::numeric_limits<uint32_t>::max() ) {
		m_pFreePrevious[nHead] = nLeaf;
	}
	m_nFreeHeads[nOrder] = nLeaf;
	m_nFreeMask |= 1u << nOrder;
}

void SIRBuddyAllocator::unlinkFree( uint32_t nLeaf, uint8_t nOrder )
{
	const uint32_t nNext = m_pFreeNext[nLeaf];
	const uint32_t nPrevious = m_pFreePrevious[nLeaf];
	if ( nPrevious == UINT32_MAX ) {
		m_nFreeHeads[nOrder] = nNext;
	} else {
		m_pFreeNext[nPrevious] = nNext;
	}
	if ( nNext != UINT32_MAX ) {
		m_pFreePrevious[nNext] = nPrevious;
	}
	m_pFreeOrders[nLeaf] = SIR_BUDDY_FULL;
	if ( m_nFreeHeads[nOrder] == UINT32_MAX ) {
		m_nFreeMask &= ~( 1u << nOrder );
	}
}

uint8_t SIRBuddyAllocator::readCommitState( uint32_t nNode ) const
{
	const uint32_t nBit = nNode * 2;
	return static_cast<uint8_t>( ( m_pCommitTree[nBit / 8] >> ( nBit % 8 ) ) & 3u );
}

void SIRBuddyAllocator::writeCommitState( uint32_t nNode, uint8_t nState )
{
	const uint32_t nBit = nNode * 2;
	const uint8_t nMask = static_cast<uint8_t>( 3u << ( nBit % 8 ) );
	uint8_t& nWord = m_pCommitTree[nBit / 8];
	nWord = static_cast<uint8_t>( ( nWord & ~nMask ) | ( nState << ( nBit % 8 ) ) );
}

uint8_t SIRBuddyAllocator::effectiveCommitState( uint32_t nNode ) const
{
	// A parent marked FULL/NONE lazily overrides its descendants.
	uint32_t nHighest = 1;
	while ( nHighest <= nNode / 2 ) {
		nHighest <<= 1;
	}
	uint32_t nCurrent = 1;
	for ( uint32_t nBit = nHighest >> 1; nBit != 0; nBit >>= 1 ) {
		const uint8_t nState = readCommitState( nCurrent );
		if ( nState != SIR_COMMIT_MIXED ) {
			return nState;
		}
		nCurrent = ( nCurrent << 1 ) | ( ( nNode & nBit ) != 0 ? 1u : 0u );
	}
	return readCommitState( nCurrent );
}

void SIRBuddyAllocator::setCommitState( uint32_t nNode, uint8_t nState )
{
	// Push lazy uniform state only along the path being changed.
	uint32_t nHighest = 1;
	while ( nHighest <= nNode / 2 ) {
		nHighest <<= 1;
	}
	uint32_t nCurrent = 1;
	for ( uint32_t nBit = nHighest >> 1; nBit != 0; nBit >>= 1 ) {
		const uint8_t nPrevious = readCommitState( nCurrent );
		if ( nPrevious != SIR_COMMIT_MIXED ) {
			writeCommitState( nCurrent << 1, nPrevious );
			writeCommitState( ( nCurrent << 1 ) + 1, nPrevious );
			writeCommitState( nCurrent, SIR_COMMIT_MIXED );
		}
		nCurrent = ( nCurrent << 1 ) | ( ( nNode & nBit ) != 0 ? 1u : 0u );
	}
	writeCommitState( nNode, nState );
	for ( nCurrent = nNode >> 1; nCurrent != 0; nCurrent >>= 1 ) {
		const uint8_t nLeft = readCommitState( nCurrent << 1 );
		const uint8_t nRight = readCommitState( ( nCurrent << 1 ) + 1 );
		writeCommitState( nCurrent, nLeft == nRight ? nLeft : SIR_COMMIT_MIXED );
	}
}

void SIRBuddyAllocator::setLeafCommitRange( uint32_t nFirst, uint32_t nCount, bool bCommitted )
{
	uint32_t nIndex = nFirst;
	const uint32_t nLast = nFirst + nCount;
	while ( nIndex < nLast ) {
		const uint32_t nBit = nIndex & 63;
		const uint32_t nSpan = ( nLast - nIndex ) < ( 64 - nBit ) ? ( nLast - nIndex ) : ( 64 - nBit );
		const uint64_t nMask = ( nSpan == 64 ? UINT64_MAX : ( ( 1ull << nSpan ) - 1 ) ) << nBit;
		uint64_t& nWord = m_pCommittedLeafBits[nIndex >> 6];
		nWord = bCommitted ? ( nWord | nMask ) : ( nWord & ~nMask );
		nIndex += nSpan;
	}
}

bool SIRBuddyAllocator::trimUnusedPages( void )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}
	coalesceEmpty();
	// The order lists are unordered. Walk the physical partition once to
	// coalesce adjacent free buddies of different orders into one OS request.
	for ( uint32_t iLeaf = 0; iLeaf < m_nLeafCount; ) {
		const uint8_t nAllocated = m_pAllocatedOrders[iLeaf];
		if ( nAllocated <= m_nRootOrder ) {
			iLeaf += 1u << nAllocated;
			continue;
		}
		const uint32_t iBegin = iLeaf;
		bool bCommitted = false;
		while ( iLeaf < m_nLeafCount && m_pFreeOrders[iLeaf] <= m_nRootOrder ) {
			const uint8_t nOrder = m_pFreeOrders[iLeaf];
			const uint32_t nNode = ( 1u << ( m_nRootOrder - nOrder ) ) + ( iLeaf >> nOrder );
			bCommitted |= effectiveCommitState( nNode ) != SIR_COMMIT_NONE;
			iLeaf += 1u << nOrder;
		}
		if ( iLeaf == iBegin ) {
			return false;
		}
		if ( !bCommitted ) {
			continue;
		}
		if ( !m_pSegment->decommit( uint64_t( iBegin ) << m_nMinShift, uint64_t( iLeaf - iBegin ) << m_nMinShift ) ) {
			return false;
		}
		setLeafCommitRange( iBegin, iLeaf - iBegin, false );
		for ( uint32_t i = iBegin; i < iLeaf; ) {
			const uint8_t nOrder = m_pFreeOrders[i];
			const uint32_t nNode = ( 1u << ( m_nRootOrder - nOrder ) ) + ( i >> nOrder );
			setCommitState( nNode, SIR_COMMIT_NONE );
			i += 1u << nOrder;
		}
	}
	return true;
}

uint64_t SIRBuddyAllocator::getAllocatedBytes( void ) const
{
	return m_nAllocatedBytes;
}

uint32_t SIRBuddyAllocator::getAllocationCount( void ) const
{
	return m_nAllocationCount;
}

uint64_t SIRBuddyAllocator::getMinimumBlockBytes( void ) const
{
	return m_nMinBlockBytes;
}

uint64_t SIRBuddyAllocator::getCapacity( void ) const
{
	return m_pSegment != nullptr ? m_nCapacity : 0;
}

bool SIRBuddyAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nAllocationCount != 0 || !trimUnusedPages() ) {
		return false;
	}
	if ( !m_pSegment->getManager()->releaseRecyclableMetadata(
			 m_pFreeNext, getRequiredMetadataBytes( m_nCapacity, m_nMinBlockBytes ), m_pSegment->getDomain() ) ) {
		return false;
	}
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	this->~SIRBuddyAllocator();
	new ( this ) SIRBuddyAllocator();
	return true;
}
