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

#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <Core/Memory/Heaps/SIRBoundaryHeapOps.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <cstring>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

SIRFreeListAllocator::SIRFreeListAllocator( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_nCommittedBytes( 0 ),
	  m_nCapacityBytes( 0 ),
	  m_nIncrementBytes( 0 ),
	  m_nNonemptyClasses( 0 ),
	  m_nFreeHeads{},
	  m_nLastBlock( SIRHeapBlock::NONE ),
	  m_nAllocatedBlockBytes( 0 ),
	  m_nAllocationCount( 0 )
{
	for ( uint32_t i = 0; i < SIR_FREE_CLASSES; ++i ) {
		m_nFreeHeads[i] = SIRHeapBlock::NONE;
	}
}

bool SIRFreeListAllocator::init( SIRMemorySegment *pSegment,
	uint32_t nCommitIncrementBytes,
	uint32_t nSmallReserveBytes,
	const SIRSmallBlockHeapConfig& config )
{
	return SIRBoundaryHeapOps::init( *this, pSegment, nCommitIncrementBytes, nSmallReserveBytes, config );
}

bool SIRFreeListAllocator::initForOwner( SIRMemorySegment *pSegment, const void *pParent )
{
	return SIRBoundaryHeapOps::init( *this, pSegment, 65536, SIRSmallBlockHeap::AUTO_RESERVE, {}, pParent );
}

bool SIRFreeListAllocator::releaseUnusedSmallReservation( void )
{
	return SIRBoundaryHeapOps::releaseUnusedSmallReservation( *this );
}

SIRHeapBlockDescriptor *SIRFreeListAllocator::block( uint32_t nOffset ) const
{
	return SIRBoundaryHeapOps::block( *this, nOffset );
}

uint32_t SIRFreeListAllocator::classForSize( uint32_t nBytes )
{
	// Sixteen exact 16-byte bins through 256 bytes, then two bins per
	// power-of-two range. 64 bins cover the full 32-bit offset address space.
	if ( nBytes <= 256 ) {
		return ( ( nBytes + 15 ) >> 4 ) - 1;
	}
	const uint32_t nValue = nBytes - 1;
	const uint32_t nLog = SIRBitOps::lastBit32( nValue );
	const uint32_t nRangeBase = 1u << nLog;
	const uint32_t nSubClass = ( nValue - nRangeBase ) >= ( nRangeBase >> 1 ) ? 1u : 0u;
	return 16u + ( nLog - 8u ) * 2u + nSubClass;
}

void SIRFreeListAllocator::insertFree( uint32_t nOffset )
{
	SIRHeapBlockDescriptor *pBlock = block( nOffset );
	const uint32_t nClass = classForSize( SIRHeapBlock::size( pBlock ) );
	SIRBoundaryHeapOps::linkFree( *this, nOffset, m_nFreeHeads[nClass], pBlock );
	m_nNonemptyClasses |= 1ull << nClass;
}

void SIRFreeListAllocator::removeFree( uint32_t nOffset )
{
	removeFreeAtClass( nOffset, classForSize( SIRHeapBlock::size( block( nOffset ) ) ) );
}

void SIRFreeListAllocator::removeFreeAtClass( uint32_t nOffset, uint32_t nClass )
{
	SIRHeapBlockDescriptor *pBlock = block( nOffset );
	SIRBoundaryHeapOps::unlinkFree( *this, m_nFreeHeads[nClass], pBlock );
	if ( m_nFreeHeads[nClass] == SIRHeapBlock::NONE ) {
		m_nNonemptyClasses &= ~( 1ull << nClass );
	}
}

void SIRFreeListAllocator::updateNextPrev( uint32_t nOffset )
{
	SIRBoundaryHeapOps::updateNextPrev( *this, nOffset );
}

bool SIRFreeListAllocator::requiredBytes( uint32_t nBytes, uint32_t nAlignment, uint32_t *pBytes ) const
{
	return SIRBoundaryHeapOps::requiredBytes( *this, nBytes, nAlignment, pBytes );
}

uint32_t SIRFreeListAllocator::usedBytes( uint32_t nOffset, uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset ) const
{
	return SIRBoundaryHeapOps::usedBytes( *this, nOffset, nBytes, nAlignment, pUserOffset );
}

bool SIRFreeListAllocator::grow( uint32_t nMinimumBytes, bool bAllowTransfer )
{
	return SIRBoundaryHeapOps::grow( *this, nMinimumBytes, bAllowTransfer );
}

void *SIRFreeListAllocator::allocateBlock( uint32_t nOffset, uint32_t nUsed, uint32_t nUserOffset, uint32_t nClass )
{
	return SIRBoundaryHeapOps::allocateBlock( *this, nOffset, nUsed, nUserOffset, nClass );
}

void *SIRFreeListAllocator::alloc( uint32_t nBytes, uint32_t nAlignment )
{
	return allocBounded( nBytes, nAlignment, UINT32_MAX );
}

void *SIRFreeListAllocator::allocBounded( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates )
{
	if ( nMaximumCandidates == 0 ) {
		return nullptr;
	}
	return allocInternal( nBytes, nAlignment, nMaximumCandidates );
}

void *SIRFreeListAllocator::allocBudgeted( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates, uint32_t nMaximumMaintenanceSteps )
{
	return nMaximumCandidates != 0 ? allocInternal( nBytes, nAlignment, nMaximumCandidates, &nMaximumMaintenanceSteps ) : nullptr;
}

uint32_t SIRFreeListAllocator::serviceDeferred( uint32_t nMaximumSteps )
{
	return SIRBoundaryHeapOps::serviceDeferred( *this, nMaximumSteps );
}

void SIRFreeListAllocator::drainDeferred( void )
{
	flushPending();
}

void *SIRFreeListAllocator::allocInternal( uint32_t nBytes, uint32_t nAlignment, uint32_t& rRemaining, uint32_t *pMaintenance )
{
	const SIRBoundaryHeapOps::AllocationStart start = SIRBoundaryHeapOps::beginAllocation( *this, nBytes, nAlignment );
	if ( start.nWorst == 0 ) {
		return start.pMemory;
	}
	const uint32_t nWorst = start.nWorst;
	// The 16 exact bins can use their head without scanning or alignment math.
	// Coarse classes retain block-by-block checks for suitability.
	const uint32_t nMinimum = nAlignment <= 16 ? nWorst : ( static_cast<uint32_t>( SIR_ALIGN_UP( static_cast<uint64_t>( nBytes ) + 16ull, 16ull ) ) );
	const uint32_t nFirstClass = classForSize( nMinimum < SIRHeapBlock::MINIMUM ? SIRHeapBlock::MINIMUM : nMinimum );
	bool bGrown = false;
	for ( uint32_t nAttempt = 0; nAttempt < 3; ++nAttempt ) {
		// Common exact-bin requests resolve at the class head in constant time.
		if ( nAlignment <= 16 && nFirstClass < 16 ) {
			const uint32_t nHead = m_nFreeHeads[nFirstClass];
			for ( uint32_t i = nHead; i != SIRHeapBlock::NONE; i = block( i )->nNextFreeOffset ) {
				if ( rRemaining == 0 ) {
					return nullptr;
				}
				--rRemaining;
				void *pMemory = allocateBlock( i, nMinimum, i + 16, nFirstClass );
				if ( pMemory != nullptr ) {
					return pMemory;
				}
			}
		}
		uint64_t nClasses = m_nNonemptyClasses & ( UINT64_MAX << nFirstClass );
		if ( nAlignment <= 16 && nFirstClass < 16 ) {
			nClasses &= ~( 1ull << nFirstClass );
		}
		while ( nClasses != 0 ) {
			const uint32_t nClass = SIRBitOps::firstBit( nClasses );
			for ( uint32_t nIndex = m_nFreeHeads[nClass]; nIndex != SIRHeapBlock::NONE; nIndex = block( nIndex )->nNextFreeOffset ) {
				if ( rRemaining == 0 ) {
					return nullptr;
				}
				--rRemaining;
				uint32_t nUserOffset = 0;
				const uint32_t nUsed = nAlignment <= 16 ? ( nUserOffset = nIndex + 16, nMinimum ) : usedBytes( nIndex, nBytes, nAlignment, &nUserOffset );
				if ( nUsed != 0 && nUsed <= SIRHeapBlock::size( block( nIndex ) ) ) {
					void *pMemory = allocateBlock( nIndex, nUsed, nUserOffset, nClass );
					if ( pMemory != nullptr ) {
						return pMemory;
					}
				}
			}
			nClasses &= nClasses - 1;
		}
		if ( rRemaining == 0 ) {
			break;
		}
		if ( m_nDeferredCount != 0 ) {
			if ( pMaintenance != nullptr && *pMaintenance == 0 ) {
				return nullptr;
			}
			SIRBoundaryHeapOps::serviceOnAllocation( *this, pMaintenance );
			continue;
		}
		if ( bGrown || !grow( nWorst, pMaintenance == nullptr ) ) {
			break;
		}
		bGrown = true;
	}
	return nullptr;
}

bool SIRFreeListAllocator::free( void *pMemory )
{
	return SIRBoundaryHeapOps::free( *this, pMemory );
}

void SIRFreeListAllocator::flushPending( void )
{
	SIRBoundaryHeapOps::flushPending( *this );
}

uint32_t SIRFreeListAllocator::getUsableSize( const void *pMemory ) const
{
	return SIRBoundaryHeapOps::getUsableSize( *this, pMemory );
}

bool SIRFreeListAllocator::resizeInPlace( void *pMemory, uint32_t nBytes )
{
	return SIRBoundaryHeapOps::resizeInPlace( *this, pMemory, nBytes );
}

bool SIRFreeListAllocator::trimUnusedPages( void )
{
	return SIRBoundaryHeapOps::trimUnusedPages( *this );
}

bool SIRFreeListAllocator::shutdown( void )
{
	return SIRBoundaryHeapOps::shutdown( *this );
}

uint32_t SIRFreeListAllocator::getAllocationCount( void ) const
{
	return SIRBoundaryHeapOps::getAllocationCount( *this );
}

uint32_t SIRFreeListAllocator::getCommittedBytes( void ) const
{
	return SIRBoundaryHeapOps::getCommittedBytes( *this );
}

uint32_t SIRFreeListAllocator::getAllocatedBlockBytes( void ) const
{
	return SIRBoundaryHeapOps::getAllocatedBlockBytes( *this );
}

bool SIRFreeListAllocator::enableExternalFreeHeaders( void )
{
	return SIRBoundaryHeapOps::enableExternalFreeHeaders( *this );
}
