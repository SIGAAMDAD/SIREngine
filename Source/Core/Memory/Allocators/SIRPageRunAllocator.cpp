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

#include <Core/Memory/Allocators/SIRPageRunAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRBitOps.h>
#include <cstring>
#include <limits>

SIRPageRunAllocator::SIRPageRunAllocator( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_pFreeRuns( nullptr ),
	  m_nPageCount( 0 ),
	  m_nPageBytes( 0 ),
	  m_nAllocationCount( 0 ),
	  m_nAllocatedBytes( 0 )
{
}

uint64_t SIRPageRunAllocator::getRequiredMetadataBytes( uint64_t nCapacityBytes, uint64_t nPageBytes )
{
	if ( nCapacityBytes == 0 || nPageBytes == 0 || !SIR_IS_POWER_OF_TWO( nPageBytes ) || nCapacityBytes % nPageBytes != 0 ||
		 nCapacityBytes / nPageBytes > UINT32_MAX || nCapacityBytes / nPageBytes > UINT64_MAX / ( sizeof( SIRFreeRun ) + 4 ) ) {
		return 0;
	}
	return SIR_ALIGN_UP( ( nCapacityBytes / nPageBytes ) * ( sizeof( SIRFreeRun ) + 4 ) + 8, nPageBytes );
}

bool SIRPageRunAllocator::init( SIRMemorySegment *pSegment )
{
	return initForOwner( pSegment, nullptr );
}

bool SIRPageRunAllocator::initForOwner( SIRMemorySegment *pSegment, const void *pParent )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || pSegment->getPageSize() > UINT32_MAX ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this, pParent );
	if ( !claim ) {
		return false;
	}
	const uint64_t nBytes = getRequiredMetadataBytes( pSegment->getReservedBytes(), pSegment->getPageSize() );
	if ( nBytes == 0 ) {
		return false;
	}
	void *pRaw = pSegment->getManager()->allocateRecyclableMetadata( nBytes, pSegment->getDomain() );
	if ( pRaw == nullptr ) {
		return false;
	}
	m_nPageCount = static_cast<uint32_t>( pSegment->getReservedBytes() / pSegment->getPageSize() );
	m_nPageBytes = static_cast<uint32_t>( pSegment->getPageSize() );
	for ( uint32_t n = m_nPageBytes; n > 1; n >>= 1 ) {
		++m_nPageShift;
	}
	m_pFreeRuns = static_cast<SIRFreeRun *>( pRaw );
	m_pFreeEnds = reinterpret_cast<uint32_t *>( m_pFreeRuns + m_nPageCount );
	std::memset( m_nFreeHeads, 0xff, sizeof( m_nFreeHeads ) );
	insertRun( 0, m_nPageCount );
	m_pSegment = pSegment;
	m_nPreferredPageBytes = pSegment->getPreferredPageBytes();
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_bOwnsSegment = pParent == nullptr;
	claim.retain();
	return true;
}

uint32_t SIRPageRunAllocator::runBin( uint32_t nPages )
{
	return nPages <= 64 ? nPages - 1 : 64 + SIRBitOps::lastBit32( nPages - 1 ) - 6;
}

void SIRPageRunAllocator::unlinkRun( uint32_t nFirst )
{
	const SIRFreeRun run = m_pFreeRuns[nFirst];
	const uint32_t nBin = runBin( run.nPages );
	if ( run.nPrevious == SIR_NONE ) {
		m_nFreeHeads[nBin] = run.nNext;
	} else {
		m_pFreeRuns[run.nPrevious].nNext = run.nNext;
	}
	if ( run.nNext != SIR_NONE ) {
		m_pFreeRuns[run.nNext].nPrevious = run.nPrevious;
	}
	if ( nBin < 64 && m_nFreeHeads[nBin] == SIR_NONE ) {
		m_nFreeMask &= ~( 1ull << nBin );
	}
	m_pFreeEnds[nFirst + run.nPages - 1] = 0;
	m_pFreeRuns[nFirst] = {};
}

