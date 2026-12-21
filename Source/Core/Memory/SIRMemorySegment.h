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

#ifndef __SIR_MEMORYSEGMENT_H__
#define __SIR_MEMORYSEGMENT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMD.h>
#include <atomic>
#include <Core/Base/SIRBitOps.h>


class SIRMemoryManager;

#include <Core/Memory/SIRMemoryManager.h>

// Page provider for one exclusive allocator owner. No object-size or free-list
// knowledge. A successful decommit invalidates ALL pointers in those pages.
class SIRMemorySegment
{
public:
	SIRMemorySegment( void );
	SIRMemorySegment( const SIRMemorySegment& ) = delete;
	SIRMemorySegment& operator=( const SIRMemorySegment& ) = delete;

	void *getBase( void ) const
	{
		return m_pBase;
	}

	SIRStringView getName( void ) const;
	uint64_t getPageSize( void ) const;

	uint64_t getReservedBytes( void ) const
	{
		return m_nReservedBytes;
	}

	uint64_t getCommittedBytes( void ) const;
	uint64_t getCommitLimitBytes( void ) const;

	uint64_t getPreferredPageBytes( void ) const noexcept
	{
		return m_nPreferredPageBytes;
	}

	bool hasHugePageAdvice( void ) const noexcept
	{
		return m_bHugePageAdvice;
	}

	// Reserve budget, not backing. Commit consumes credits; zero releases them.
	bool setCommitCredit( uint64_t nBytes );
	uint64_t getCommitCredit( void ) const;
	// Batch completion returns the number of successful prefix ranges.
	uint32_t commitBatch( const SIRPageRange *pRanges, uint32_t nCount );
	uint32_t decommitBatch( const SIRPageRange *pRanges, uint32_t nCount );
	SIRMemoryDomain getDomain( void ) const;

	// Offsets and sizes must be multiples of the OS page size.
	bool commit( uint64_t nOffset, uint64_t nBytes );
	// Exclusive segment owner; distinct segments may commit concurrently.
	// Budget is reserved before the OS call, then backing is published on success.
	// No concurrent same-segment use or manager shutdown by the caller.
	bool commitDisjoint( uint64_t nOffset, uint64_t nBytes );
	bool decommit( uint64_t nOffset, uint64_t nBytes );

	// Exclusive allocator owner only; no concurrent backing changes or retirement.
	bool isPageCommitted( uint64_t nPage ) const noexcept
	{
		return nPage < m_nPageCount && ( m_pCommittedBits[nPage >> 6] & ( 1ull << ( nPage & 63 ) ) ) != 0;
	}

	// Optional backing-density score for a request fitting inside one preferred
	// page group. Used only by owner-exclusive placement policies.
	uint64_t preferredPlacementScore( uint64_t nOffset, uint64_t nBytes ) const noexcept
	{
		if ( m_nPreferredPageBytes <= getPageSize() || nBytes > m_nPreferredPageBytes || nOffset >= m_nReservedBytes ) {
			return 0;
		}
		const uint64_t nGroupStart = nOffset & ~( m_nPreferredPageBytes - 1 );
		const uint64_t nGroupBytes = m_nPreferredPageBytes < m_nReservedBytes - nGroupStart ? m_nPreferredPageBytes : m_nReservedBytes - nGroupStart;
		if ( nBytes > nGroupBytes - ( nOffset - nGroupStart ) ) {
			return 0;
		}
		return countCommittedPages( nGroupStart / getPageSize(), nGroupBytes / getPageSize() );
	}

	// Same exclusive-owner contract as isPageCommitted. Count using the
	// backing bitmap, rather than touching every virtual page individually.
	uint64_t countCommittedPages( uint64_t nFirst, uint64_t nCount ) const noexcept
	{
		if ( nFirst >= m_nPageCount ) {
			return 0;
		}
		if ( nCount > m_nPageCount - nFirst ) {
			nCount = m_nPageCount - nFirst;
		}
		return countPageBits( m_pCommittedBits, nFirst, nCount );
	}

	// Allocation ownership is distinct from asynchronous retirement ownership.
	bool tryClaimAllocator( const void *pOwner ) noexcept
	{
		const void *pExpected = nullptr;
		return pOwner != nullptr && m_pManager != nullptr && m_pAllocatorOwner.compare_exchange_strong( pExpected, pOwner );
	}

	bool releaseAllocator( const void *pOwner ) noexcept
	{
		return pOwner != nullptr && m_pAllocatorOwner.compare_exchange_strong( pOwner, nullptr );
	}

