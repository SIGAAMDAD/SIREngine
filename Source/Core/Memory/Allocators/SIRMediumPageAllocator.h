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

#ifndef __SIR_MEDIUMPAGEALLOCATOR_H__
#define __SIR_MEDIUMPAGEALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
#include <Core/Memory/Heaps/SIRExternalFreeHeaders.h>
#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>
class SIRMemorySegment;

// Optional P11 medium-extent experiment. One exclusive segment, one owning
// thread; external metadata stays valid when fully empty pages are decommitted.
struct SIRMediumPageExtent
{
	uint32_t nMissingPages;
	uint32_t nReserved;
	uint32_t nLive;
	bool bCommitted;
};

struct SIRBlock
{
	uint32_t nPrevBytes;
	uint32_t nSizeFlags;
	uint32_t nNextFree;
	uint32_t nPrevFree;
};

class SIRMediumPageAllocator
{
public:
	SIRMediumPageAllocator( void );
	bool init( SIRMemorySegment *pSegment, uint32_t nExtentBytes );
	// The optional tail reservation must preserve whole medium extents.
	bool init( SIRMemorySegment *pSegment, uint32_t nExtentBytes, uint32_t nSmallReserveBytes, const SIRSmallBlockHeapConfig& config = {} );
	void *alloc( uint32_t nBytes, uint32_t nAlignment = 16 );
	// Candidate limit, not an OS commitment/time guarantee. Retry alloc() for exhaustive recovery.
	void *allocBounded( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates );
	// Bound candidate search and deferred-maintenance steps separately.
	void *allocBudgeted( uint32_t nBytes, uint32_t nAlignment, uint32_t nMaximumCandidates, uint32_t nMaximumMaintenanceSteps );
	uint32_t serviceDeferred( uint32_t nMaximumSteps );
	void drainDeferred( void );
	bool free( void *pMemory );
	uint32_t getUsableSize( const void *pMemory ) const;
	bool enableExternalFreeHeaders( void );
	uint64_t trimEmptyPages( uint32_t nMaximumWarmPages );
	bool shutdown( void );

private:
	void *allocInternal( uint32_t nBytes, uint32_t nAlignment, uint32_t& rRemaining, uint32_t *pMaintenance = nullptr );
	static constexpr uint32_t SIR_NONE = UINT32_MAX;
	static constexpr uint32_t SIR_FREE = 1;
	static constexpr uint32_t SIR_RESIZE_LIMIT = 4096;
	static constexpr uint32_t DEFERRED_COUNT = 128;
	static uint32_t blockBytes( const SIRBlock *pBlock );
	static bool isFree( const SIRBlock *pBlock );
	SIRBlock *block( uint32_t nExtent, uint32_t nOffset ) const;
	void insertFree( uint32_t nExtent, uint32_t nOffset );
	void removeFree( uint32_t nExtent, uint32_t nOffset );
	void removeFree( SIRBlock *pBlock );
	bool ensureExtent( uint32_t nExtent );
	uint32_t sizeBin( uint32_t nBytes ) const;
	uint32_t findBin( uint32_t nFirst ) const;
	uint32_t blockIndex( uint32_t nExtent, uint32_t nOffset ) const;
	SIRBlock *blockFromIndex( uint32_t nIndex ) const;
	void *tryAllocateBlock( uint32_t nIndex, uint32_t nBytes, uint32_t nAlignment );
	void *findFreeBlock( uint32_t nBytes, uint32_t nAlignment, uint32_t& rRemaining );
	bool resolve( const void *pMemory, uint32_t *pExtent, uint32_t *pOffset, uint32_t *pUsable ) const;
	SIRSmallBlockHeap m_SmallHeap;
	SIRExternalFreeHeaders<SIRBlock> m_ExternalHeaders;
	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	SIRMediumPageExtent *m_pExtents;

	struct SIRLiveGroup
	{
		uint64_t *pBits;
		uint32_t nExtents;
	};

	SIRLiveGroup *m_pLiveGroups;
	uint32_t m_nLiveGroupWords = 0;
	uint32_t m_nLiveGroupShift = 0;
	uint32_t m_nLiveGroupCount = 0;
	SIRLiveGroup& liveGroup( uint32_t nExtent ) const noexcept;
	uint64_t& liveWord( uint32_t nIndex ) const noexcept;
	bool releaseLiveGroup( SIRLiveGroup& rGroup );
	uint32_t *m_pBinHeads = nullptr;
	uint64_t *m_pBinBits = nullptr;
	uint64_t *m_pBinSummary = nullptr;
	uint32_t m_nBinCount = 0;
	uint32_t m_nExactBins = 0;
	uint32_t m_nSummaryWords = 0;
	uint32_t m_nBinWords = 0;
	uint32_t m_iUncommitted = 0;
	uint32_t m_nExtentBytes;
	uint32_t m_nExtentShift = 0;
	uint32_t m_nExtentCount;
	uint32_t m_nExtentCapacity = 0;
	bool m_bAutoSmallReserve = false;
	uint32_t m_nLive;
	uint32_t m_nPendingExtent = SIR_NONE;
	uint32_t m_nPendingOffset = 0;
	uint32_t m_Deferred[DEFERRED_COUNT];
	uint32_t m_nDeferredServiceCursor = 0;
	uint32_t m_nDeferred = 0;
	bool m_bPreviousFree = false;
	uint64_t m_nCapacity = 0;
	bool m_bSmallLane = false;
	uint64_t m_nPageBytes = 0;
	bool ensureBlockBacked( uint32_t nExtent, uint32_t nOffset, uint32_t nBytes );
	void flushPending( void );
	void flushDeferred( void );
	void coalesceFree( uint32_t nExtent, uint32_t nOffset );
	static uint32_t deferredClass( uint32_t nSize ) noexcept;
	bool resizePendingBlock( uint32_t nExtent, uint32_t nOffset, uint32_t nUsed );
};

#endif // __SIR_MEDIUMPAGEALLOCATOR_H__