void SIRPageRunAllocator::insertRun( uint32_t nFirst, uint32_t nPages )
{
	if ( nFirst != 0 && m_pFreeEnds[nFirst - 1] != 0 ) {
		const uint32_t nPrevious = m_pFreeEnds[nFirst - 1] - 1;
		nPages += m_pFreeRuns[nPrevious].nPages;
		unlinkRun( nPrevious );
		nFirst = nPrevious;
	}
	const uint32_t nEnd = nFirst + nPages;
	if ( nEnd < m_nPageCount && m_pFreeRuns[nEnd].nPages != 0 ) {
		nPages += m_pFreeRuns[nEnd].nPages;
		unlinkRun( nEnd );
	}
	linkRun( nFirst, nPages );
}

void SIRPageRunAllocator::linkRun( uint32_t nFirst, uint32_t nPages )
{
	const uint32_t nBin = runBin( nPages );
	const uint32_t nHead = m_nFreeHeads[nBin];
	m_pFreeRuns[nFirst] = { nPages, nHead, SIR_NONE };
	if ( nHead != SIR_NONE ) {
		m_pFreeRuns[nHead].nPrevious = nFirst;
	}
	m_nFreeHeads[nBin] = nFirst;
	if ( nBin < 64 ) {
		m_nFreeMask |= 1ull << nBin;
	}
	m_pFreeEnds[nFirst + nPages - 1] = nFirst + 1;
}

uint32_t SIRPageRunAllocator::serviceDeferred( uint32_t nMaximumSteps )
{
	uint32_t nWork = 0;
	while ( m_nSinglePageHead != SIR_NONE && nWork < nMaximumSteps ) {
		const uint32_t nFirst = m_nSinglePageHead;
		m_nSinglePageHead = m_pFreeRuns[nFirst].nNext;
		m_pFreeRuns[nFirst] = {};
		insertRun( nFirst, 1 );
		--m_nSinglePageCount;
		++nWork;
	}
	return nWork;
}

void SIRPageRunAllocator::drainDeferred( void )
{
	flushSinglePages();
}

void SIRPageRunAllocator::flushSinglePages( void )
{
	serviceDeferred( UINT32_MAX );
}

void *SIRPageRunAllocator::alloc( uint64_t nBytes, uint64_t nAlignment )
{
	return allocBounded( nBytes, nAlignment, UINT32_MAX );
}

void *SIRPageRunAllocator::allocBounded( uint64_t nBytes, uint64_t nAlignment, uint32_t nMaximumCandidates )
{
	if ( nMaximumCandidates == 0 ) {
		return nullptr;
	}

	if ( m_nPreferredPageBytes > nAlignment && nBytes >= m_nPreferredPageBytes && SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		void *pMemory = allocInternal( nBytes, m_nPreferredPageBytes, nMaximumCandidates );
		if ( pMemory != nullptr ) {
			return pMemory;
		}
	}
	return allocInternal( nBytes, nAlignment, nMaximumCandidates );
}

void *SIRPageRunAllocator::allocBudgeted( uint64_t nBytes, uint64_t nAlignment, uint32_t nMaximumCandidates, uint32_t nMaximumMaintenanceSteps )
{
	if ( nMaximumCandidates == 0 ) {
		return nullptr;
	}
	if ( m_nPreferredPageBytes > nAlignment && nBytes >= m_nPreferredPageBytes && SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		void *pMemory = allocInternal( nBytes, m_nPreferredPageBytes, nMaximumCandidates, &nMaximumMaintenanceSteps );
		if ( pMemory != nullptr ) {
			return pMemory;
		}
	}
	return allocInternal( nBytes, nAlignment, nMaximumCandidates, &nMaximumMaintenanceSteps );
}

