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

#ifndef __SIR_FREELISTALLOCATOR_H__
#define __SIR_FREELISTALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Heaps/SIRHeapBlock.h>
#include <Core/Memory/Heaps/SIRExternalFreeHeaders.h>
#include <cstdint>

#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>

class SIRMemorySegment;

// Variable-size segregated free-list heap with in-band boundary tags.
// Segment payload backing grows as one contiguous page-aligned prefix.
class SIRFreeListAllocator
{
public:
	SIRFreeListAllocator( void );
	SIRFreeListAllocator( const SIRFreeListAllocator& ) = delete;
	SIRFreeListAllocator& operator=( const SIRFreeListAllocator& ) = delete;

	bool init( SIRMemorySegment *pSegment,
		uint32_t nCommitIncrementBytes = 65536,
		uint32_t nSmallReserveBytes = SIRSmallBlockHeap::AUTO_RESERVE,
		const SIRSmallBlockHeapConfig& config = {} );
	// Cold configuration only; never invalidates committed or live storage.
	bool releaseUnusedSmallReservation( void );
	void *alloc( uint32_t nBytes, uint32_t nAlignment = 16 );
	// Candidate limit, not an OS commitment/time guarantee. Retry alloc() for exhaustive recovery.
	void *allocBounded( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates );
	// Unlike allocBounded(), also limits deferred maintenance steps. OS calls remain cold operations.
	void *allocBudgeted( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates, uint32_t nMaximumMaintenanceSteps );
	uint32_t serviceDeferred( uint32_t nMaximumSteps );
	void drainDeferred( void );
	bool free( void *pMemory );
	// Preserve the address and existing payload; failure leaves the allocation live.
	bool resizeInPlace( void *pMemory, uint32_t nBytes );
	uint32_t getUsableSize( const void *pMemory ) const;
	// Optional cold configuration; external headers reclaim additional full pages.
	bool enableExternalFreeHeaders( void );
	bool trimUnusedPages( void );
	bool shutdown( void );

	uint32_t getAllocationCount( void ) const;
	uint32_t getCommittedBytes( void ) const;
	uint32_t getAllocatedBlockBytes( void ) const;

private:
	friend class SIRAllocationRouter;
	void *allocInternal( uint32_t nBytes, uint32_t nAlignment, uint32_t& rRemaining, uint32_t *pMaintenance = nullptr );
	friend class SIRGeneralHeap;
	friend class SIRBoundaryHeapOps;
	friend class SIRSharedHeapRegions;
	bool initForOwner( SIRMemorySegment *pSegment, const void *pParent );

	void removeSelectedFree( uint32_t nOffset, uint32_t nClass )
	{
		removeFreeAtClass( nOffset, nClass );
	}

	SIRHeapBlockDescriptor *block( uint32_t nOffset ) const;
	static constexpr uint32_t SIR_FREE_CLASSES = 64;

	static uint32_t classForSize( uint32_t nBytes );

	void insertFree( uint32_t nOffset );
	void removeFree( uint32_t nOffset );
	void removeFreeAtClass( uint32_t nOffset, uint32_t nClass );
	void updateNextPrev( uint32_t nOffset );
	void flushPending( void );
	bool grow( uint32_t nMinimumBytes, bool bAllowTransfer );
	bool requiredBytes( uint32_t nBytes, uint32_t nAlignment, uint32_t *pBytes ) const;
	uint32_t usedBytes( uint32_t nOffset, uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset ) const;
	void *allocateBlock( uint32_t nOffset, uint32_t nUsed, uint32_t nUserOffset, uint32_t nClass );

	SIRSmallBlockHeap m_SmallHeap;
	SIRExternalFreeHeaders<SIRHeapBlockDescriptor> m_ExternalHeaders;
	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	uint32_t m_nCommittedBytes;
	uint32_t m_nCapacityBytes;
	uint64_t m_nPageSize = 0;
	uint32_t m_nPageShift = 0;
	bool m_bAutoSmallReserve = false;
	bool m_bOwnsSegment = true;
	uint32_t m_nIncrementBytes;
	uint64_t m_nNonemptyClasses;
	uint32_t m_nFreeHeads[SIR_FREE_CLASSES];
	uint32_t m_nLastBlock;
	static constexpr uint32_t SIR_DEFERRED_COUNT = 256;
	uint32_t m_szDeferredOffsets[SIR_DEFERRED_COUNT]{};
	uint32_t m_nDeferredBytes = 0;
	uint32_t m_nDeferredServiceCursor = 0;
	uint32_t m_nDeferredCount = 0;
	uint32_t m_nAllocatedBlockBytes;
	uint32_t m_nAllocationCount;
	uint32_t m_nMissingPages = 0;
};

#endif // __SIR_FREELISTALLOCATOR_H__
