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

#include <Core/Memory/Allocators/SIRTLSFAllocator.h>
#include <Core/Memory/Heaps/SIRBoundaryHeapOps.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <cstring>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

SIRTLSFAllocator::SIRTLSFAllocator( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_nCommittedBytes( 0 ),
	  m_nCapacityBytes( 0 ),
	  m_nIncrementBytes( 0 ),
	  m_nPageSize( 0 ),
	  m_nLastBlock( SIRHeapBlock::NONE ),
	  m_nAllocatedBlockBytes( 0 ),
	  m_nAllocationCount( 0 ),
	  m_nFirstLevelBitmap( 0 ),
	  m_nSecondLevelBitmap{},
	  m_nFreeHeads{}
{
	for ( uint32_t i = 0; i < 32; ++i ) {
		for ( uint32_t j = 0; j < 16; ++j ) {
			m_nFreeHeads[i][j] = SIRHeapBlock::NONE;
		}
	}
}

bool SIRTLSFAllocator::init( SIRMemorySegment *pSegment, uint32_t nCommitIncrementBytes, uint32_t nSmallReserveBytes, const SIRSmallBlockHeapConfig& config )
{
	return SIRBoundaryHeapOps::init( *this, pSegment, nCommitIncrementBytes, nSmallReserveBytes, config );
}

bool SIRTLSFAllocator::initForOwner( SIRMemorySegment *pSegment, const void *pParent )
{
	return SIRBoundaryHeapOps::init( *this, pSegment, 65536, SIRSmallBlockHeap::AUTO_RESERVE, {}, pParent );
}

bool SIRTLSFAllocator::releaseUnusedSmallReservation( void )
{
	return SIRBoundaryHeapOps::releaseUnusedSmallReservation( *this );
}

SIRHeapBlockDescriptor *SIRTLSFAllocator::block( uint32_t nOffset ) const
{
	return SIRBoundaryHeapOps::block( *this, nOffset );
}

bool SIRTLSFAllocator::mapSize( uint32_t nSize, bool bRoundUp, uint32_t *pFirstLevel, uint32_t *pSecondLevel )
{
	if ( nSize < 16 || pFirstLevel == nullptr || pSecondLevel == nullptr ) {
		return false;
	}
	// All physical heap blocks have 16-byte granularity. The two-level
	// mapping uses one leading-bit scan and shifts rather than division.
	const uint32_t nUnits = ( nSize >> 4 ) + ( ( nSize & 15u ) != 0 );
	if ( nUnits < 16 ) {
		*pFirstLevel = 0;
		*pSecondLevel = nUnits - 1;
		return true;
	}
	const uint32_t nLog = SIRBitOps::lastBit32( nUnits );
	const uint32_t nShift = nLog - 4;
	const uint32_t nRemainder = nUnits - ( 1u << nLog );
	const uint32_t nMask = ( 1u << nShift ) - 1;
	uint32_t nFirst = nLog - 3;
	uint32_t nSecond = nRemainder >> nShift;
	if ( bRoundUp && ( nRemainder & nMask ) != 0 ) {
		if ( ++nSecond == 16 ) {
			++nFirst;
			nSecond = 0;
		}
	}
	if ( nFirst >= 32 ) {
		return false;
	}
	*pFirstLevel = nFirst;
	*pSecondLevel = nSecond;
	return true;
}

uint32_t SIRTLSFAllocator::findSuitable( uint32_t nBytes ) const
{
	uint32_t nFirst = 0;
	uint32_t nSecond = 0;
	if ( !mapSize( nBytes, false, &nFirst, &nSecond ) ) {
		return SIRHeapBlock::NONE;
	}
	const uint32_t nHead = m_nFreeHeads[nFirst][nSecond];
	if ( nHead != SIRHeapBlock::NONE && SIRHeapBlock::size( block( nHead ) ) >= nBytes ) {
		return nHead;
	}
	uint32_t nCandidate = m_nSecondLevelBitmap[nFirst] & ( 0xffffu << ( nSecond + 1 ) );
	if ( nCandidate == 0 ) {
		if ( nFirst == 31 ) {
			return SIRHeapBlock::NONE;
		}
		const uint32_t nNextLevels = m_nFirstLevelBitmap & ( 0xffffffffu << ( nFirst + 1 ) );
		if ( nNextLevels == 0 ) {
			return SIRHeapBlock::NONE;
		}
		nFirst = SIRBitOps::firstBit32( nNextLevels );
		nCandidate = m_nSecondLevelBitmap[nFirst];
	}
	return m_nFreeHeads[nFirst][SIRBitOps::firstBit32( nCandidate )];
}

void SIRTLSFAllocator::insertFree( uint32_t nOffset )
{
	SIRHeapBlockDescriptor *pBlock = block( nOffset );
	uint32_t nFirst = 0;
	uint32_t nSecond = 0;
	mapSize( SIRHeapBlock::size( pBlock ), false, &nFirst, &nSecond );
	uint32_t& nHead = m_nFreeHeads[nFirst][nSecond];
	SIRBoundaryHeapOps::linkFree( *this, nOffset, nHead, pBlock );
	m_nSecondLevelBitmap[nFirst] |= 1u << nSecond;
	m_nFirstLevelBitmap |= 1u << nFirst;
}

void SIRTLSFAllocator::removeFree( uint32_t nOffset )
{
	SIRHeapBlockDescriptor *pBlock = block( nOffset );
	uint32_t nFirst = 0;
	uint32_t nSecond = 0;
	mapSize( SIRHeapBlock::size( pBlock ), false, &nFirst, &nSecond );
	uint32_t& nHead = m_nFreeHeads[nFirst][nSecond];
	SIRBoundaryHeapOps::unlinkFree( *this, nHead, pBlock );
	if ( nHead == SIRHeapBlock::NONE ) {
		m_nSecondLevelBitmap[nFirst] &= ~( 1u << nSecond );
		if ( m_nSecondLevelBitmap[nFirst] == 0 ) {
			m_nFirstLevelBitmap &= ~( 1u << nFirst );
		}
	}
}

void SIRTLSFAllocator::updateNextPrev( uint32_t nOffset )
{
	SIRBoundaryHeapOps::updateNextPrev( *this, nOffset );
}

bool SIRTLSFAllocator::requiredBytes( uint32_t nBytes, uint32_t nAlignment, uint32_t *pBytes ) const
{
	return SIRBoundaryHeapOps::requiredBytes( *this, nBytes, nAlignment, pBytes );
}

uint32_t SIRTLSFAllocator::usedBytes( uint32_t nOffset, uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset ) const
{
	return SIRBoundaryHeapOps::usedBytes( *this, nOffset, nBytes, nAlignment, pUserOffset );
}

bool SIRTLSFAllocator::grow( uint32_t nMinimumBytes, bool bAllowTransfer )
{
	return SIRBoundaryHeapOps::grow( *this, nMinimumBytes, bAllowTransfer );
}

void *SIRTLSFAllocator::allocateBlock( uint32_t nOffset, uint32_t nUsed, uint32_t nUserOffset )
{
	return SIRBoundaryHeapOps::allocateBlock( *this, nOffset, nUsed, nUserOffset, 0 );
}

void *SIRTLSFAllocator::alloc( uint32_t nBytes, uint32_t nAlignment )
{
	return allocBounded( nBytes, nAlignment, UINT32_MAX );
}

void *SIRTLSFAllocator::allocBounded( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates )
{
	if ( nMaximumCandidates == 0 ) {
		return nullptr;
	}
	return allocInternal( nBytes, nAlignment, nMaximumCandidates );
}

void *SIRTLSFAllocator::allocBudgeted( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates, uint32_t nMaximumMaintenanceSteps )
{
	return nMaximumCandidates != 0 ? allocInternal( nBytes, nAlignment, nMaximumCandidates, &nMaximumMaintenanceSteps ) : nullptr;
}

uint32_t SIRTLSFAllocator::serviceDeferred( uint32_t nMaximumSteps )
{
	return SIRBoundaryHeapOps::serviceDeferred( *this, nMaximumSteps );
}

void SIRTLSFAllocator::drainDeferred( void )
{
	flushPending();
}

void *SIRTLSFAllocator::allocInternal( uint32_t nBytes, uint32_t nAlignment, uint32_t& rRemaining, uint32_t *pMaintenance )
{
	const SIRBoundaryHeapOps::AllocationStart start = SIRBoundaryHeapOps::beginAllocation( *this, nBytes, nAlignment );
	if ( start.nWorst == 0 ) {
		return start.pMemory;
	}
	const uint32_t nWorst = start.nWorst;
	uint32_t nIndex = findSuitable( nWorst );
	if ( nIndex == SIRHeapBlock::NONE && m_nDeferredCount != 0 ) {
		SIRBoundaryHeapOps::serviceOnAllocation( *this, pMaintenance );
		nIndex = findSuitable( nWorst );
	}
	if ( nIndex == SIRHeapBlock::NONE ) {
		uint32_t nFirst = 0, nSecond = 0;
		if ( !mapSize( nWorst, true, &nFirst, &nSecond ) ) {
			return nullptr;
		}
		const uint64_t nRounded = nFirst == 0 ? ( nSecond + 1 ) * 16ull : ( 16ull + nSecond ) << ( nFirst + 3 );
		if ( nRounded > UINT32_MAX || !grow( static_cast<uint32_t>( nRounded ), pMaintenance == nullptr ) ) {
			// Preserve the constant-time normal lookup; only search on pressure.
			void *pRecovered = allocateAfterBackingDenial( nBytes, nAlignment, nWorst, SIRHeapBlock::NONE, rRemaining, pMaintenance );
			if ( pRecovered != nullptr ) {
				return pRecovered;
			}
			if ( rRemaining == 0 || !grow( nWorst, pMaintenance == nullptr ) ) {
				return nullptr;
			}
		}
		nIndex = findSuitable( nWorst );
	}
	if ( nIndex == SIRHeapBlock::NONE ) {
		return allocateAfterBackingDenial( nBytes, nAlignment, nWorst, SIRHeapBlock::NONE, rRemaining, pMaintenance );
	}
	if ( rRemaining == 0 ) {
		return nullptr;
	}
	--rRemaining;
	uint32_t nUserOffset = 0;
	const uint32_t nUsed = nAlignment <= 16 ? ( nUserOffset = nIndex + 16, nWorst ) : usedBytes( nIndex, nBytes, nAlignment, &nUserOffset );
	if ( nUsed == 0 || nUsed > SIRHeapBlock::size( block( nIndex ) ) ) {
		return nullptr;
	}
	void *pMemory = allocateBlock( nIndex, nUsed, nUserOffset );
	return pMemory != nullptr ? pMemory : allocateAfterBackingDenial( nBytes, nAlignment, nWorst, nIndex, rRemaining, pMaintenance );
}

void *SIRTLSFAllocator::allocateAfterBackingDenial( uint32_t nBytes, uint32_t nAlignment, uint32_t nWorst, uint32_t iRejected, uint32_t& rRemaining, uint32_t *pMaintenance )
{
	if ( m_nDeferredCount != 0 ) {
		SIRBoundaryHeapOps::serviceOnAllocation( *this, pMaintenance );
		iRejected = SIRHeapBlock::NONE;
	}
	uint32_t nFirst = 0, nSecond = 0;
	const uint32_t nMinimum = nAlignment <= 16 ? nWorst : static_cast<uint32_t>( SIR_ALIGN_UP( uint64_t( nBytes ) + 16, 16ull ) );
	if ( !mapSize( nMinimum < SIRHeapBlock::MINIMUM ? SIRHeapBlock::MINIMUM : nMinimum, false, &nFirst, &nSecond ) ) {
		return nullptr;
	}
	uint32_t nLevels = m_nFirstLevelBitmap & ( UINT32_MAX << nFirst );
	while ( nLevels != 0 ) {
		const uint32_t iLevel = SIRBitOps::firstBit32( nLevels );
		uint32_t nBins = m_nSecondLevelBitmap[iLevel];
		if ( iLevel == nFirst ) {
			nBins &= UINT32_MAX << nSecond;
		}
		while ( nBins != 0 ) {
			const uint32_t iBin = SIRBitOps::firstBit32( nBins );
			for ( uint32_t i = m_nFreeHeads[iLevel][iBin]; i != SIRHeapBlock::NONE; i = block( i )->nNextFreeOffset ) {
				if ( rRemaining == 0 ) {
					return nullptr;
				}
				--rRemaining;
				if ( i == iRejected || SIRHeapBlock::size( block( i ) ) < nMinimum ) {
					continue;
				}
				uint32_t nUserOffset = 0;
				const uint32_t nUsed = usedBytes( i, nBytes, nAlignment, &nUserOffset );
				if ( nUsed != 0 && nUsed <= SIRHeapBlock::size( block( i ) ) ) {
					void *pMemory = allocateBlock( i, nUsed, nUserOffset );
					if ( pMemory != nullptr ) {
						return pMemory;
					}
				}
			}
			nBins &= nBins - 1;
		}
		nLevels &= nLevels - 1;
	}
	return nullptr;
}

bool SIRTLSFAllocator::free( void *pMemory )
{
	return SIRBoundaryHeapOps::free( *this, pMemory );
}

void SIRTLSFAllocator::flushPending( void )
{
	SIRBoundaryHeapOps::flushPending( *this );
}

uint32_t SIRTLSFAllocator::getUsableSize( const void *pMemory ) const
{
	return SIRBoundaryHeapOps::getUsableSize( *this, pMemory );
}

bool SIRTLSFAllocator::resizeInPlace( void *pMemory, uint32_t nBytes )
{
	return SIRBoundaryHeapOps::resizeInPlace( *this, pMemory, nBytes );
}

bool SIRTLSFAllocator::trimUnusedPages( void )
{
	return SIRBoundaryHeapOps::trimUnusedPages( *this );
}

bool SIRTLSFAllocator::shutdown( void )
{
	return SIRBoundaryHeapOps::shutdown( *this );
}

uint32_t SIRTLSFAllocator::getAllocationCount( void ) const
{
	return SIRBoundaryHeapOps::getAllocationCount( *this );
}

uint32_t SIRTLSFAllocator::getCommittedBytes( void ) const
{
	return SIRBoundaryHeapOps::getCommittedBytes( *this );
}

uint32_t SIRTLSFAllocator::getAllocatedBlockBytes( void ) const
{
	return SIRBoundaryHeapOps::getAllocatedBlockBytes( *this );
}

bool SIRTLSFAllocator::enableExternalFreeHeaders( void )
{
	return SIRBoundaryHeapOps::enableExternalFreeHeaders( *this );
}