void *SIRPageRunAllocator::allocInternal( uint64_t nBytes, uint64_t nAlignment, uint32_t& rRemaining, uint32_t *pMaintenance )
{
	if ( rRemaining == 0 || m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ||
		 nBytes > static_cast<uint64_t>( m_nPageCount ) * m_nPageBytes || nAlignment > static_cast<uint64_t>( m_nPageCount ) * m_nPageBytes ) {
		return nullptr;
	}
	if ( nBytes > UINT64_MAX - m_nPageBytes + 1 ) {
		return nullptr;
	}
	const uint64_t nPages64 = ( nBytes + m_nPageBytes - 1 ) >> m_nPageShift;
	if ( nPages64 > UINT32_MAX ) {
		return nullptr;
	}
	const uint32_t nPages = static_cast<uint32_t>( nPages64 );
	const uint64_t nAlignPages = nAlignment <= m_nPageBytes ? 1 : ( nAlignment >> m_nPageShift );
	if ( nPages == 1 && nAlignPages == 1 ) {
		if ( m_nSinglePageStreak < 16 ) {
			++m_nSinglePageStreak;
		}
	} else {
		m_nSinglePageStreak = 0;
	}
	if ( nPages == 1 && nAlignPages == 1 && m_nSinglePageHead != SIR_NONE ) {
		const uint32_t nFirst = m_nSinglePageHead;
		m_nSinglePageHead = m_pFreeRuns[nFirst].nNext;
		m_pFreeRuns[nFirst] = {};
		--m_nSinglePageCount;
		--rRemaining;
		m_pFreeRuns[nFirst].nPrevious = 1;
		++m_nAllocationCount;
		m_nAllocatedBytes += m_nPageBytes;
		return m_pBase + ( uint64_t( nFirst ) << m_nPageShift );
	}
	// Multi-page or over-aligned requests see all free capacity.
	if ( m_nSinglePageHead != SIR_NONE ) {
		if ( pMaintenance == nullptr ) {
			flushSinglePages();
		} else {
			*pMaintenance -= serviceDeferred( *pMaintenance );
			if ( m_nSinglePageHead != SIR_NONE ) {
				return nullptr;
			}
		}
	}
	uint32_t nWinner = SIR_NONE;
	uint32_t nWinnerStart = 0;
	uint64_t nWaste = UINT64_MAX;
	uint64_t nMask = nPages <= 64 ? m_nFreeMask & ( UINT64_MAX << ( nPages - 1 ) ) : 0;
	if ( nAlignPages == 1 && nMask != 0 ) {
		uint32_t nBin = 0;
#if defined( __GNUC__ ) || defined( __clang__ )
		nBin = static_cast<uint32_t>( __builtin_ctzll( nMask ) );
#else
		while ( ( nMask & ( 1ull << nBin ) ) == 0 ) {
			++nBin;
		}
#endif
		--rRemaining;
		nWinner = m_nFreeHeads[nBin];
		nWinnerStart = nWinner;
	} else {
		const uint64_t nBasePage = reinterpret_cast<uintptr_t>( m_pBase ) >> m_nPageShift;
		uint32_t nBin = nPages <= 64 && nAlignPages != 1 ? nPages - 1 : ( nPages <= 64 ? 64 : runBin( nPages ) );
		for ( ; nBin < RUN_BIN_COUNT; ++nBin ) {
			if ( nBin < 64 && ( nMask & ( 1ull << nBin ) ) == 0 ) {
				continue;
			}
			uint32_t nLookahead = 0;
			for ( uint32_t nRun = m_nFreeHeads[nBin]; nRun != SIR_NONE; nRun = m_pFreeRuns[nRun].nNext ) {
				if ( rRemaining == 0 || ( nWinner != SIR_NONE && ++nLookahead == 8 ) ) {
					break;
				}
				--rRemaining;
				const uint64_t nAligned = ( ( nBasePage + nRun + nAlignPages - 1 ) & ~( nAlignPages - 1 ) ) - nBasePage;
				const uint64_t nEnd = static_cast<uint64_t>( nRun ) + m_pFreeRuns[nRun].nPages;
				if ( nAligned > nEnd || nPages > nEnd - nAligned ) {
					continue;
				}
				const uint64_t nSlack = nEnd - nAligned - nPages;
				if ( nSlack < nWaste ) {
					nWinner = nRun;
					nWinnerStart = static_cast<uint32_t>( nAligned );
					nWaste = nSlack;
				}
				if ( nWaste == 0 ) {
					break;
				}
			}
			if ( nWinner != SIR_NONE ) {
				break;
			}
		}
	}

	if ( nWinner == SIR_NONE ) {
		return nullptr;
	}
	// Prefer dense, already-backed preferred-page groups among a bounded
	// set of equivalent-size runs. The ordinary policy remains unchanged.
	if ( m_nPreferredPageBytes > m_nPageBytes && nAlignPages == 1 && nBytes < m_nPreferredPageBytes ) {
		const uint64_t nAllocBytes = uint64_t( nPages ) * m_nPageBytes;
		uint64_t nScore = m_pSegment->preferredPlacementScore( uint64_t( nWinnerStart ) * m_nPageBytes, nAllocBytes );
		const uint32_t nWinnerPages = m_pFreeRuns[nWinner].nPages;
		uint32_t nCandidate = m_pFreeRuns[nWinner].nNext;
		for ( uint32_t i = 0; i < 8 && nCandidate != SIR_NONE && rRemaining != 0; ++i ) {
			--rRemaining;
			if ( m_pFreeRuns[nCandidate].nPages == nWinnerPages ) {
				const uint64_t nCandidateScore = m_pSegment->preferredPlacementScore( uint64_t( nCandidate ) * m_nPageBytes, nAllocBytes );
				if ( nCandidateScore > nScore ) {
					nScore = nCandidateScore;
					nWinner = nCandidate;
					nWinnerStart = nCandidate;
				}
			}
			nCandidate = m_pFreeRuns[nCandidate].nNext;
		}
	}
	if ( nWinnerStart + nPages > m_nWarmPrefix &&
		 !m_pSegment->commit( static_cast<uint64_t>( nWinnerStart ) * m_nPageBytes, static_cast<uint64_t>( nPages ) * m_nPageBytes ) ) {
		return nullptr;
	}
	if ( nWinnerStart <= m_nWarmPrefix && nWinnerStart + nPages > m_nWarmPrefix ) {
		m_nWarmPrefix = nWinnerStart + nPages;
	}
	const uint32_t nEnd = nWinner + m_pFreeRuns[nWinner].nPages;
	unlinkRun( nWinner );
	if ( nWinner < nWinnerStart ) {
		linkRun( nWinner, nWinnerStart - nWinner );
	}
	if ( nWinnerStart + nPages < nEnd ) {
		linkRun( nWinnerStart + nPages, nEnd - nWinnerStart - nPages );
	}
	m_pFreeRuns[nWinnerStart].nPrevious = nPages;
	++m_nAllocationCount;
	m_nAllocatedBytes += static_cast<uint64_t>( nPages ) * m_nPageBytes;
	return m_pBase + static_cast<uint64_t>( nWinnerStart ) * m_nPageBytes;
}

