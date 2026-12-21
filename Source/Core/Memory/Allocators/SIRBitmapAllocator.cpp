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

#include <Core/Base/SIRBitOps.h>
#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <Core/Memory/Allocators/SIRBitmapAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>

#include <Core/Base/SIRArithmeticOps.h>

SIRBitmapAllocator::SIRBitmapAllocator( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_pLevels{},
	  m_nLevelWords{},
	  m_nCommittedBytes( 0 ),
	  m_nCommitIncrementBytes( 0 ),
	  m_nLevels( 0 ),
	  m_nStride( 0 ),
	  m_nCapacitySlots( 0 ),
	  m_nActiveSlots( 0 ),
	  m_nFreeSlots( 0 ),
	  m_nLiveSlots( 0 ),
	  m_nHotWord( UINT32_MAX )
{
}

uint64_t SIRBitmapAllocator::getRequiredMetadataBytes( uint64_t nSegmentBytes, uint32_t nObjectBytes, uint32_t nAlignment )
{
	if ( nObjectBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > 65536 ) {
		return 0;
	}
	uint64_t nStride = 0;
	const uint64_t nMinimum = nObjectBytes > nAlignment ? nObjectBytes : nAlignment;
	if ( !SIRArithmeticOps::alignAddress( nMinimum, nAlignment, &nStride ) ) {
		return 0;
	}
	if ( nStride == 0 ) {
		return 0;
	}
	uint64_t nSlots = nSegmentBytes / nStride;
	if ( nSlots == 0 || nSlots > UINT32_MAX ) {
		return 0;
	}
	uint64_t nBytes = 0;
	do {
		nSlots = SIR_ROUND_UP_MULTIPLE( nSlots, 64ull ) / 64;
		nBytes += nSlots * sizeof( uint64_t );
	} while ( nSlots > 1 );
	return SIR_ALIGN_UP( nBytes, SIRVirtualMemory::getPageSize() );
}

bool SIRBitmapAllocator::init( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment, uint64_t nCommitIncrementBytes )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || nObjectBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > pSegment->getPageSize() ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}
	uint64_t nStride = 0;
	if ( !SIRArithmeticOps::alignAddress( nObjectBytes > nAlignment ? nObjectBytes : nAlignment, nAlignment, &nStride ) ) {
		return false;
	}
	if ( nStride > UINT32_MAX ) {
		return false;
	}
	const uint64_t nSlots = pSegment->getReservedBytes() / nStride;
	if ( nSlots == 0 || nSlots > UINT32_MAX ) {
		return false;
	}
	const uint64_t nPage = pSegment->getPageSize();
	const uint64_t nIncrement = nCommitIncrementBytes != 0 ? nCommitIncrementBytes : nPage;
	uint64_t nRoundedIncrement = 0;
	if ( !SIRArithmeticOps::roundUpMultiple( nIncrement, nPage, &nRoundedIncrement ) ) {
		return false;
	}
	uint32_t nCount = 0;
	uint64_t nWords = SIR_ROUND_UP_MULTIPLE( nSlots, 64ull ) / 64;
	uint64_t nWordCounts[SIR_BITMAP_LEVELS];
	memset( nWordCounts, 0, sizeof( nWordCounts ) );
	do {
		if ( nCount == SIR_BITMAP_LEVELS || nWords > UINT32_MAX ) {
			return false;
		}
		nWordCounts[nCount++] = nWords;
		nWords = SIR_ROUND_UP_MULTIPLE( nWords, 64ull ) / 64;
	} while ( nWords != 1 || nWordCounts[nCount - 1] != 1 );

	SIRMemoryManager *pManager = pSegment->getManager();
	if ( pManager == nullptr ) {
		return false;
	}
	uint64_t nWordsTotal = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		nWordsTotal += nWordCounts[i];
	}
	uint64_t *pStorage = static_cast<uint64_t *>( pManager->allocateRecyclableMetadata( nWordsTotal * sizeof( uint64_t ), pSegment->getDomain() ) );
	if ( pStorage == nullptr ) {
		return false;
	}
	m_pSegment = pSegment;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	for ( uint32_t i = 0; i < nCount; ++i ) {
		m_pLevels[i] = pStorage;
		pStorage += nWordCounts[i];
		m_nLevelWords[i] = static_cast<uint32_t>( nWordCounts[i] );
	}
	m_nLevels = nCount;
	m_nStride = static_cast<uint32_t>( nStride );
	m_nStrideShift = SIR_IS_POWER_OF_TWO( nStride ) ? SIRBitOps::firstBit( nStride ) : 0;
	m_nCapacitySlots = static_cast<uint32_t>( nSlots );
	m_nCommitIncrementBytes = nRoundedIncrement;
	claim.retain();
	return true;
}