	bool isAllocatorOwner( const void *pOwner ) const noexcept
	{
		return pOwner != nullptr && m_pAllocatorOwner.load() == pOwner;
	}

	// Exclusive owner registration is one-time; the caller guarantees all
	// allocations and borrowed/pinned references are released before retire.
	bool bindRetirementOwner( uint32_t nOwnerId, uint32_t nOwnerGeneration );
	bool retireIdleRange( uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration );
	bool cancelRetiredRange( uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration );

	SIRMemoryManager *getManager( void ) const
	{
		return m_pManager;
	}

private:
	friend class SIRMemoryManager;

	static uint32_t countWordBits( uint64_t nWord ) noexcept
	{
		return SIRBitOps::count( nWord );
	}

	// A zero remainder denotes an entire final word, not an empty word.
	static uint64_t endWordMask( uint64_t nEnd ) noexcept
	{
		return UINT64_MAX >> ( ( 0ull - nEnd ) & 63 );
	}

	static uint64_t countPageBits( const uint64_t *pBits, uint64_t nFirst, uint64_t nCount ) noexcept
	{
		if ( nCount == 0 ) {
			return 0;
		}
		const uint64_t nEnd = nFirst + nCount;
		const uint64_t iFirst = nFirst >> 6;
		const uint64_t iLast = ( nEnd - 1 ) >> 6;
		const uint64_t nFirstMask = UINT64_MAX << ( nFirst & 63 );
		const uint64_t nLastMask = endWordMask( nEnd );
		if ( iFirst == iLast ) {
			return countWordBits( pBits[iFirst] & nFirstMask & nLastMask );
		}
		uint64_t nTotal = countWordBits( pBits[iFirst] & nFirstMask );
		for ( uint64_t i = iFirst + 1; i < iLast; ) {
			const uint64_t nRemaining = iLast - i;
			const uint32_t nWords = static_cast<uint32_t>( nRemaining > UINT32_MAX ? UINT32_MAX : nRemaining );
			nTotal += SIRSIMD::getCountKernels( nWords ).countBits( pBits + i, nWords );
			i += nWords;
		}
		return nTotal + countWordBits( pBits[iLast] & nLastMask );
	}

	std::atomic<const void *> m_pAllocatorOwner{ nullptr };
	SIRMemoryManager *m_pManager;
	uint8_t *m_pBase;
	uint64_t *m_pCommittedBits;
	uint64_t *m_pPendingDecommitBits;
	uint32_t m_nRetirementOwnerId;
	uint32_t m_nRetirementOwnerGeneration;
	uint64_t m_nReservedBytes;
	uint64_t m_nCommittedBytes;
	uint64_t m_nCommitLimitBytes;
	uint64_t m_nPageCount;
	uint64_t m_nPreferredPageBytes = 0;
	uint64_t m_nCommitCredit = 0;
	bool m_bHugePageAdvice = false;
	bool m_bCommitInFlight = false;
	SIRMemoryDomain m_eDomain;
	char m_szName[32];
};

// Roll back a claim automatically when initialization fails.
class SIRSegmentOwnershipClaim
{
public:
	SIRSegmentOwnershipClaim( SIRMemorySegment *pSegment, const void *pOwner, const void *pParent = nullptr ) noexcept
		: m_pSegment( pParent == nullptr && pSegment != nullptr && pSegment->tryClaimAllocator( pOwner ) ? pSegment : nullptr ),
		  m_pOwner( pOwner ),
		  m_bValid( pParent != nullptr ? pSegment != nullptr && pSegment->isAllocatorOwner( pParent ) : m_pSegment != nullptr )
	{
	}
	SIRSegmentOwnershipClaim( const SIRSegmentOwnershipClaim& ) = delete;
	SIRSegmentOwnershipClaim& operator=( const SIRSegmentOwnershipClaim& ) = delete;
	~SIRSegmentOwnershipClaim( void )
	{
		if ( m_pSegment != nullptr ) {
			m_pSegment->releaseAllocator( m_pOwner );
		}
	}
	inline explicit operator bool( void ) const noexcept { return m_bValid; }
	inline void retain( void ) noexcept { m_pSegment = nullptr; }

private:
	SIRMemorySegment *m_pSegment;
	const void *m_pOwner;
	bool m_bValid;
};

#endif // __SIR_MEMORYSEGMENT_H__
