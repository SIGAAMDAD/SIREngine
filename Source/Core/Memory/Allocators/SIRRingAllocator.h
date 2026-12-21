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

#ifndef __SIR_RINGALLOCATOR_H__
#define __SIR_RINGALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
#include <Core/Base/SIRArithmeticOps.h>

class SIRMemorySegment;

// Fifo circular allocator with monotonic retirement sequences.
// Payload pages commit on demand as a monotonic prefix; precommit() warms all pages.
struct SIRRingEntry
{
	uint64_t nEnd; // Sequence derives from the Fifo's head and count.
};

struct SIRRingAllocationSpans
{
	void *pFirst;
	void *pSecond;
	uint32_t nFirstBytes;
	uint32_t nSecondBytes;
};

class SIRRingAllocator
{
public:
	SIRRingAllocator( void );
	SIRRingAllocator( const SIRRingAllocator& ) = delete;
	SIRRingAllocator& operator=( const SIRRingAllocator& ) = delete;

	static uint64_t getRequiredMetadataBytes( uint32_t nMaxAllocations );
	bool init( SIRMemorySegment *pSegment, uint32_t nMaxAllocations );
	bool precommit( void );
	void *alloc( uint32_t nBytes, uint32_t nAlignment, uint64_t *pSequence );
	// The spans share one FIFO retirement sequence; the second may be empty.
	bool allocSplit( uint32_t nBytes, uint32_t nAlignment, SIRRingAllocationSpans *pSpans, uint64_t *pSequence );

	template <uint32_t Bytes, uint32_t A = 16>
	void *allocCommittedGroup( uint64_t *pSequence ) noexcept
	{
		static_assert( Bytes > 0 );
		static_assert( A > 0 && ( A & ( A - 1 ) ) == 0 );
		return allocInternal<false>( Bytes, A, pSequence );
	}

	bool retireThrough( uint64_t nSequence );
	bool trimIfEmpty( void );
	bool shutdown( void );

	uint64_t getFreeBytes( void ) const;
	uint64_t getLastSequence( void ) const;
	uint32_t getOutstandingCount( void ) const;

private:
	SIRMemorySegment *m_pSegment;
	SIRRingEntry *m_pEntries;
	uint8_t *m_pBase;
	uint64_t m_nCapacity;
	uint64_t m_nPageBytes = 0;
	uint64_t m_nHead;
	uint64_t m_nTail;
	uint64_t m_nNextSequence;
	uint64_t m_nRetiredSequence;
	uint64_t m_nCapacityMask;
	uint64_t m_nCommittedPrefixBytes;
	uint32_t m_nEntryCapacity;
	uint32_t m_nEntryHead;
	uint32_t m_nEntryTail;
	uint32_t m_nCount;
	template <bool Grow>
	void *allocInternal( uint32_t nBytes, uint32_t nAlignment, uint64_t *pSequence );
	bool commitThrough( uint64_t nEnd );
	uint64_t wrapOffset( uint64_t nOffset ) const;
};

inline uint64_t SIRRingAllocator::wrapOffset( uint64_t nOffset ) const
{
	if ( m_nCapacityMask != 0 ) {
		return nOffset & m_nCapacityMask;
	}
	return nOffset % m_nCapacity;
}

inline void *SIRRingAllocator::alloc( uint32_t nBytes, uint32_t nAlignment, uint64_t *pSequence )
{
	return allocInternal<true>( nBytes, nAlignment, pSequence );
}

template <bool Grow>
inline void *SIRRingAllocator::allocInternal( uint32_t nBytes, uint32_t nAlignment, uint64_t *pSequence )
{
	if ( m_pSegment == nullptr || nBytes == 0 || pSequence == nullptr || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > m_nPageBytes ||
		 nBytes > m_nCapacity || m_nCount == m_nEntryCapacity || m_nNextSequence == UINT64_MAX ) {
		return nullptr;
	}
	// Segment bases are page aligned; requested alignment is at most a page.
	const uint64_t nOffset = wrapOffset( m_nHead );
	const uint64_t nAlignedOffset = SIR_ALIGN_UP( nOffset, nAlignment );
	const bool bFits = nAlignedOffset <= m_nCapacity && nBytes <= m_nCapacity - nAlignedOffset;
	const uint64_t nPadding = bFits ? nAlignedOffset - nOffset : m_nCapacity - nOffset;
	if ( m_nHead > UINT64_MAX - nPadding || m_nHead + nPadding > UINT64_MAX - nBytes ) {
		return nullptr;
	}
	const uint64_t nStart = m_nHead + nPadding;
	const uint64_t nEnd = nStart + nBytes;
	if ( nEnd - m_nTail > m_nCapacity ) {
		return nullptr;
	}
	const uint64_t nPhysicalStart = bFits ? nAlignedOffset : 0;
	const uint64_t nPhysicalEnd = nPhysicalStart + nBytes;
	if ( nPhysicalEnd > m_nCommittedPrefixBytes ) {
		if constexpr ( !Grow ) {
			return nullptr;
		} else if ( !commitThrough( nPhysicalEnd ) ) {
			return nullptr;
		}
	}
	m_pEntries[m_nEntryTail].nEnd = nEnd;
	if ( ++m_nEntryTail == m_nEntryCapacity ) {
		m_nEntryTail = 0;
	}
	++m_nCount;
	m_nHead = nEnd;
	*pSequence = m_nNextSequence++;
	return m_pBase + nPhysicalStart;
}

inline bool SIRRingAllocator::retireThrough( uint64_t nSequence )
{
	if ( m_pSegment == nullptr || nSequence < m_nRetiredSequence || nSequence >= m_nNextSequence ) {
		return false;
	}
	// Outstanding sequences are contiguous, so one descriptor load retires
	// an entire completed batch instead of traversing every retired entry.
	if ( m_nCount != 0 ) {
		const uint64_t nOldest = m_nNextSequence - m_nCount;
		if ( nSequence >= nOldest ) {
			const uint32_t nToRetire = static_cast<uint32_t>( nSequence - nOldest + 1 );
			const uint64_t nLastUnwrapped = static_cast<uint64_t>( m_nEntryHead ) + nToRetire - 1;
			const uint32_t nLast = ( static_cast<uint32_t>( nLastUnwrapped >= m_nEntryCapacity ? nLastUnwrapped - m_nEntryCapacity : nLastUnwrapped ) );
			m_nTail = m_pEntries[nLast].nEnd;
			m_nEntryHead = nLast + 1 == m_nEntryCapacity ? 0 : nLast + 1;
			m_nCount -= nToRetire;
		}
	}
	m_nRetiredSequence = nSequence;
	if ( m_nCount == 0 ) {
		m_nHead = 0;
		m_nTail = 0;
	}
	return true;
}

#endif // __SIR_RINGALLOCATOR_H__