void SIRBitmapAllocator::updateWordSummary( uint32_t nWordIndex, bool bAvailable )
{
	uint32_t nIndex = nWordIndex;
	for ( uint32_t i = 1; i < m_nLevels; ++i ) {
		uint64_t& nWord = m_pLevels[i][nIndex >> 6];
		const bool bWasEmpty = nWord == 0;
		const uint64_t nMask = SIRFixedSlotStorage::bitMask( nIndex );
		if ( bAvailable ) {
			nWord |= nMask;
		} else {
			nWord &= ~nMask;
		}
		if ( bWasEmpty == ( nWord == 0 ) ) {
			break;
		}
		nIndex >>= 6;
	}
}

void SIRBitmapAllocator::changeFreeRange( uint32_t nBegin, uint32_t nEnd, bool bSetFree )
{
	uint64_t nStart = nBegin;
	while ( nStart < nEnd ) {
		const uint32_t nWordIndex = static_cast<uint32_t>( nStart >> 6 );
		const uint32_t nBit = static_cast<uint32_t>( nStart & 63 );
		const uint32_t nCount = static_cast<uint32_t>( ( nEnd - nStart ) < ( 64 - nBit ) ? ( nEnd - nStart ) : ( 64 - nBit ) );
		const uint64_t nMask = ( nCount == 64 ? UINT64_MAX : ( ( 1ull << nCount ) - 1 ) ) << nBit;
		uint64_t& nWord = m_pLevels[0][nWordIndex];
		const bool bWasEmpty = nWord == 0;

		if ( bSetFree ) {
			nWord |= nMask;
		} else {
			nWord &= ~nMask;
		}
		if ( bWasEmpty != ( nWord == 0 ) ) {
			updateWordSummary( nWordIndex, nWord != 0 );
		}
		nStart += nCount;
	}
}

bool SIRBitmapAllocator::grow( uint32_t nMinimumSlots )
{
	if ( m_pSegment == nullptr || nMinimumSlots > m_nCapacitySlots ) {
		return false;
	}
	const uint64_t nTargetBytes = static_cast<uint64_t>( nMinimumSlots ) * m_nStride;
	uint64_t nCommitEnd = 0;
	if ( !SIRFixedSlotStorage::commitmentTarget(
			 nTargetBytes, m_nCommitIncrementBytes, m_pSegment->getReservedBytes(), m_pSegment->getPageSize(), nCommitEnd ) ) {
		return false;
	}

	if ( nCommitEnd <= m_nCommittedBytes ) {
		return true;
	}
	if ( !m_pSegment->commit( m_nCommittedBytes, nCommitEnd - m_nCommittedBytes ) ) {
		return false;
	}
	uint64_t nActivated = nCommitEnd / m_nStride;
	if ( nActivated > m_nCapacitySlots ) {
		nActivated = m_nCapacitySlots;
	}
	const uint32_t nOldActive = m_nActiveSlots;
	changeFreeRange( nOldActive, static_cast<uint32_t>( nActivated ), true );
	if ( m_nHotWord == UINT32_MAX ) {
		m_nHotWord = nOldActive >> 6;
	}
	m_nFreeSlots += static_cast<uint32_t>( nActivated ) - nOldActive;
	m_nActiveSlots = static_cast<uint32_t>( nActivated );
	m_nCommittedBytes = nCommitEnd;
	return true;
}