uint32_t SIRPageRunAllocator::decodePage( const void *pMemory ) const
{
	if ( m_pSegment == nullptr || pMemory == nullptr ) {
		return SIR_NONE;
	}
	const uintptr_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase );
	if ( nOffset >= static_cast<uint64_t>( m_nPageCount ) * m_nPageBytes || ( nOffset & ( m_nPageBytes - 1 ) ) != 0 ) {
		return SIR_NONE;
	}
	return static_cast<uint32_t>( nOffset >> m_nPageShift );
}

uint64_t SIRPageRunAllocator::getUsableSize( const void *pMemory ) const
{
	const uint32_t nFirst = decodePage( pMemory );
	return nFirst != SIR_NONE ? static_cast<uint64_t>( allocationPages( nFirst ) ) * m_nPageBytes : 0;
}

bool SIRPageRunAllocator::free( void *pMemory )
{
	const uint32_t nFirst = decodePage( pMemory );
	if ( nFirst == SIR_NONE || allocationPages( nFirst ) == 0 ) {
		return false;
	}
	const uint32_t nPages = allocationPages( nFirst );
	m_pFreeRuns[nFirst].nPrevious = 0;
	if ( nPages == 1 && m_nSinglePageStreak == 16 && m_nSinglePageCount < SINGLE_PAGE_CACHE_LIMIT ) {
		if ( m_nPreferredPageBytes > m_nPageBytes ) {
			insertRun( nFirst, nPages );
		} else {
			// A cached page is committed, non-live, and invisible to coalescing.
			m_pFreeRuns[nFirst].nNext = m_nSinglePageHead;
			m_nSinglePageHead = nFirst;
			++m_nSinglePageCount;
		}
	} else {
		insertRun( nFirst, nPages );
	}
	--m_nAllocationCount;
	m_nAllocatedBytes -= static_cast<uint64_t>( nPages ) * m_nPageBytes;
	return true;
}