bool SIRBitmapAllocator::precommitSlots( uint32_t nSlots )
{
	return nSlots <= m_nActiveSlots || grow( nSlots );
}

void *SIRBitmapAllocator::alloc( void )
{
	if ( m_pSegment == nullptr ) {
		return nullptr;
	}
	if ( m_nFreeSlots == 0 && ( m_nActiveSlots == m_nCapacitySlots || !grow( m_nActiveSlots + 1 ) ) ) {
		return nullptr;
	}
	uint32_t nWordIndex = m_nHotWord;
	uint64_t nWord = nWordIndex != UINT32_MAX ? m_pLevels[0][nWordIndex] : 0;
	if ( nWord == 0 ) {
		uint32_t nIndex = 0;
		for ( uint32_t i = m_nLevels; i > 0; --i ) {
			const uint64_t nCandidates = m_pLevels[i - 1][nIndex];
			if ( nCandidates == 0 ) {
				return nullptr;
			}
			nIndex = nIndex * 64 + SIRBitOps::firstBit( nCandidates );
		}
		nWordIndex = nIndex >> 6;
		nWord = m_pLevels[0][nWordIndex];
	}
	const uint32_t nIndex = nWordIndex * 64 + SIRBitOps::firstBit( nWord );
	if ( nIndex >= m_nActiveSlots ) {
		return nullptr;
	}
	const uint64_t nFreeWord = nWord & ( nWord - 1 );
	m_pLevels[0][nWordIndex] = nFreeWord;
	if ( nFreeWord == 0 ) {
		updateWordSummary( nWordIndex, false );
		m_nHotWord = UINT32_MAX;
	} else {
		m_nHotWord = nWordIndex;
	}
	--m_nFreeSlots;
	++m_nLiveSlots;
	return SIRFixedSlotStorage::address( m_pBase, nIndex, m_nStride );
}

uint32_t SIRBitmapAllocator::allocMany( void **ppOutput, uint32_t nCount )
{
	if ( m_pSegment == nullptr || ppOutput == nullptr ) {
		return 0;
	}
	uint32_t nDone = 0;
	while ( nDone < nCount ) {
		if ( m_nFreeSlots == 0 ) {
			if ( m_nActiveSlots == m_nCapacitySlots ) {
				break;
			}
			const uint32_t nRemaining = m_nCapacitySlots - m_nActiveSlots;
			const uint32_t nWant = nCount - nDone < nRemaining ? nCount - nDone : nRemaining;
			if ( !grow( m_nActiveSlots + nWant ) && !grow( m_nActiveSlots + 1 ) ) {
				break;
			}
		}
		uint32_t nWordIndex = m_nHotWord;
		uint64_t nWord = nWordIndex != UINT32_MAX ? m_pLevels[0][nWordIndex] : 0;
		if ( nWord == 0 ) {
			uint32_t nIndex = 0;
			for ( uint32_t i = m_nLevels; i > 0; --i ) {
				const uint64_t nCandidates = m_pLevels[i - 1][nIndex];
				if ( nCandidates == 0 ) {
					return nDone;
				}
				nIndex = nIndex * 64 + SIRBitOps::firstBit( nCandidates );
			}
			nWordIndex = nIndex >> 6;
			nWord = m_pLevels[0][nWordIndex];
		}
		const uint32_t nBefore = nDone;
		if ( nWord == UINT64_MAX && nCount - nDone >= 64 ) {
			uint8_t *pFirst = SIRFixedSlotStorage::address( m_pBase, nWordIndex * 64, m_nStride );
			const size_t nStride = m_nStride;
			for ( uint32_t i = 0; i < 64; ++i ) {
				ppOutput[nDone + i] = pFirst + i * nStride;
			}
			nDone += 64;
			nWord = 0;
		} else {
			while ( nWord != 0 && nDone < nCount ) {
				const uint32_t nIndex = nWordIndex * 64 + SIRBitOps::firstBit( nWord );
				ppOutput[nDone++] = SIRFixedSlotStorage::address( m_pBase, nIndex, m_nStride );
				nWord &= nWord - 1;
			}
		}
		m_pLevels[0][nWordIndex] = nWord;
		if ( nWord == 0 ) {
			updateWordSummary( nWordIndex, false );
			m_nHotWord = UINT32_MAX;
		} else {
			m_nHotWord = nWordIndex;
		}
		m_nFreeSlots -= nDone - nBefore;
		m_nLiveSlots += nDone - nBefore;
	}
	return nDone;
}

uint32_t SIRBitmapAllocator::freeMany( void *const *ppMemory, uint32_t nCount )
{
	if ( ppMemory == nullptr || m_pSegment == nullptr || m_nLiveSlots == 0 ) {
		return 0;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	uint32_t nDone = 0;
	uint32_t iWord = UINT32_MAX;
	uint64_t nOriginal = 0;
	uint64_t nWord = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uintptr_t nPtr = reinterpret_cast<uintptr_t>( ppMemory[i] );
		if ( nPtr < nBase || ppMemory[i] == nullptr ) {
			continue;
		}
		const uint64_t nDelta = nPtr - nBase;
		const uint64_t nSlot = SIRFixedSlotStorage::index( nDelta, m_nStride, m_nStrideShift );
		if ( nSlot >= m_nActiveSlots || nSlot * m_nStride != nDelta ) {
			continue;
		}
		const uint32_t iNext = static_cast<uint32_t>( nSlot >> 6 );
		if ( iNext != iWord ) {
			if ( iWord != UINT32_MAX && nWord != nOriginal ) {
				m_pLevels[0][iWord] = nWord;
				if ( nOriginal == 0 ) {
					updateWordSummary( iWord, true );
				}
			}
			iWord = iNext;
			nOriginal = m_pLevels[0][iWord];
			nWord = nOriginal;
		}
		const uint64_t nMask = SIRFixedSlotStorage::bitMask( nSlot );
		if ( ( nWord & nMask ) == 0 ) {
			nWord |= nMask;
			++nDone;
			m_nHotWord = iWord;
		}
	}
	if ( iWord != UINT32_MAX && nWord != nOriginal ) {
		m_pLevels[0][iWord] = nWord;
		if ( nOriginal == 0 ) {
			updateWordSummary( iWord, true );
		}
	}
	m_nFreeSlots += nDone;
	m_nLiveSlots -= nDone;
	return nDone;
}