bool SIRPageRunAllocator::resizeInPlace( void *pMemory, uint64_t nBytes )
{
	const uint32_t nFirst = decodePage( pMemory );
	if ( nFirst == SIR_NONE || nBytes == 0 || nBytes > uint64_t( m_nPageCount - nFirst ) * m_nPageBytes ) {
		return false;
	}
	const uint32_t nOld = allocationPages( nFirst );
	if ( nOld == 0 ) {
		return false;
	}
	const uint32_t nNew = static_cast<uint32_t>( ( ( nBytes - 1 ) >> m_nPageShift ) + 1 );
	if ( nNew > nOld ) {
		flushSinglePages();
		const uint32_t nAfter = nFirst + nOld;
		const uint32_t nExtra = nNew - nOld;
		if ( nAfter >= m_nPageCount || m_pFreeRuns[nAfter].nPages < nExtra ) {
			return false;
		}
		if ( nFirst + nNew > m_nWarmPrefix && !m_pSegment->commit( uint64_t( nAfter ) * m_nPageBytes, uint64_t( nExtra ) * m_nPageBytes ) ) {
			return false;
		}
		const uint32_t nRemaining = m_pFreeRuns[nAfter].nPages - nExtra;
		unlinkRun( nAfter );
		if ( nRemaining != 0 ) {
			insertRun( nAfter + nExtra, nRemaining );
		}
		if ( nAfter <= m_nWarmPrefix && nFirst + nNew > m_nWarmPrefix ) {
			m_nWarmPrefix = nFirst + nNew;
		}
	} else if ( nNew < nOld ) {
		insertRun( nFirst + nNew, nOld - nNew );
	}
	m_pFreeRuns[nFirst].nPrevious = nNew;
	m_nAllocatedBytes = m_nAllocatedBytes - uint64_t( nOld ) * m_nPageBytes + uint64_t( nNew ) * m_nPageBytes;
	return true;
}

bool SIRPageRunAllocator::trimUnusedPages( void )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}
	flushSinglePages();
	m_nWarmPrefix = 0;
	constexpr uint32_t BATCH_SIZE = 32;
	SIRPageRange ranges[BATCH_SIZE];
	uint32_t nCount = 0;
	for ( uint32_t nBin = 0; nBin < RUN_BIN_COUNT; ++nBin ) {
		for ( uint32_t nRun = m_nFreeHeads[nBin]; nRun != SIR_NONE; nRun = m_pFreeRuns[nRun].nNext ) {
			ranges[nCount++] = { uint64_t( nRun ) * m_nPageBytes, uint64_t( m_pFreeRuns[nRun].nPages ) * m_nPageBytes };
			if ( nCount == BATCH_SIZE ) {
				if ( m_pSegment->decommitBatch( ranges, nCount ) != nCount ) {
					return false;
				}
				nCount = 0;
			}
		}
	}
	if ( nCount != 0 && m_pSegment->decommitBatch( ranges, nCount ) != nCount ) {
		return false;
	}
	return true;
}

uint64_t SIRPageRunAllocator::getAllocatedBytes( void ) const
{
	return m_nAllocatedBytes;
}

uint32_t SIRPageRunAllocator::getAllocationCount( void ) const
{
	return m_nAllocationCount;
}

bool SIRPageRunAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nAllocationCount != 0 || !trimUnusedPages() ) {
		return false;
	}
	if ( !m_pSegment->getManager()->releaseRecyclableMetadata(
			 m_pFreeRuns, getRequiredMetadataBytes( uint64_t( m_nPageCount ) * m_nPageBytes, m_nPageBytes ), m_pSegment->getDomain() ) ) {
		return false;
	}
	if ( m_bOwnsSegment && !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	this->~SIRPageRunAllocator();
	new ( this ) SIRPageRunAllocator();
	return true;
}