bool SIRBitmapAllocator::free( void *pMemory )
{
	if ( m_pSegment == nullptr || pMemory == nullptr || m_nLiveSlots == 0 ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	const uintptr_t nPtr = reinterpret_cast<uintptr_t>( pMemory );
	if ( nPtr < nBase ) {
		return false;
	}
	const uint64_t nDelta = nPtr - nBase;
	const uint64_t nSlot = SIRFixedSlotStorage::index( nDelta, m_nStride, m_nStrideShift );
	if ( nSlot >= m_nActiveSlots || nSlot * m_nStride != nDelta ) {
		return false;
	}
	const uint32_t nIndex = static_cast<uint32_t>( nSlot );
	const uint32_t nWordIndex = nIndex >> 6;
	const uint64_t nMask = SIRFixedSlotStorage::bitMask( nIndex );
	uint64_t& nWord = m_pLevels[0][nWordIndex];
	const uint64_t nOld = nWord;
	if ( ( nOld & nMask ) != 0 ) {
		return false;
	}
	nWord = nOld | nMask;
	if ( nOld == 0 ) {
		updateWordSummary( nWordIndex, true );
	}
	m_nHotWord = nWordIndex;
	++m_nFreeSlots;
	--m_nLiveSlots;
	return true;
}

bool SIRBitmapAllocator::trimUnusedPages( void )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}
	// Find the last live slot a word at a time instead of testing slots.
	uint32_t nRequired = 0;
	for ( uint32_t i = m_nLiveSlots == 0 ? 0 : ( m_nActiveSlots + 63ull ) / 64; i > 0; --i ) {
		const uint32_t nWordIndex = i - 1;
		const uint32_t nValid = nWordIndex == ( m_nActiveSlots - 1 ) / 64 ? ( ( m_nActiveSlots - 1 ) & 63 ) + 1 : 64;
		const uint64_t nMask = nValid == 64 ? UINT64_MAX : ( 1ull << nValid ) - 1;
		const uint64_t nUsed = ~m_pLevels[0][nWordIndex] & nMask;
		if ( nUsed != 0 ) {
			nRequired = nWordIndex * 64 + SIRBitOps::lastBit( nUsed ) + 1;
			break;
		}
	}
	uint64_t nEnd = 0;
	if ( !SIRArithmeticOps::alignAddress( static_cast<uint64_t>( nRequired ) * m_nStride, m_pSegment->getPageSize(), &nEnd ) ) {
		return false;
	}
	if ( nEnd == m_nCommittedBytes ) {
		return true;
	}
	if ( !m_pSegment->decommit( nEnd, m_nCommittedBytes - nEnd ) ) {
		return false;
	}
	uint64_t nNewActive = nEnd / m_nStride;
	if ( nNewActive > m_nCapacitySlots ) {
		nNewActive = m_nCapacitySlots;
	}
	changeFreeRange( static_cast<uint32_t>( nNewActive ), m_nActiveSlots, false );
	m_nFreeSlots -= m_nActiveSlots - static_cast<uint32_t>( nNewActive );
	m_nActiveSlots = static_cast<uint32_t>( nNewActive );
	if ( m_nHotWord != UINT32_MAX && ( m_nHotWord >= ( m_nActiveSlots + 63ull ) / 64 || m_pLevels[0][m_nHotWord] == 0 ) ) {
		m_nHotWord = UINT32_MAX;
	}
	m_nCommittedBytes = nEnd;
	return true;
}

bool SIRBitmapAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nLiveSlots != 0 ) {
		return false;
	}
	if ( m_nCommittedBytes != 0 && !m_pSegment->decommit( 0, m_nCommittedBytes ) ) {
		return false;
	}
	uint64_t nWordsTotal = 0;
	for ( uint32_t i = 0; i < m_nLevels; ++i ) {
		nWordsTotal += m_nLevelWords[i];
	}
	if ( !m_pSegment->getManager()->releaseRecyclableMetadata( m_pLevels[0], nWordsTotal * sizeof( uint64_t ), m_pSegment->getDomain() ) ) {
		return false;
	}
	std::memset( m_pLevels, 0, sizeof( m_pLevels ) );
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_pBase = nullptr;
	m_nCommittedBytes = 0;
	m_nActiveSlots = 0;
	m_nLiveSlots = 0;
	m_nFreeSlots = 0;
	m_nHotWord = UINT32_MAX;
	return true;
}

uint32_t SIRBitmapAllocator::getCapacitySlots( void ) const
{
	return m_nCapacitySlots;
}

uint32_t SIRBitmapAllocator::getActiveSlots( void ) const
{
	return m_nActiveSlots;
}

uint32_t SIRBitmapAllocator::getLiveSlots( void ) const
{
	return m_nLiveSlots;
}

uint32_t SIRBitmapAllocator::getSlotStride( void ) const
{
	return m_nStride;
}
