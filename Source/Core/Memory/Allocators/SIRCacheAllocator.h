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

#ifndef __SIR_CACHEALLOCATOR_H__
#define __SIR_CACHEALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRBuddyAllocator.h>
#include <cstdint>

class SIRMemorySegment;

struct SIRCacheHandle
{
	uint32_t nIndex;
	uint32_t nGeneration;
};

static_assert( sizeof( SIRCacheHandle ) == 8, "8-byte cache handle" );

struct SIRCachePressureResult
{
	uint64_t nFreedBlockBytes;
	uint64_t nReclaimedPagesBytes;
	uint32_t nEvicted;
};

// Evictable raw-byte cache with a concrete buddy backing allocator.
// CLOCK eviction never releases pinned entries. All operations single-owner.
struct SIRCacheDesc
{
	union
	{
		uint32_t nOffset;
		uint32_t nNextFree; // Dead entries reuse their offset.
	};

	uint32_t nGeneration;
	uint32_t nPinCount;
	uint32_t nFlags;
};

class SIRCacheAllocator
{
public:
	SIRCacheAllocator( void );
	SIRCacheAllocator( const SIRCacheAllocator& ) = delete;
	SIRCacheAllocator& operator=( const SIRCacheAllocator& ) = delete;

	static uint64_t getRequiredMetadataBytes( uint64_t nSegmentBytes, uint64_t nMinimumBlockBytes, uint32_t nMaxEntries );
	bool init( SIRMemorySegment *pSegment, uint32_t nMaxEntries, uint64_t nMinimumBlockBytes = 0 );
	void *alloc( uint32_t nBytes, uint32_t nAlignment, SIRCacheHandle *pHandle );
	void *resolve( SIRCacheHandle handle );
	uint64_t getUsableSize( SIRCacheHandle handle );
	uint32_t resolveMany( const SIRCacheHandle *pHandles, void **ppMemory, uint32_t nCount );
	void *pin( SIRCacheHandle handle );
	bool touch( SIRCacheHandle handle );
	bool unpin( SIRCacheHandle handle );
	bool release( SIRCacheHandle handle );
	bool evictOne( void );
	bool evictBounded( uint32_t nMaximumCandidates );
	uint64_t evictUntilFree( uint64_t nBytes );
	bool trimUnusedPages( void );
	SIRCachePressureResult reclaimCold( uint64_t nTargetCommittedBytes, uint32_t nMaximumVictims );
	bool shutdown( void );
	uint32_t getLiveCount( void ) const;
	uint64_t getEvictedCount( void ) const;

private:
	// Resolve and touch use only the 16-byte hot record. The reverse
	// CLOCK position is stored separately for pinning and eviction.
	static_assert( sizeof( SIRCacheDesc ) == 16, "16-byte hot cache descriptor" );

	static constexpr uint32_t SIR_CACHE_LIVE = 1;
	static constexpr uint32_t SIR_CACHE_REFERENCED = 2;
	static constexpr uint32_t SIR_CACHE_NONE = std::numeric_limits<uint32_t>::max();

	SIRCacheDesc *validate( SIRCacheHandle handle );
	bool evictIndex( uint32_t nIndex, bool bEvicted );
	void swapActive( uint32_t iFirst, uint32_t iSecond ) noexcept;
	void normalizeClock( void ) noexcept;
	void *allocateWithEviction( uint32_t nBytes, bool bNeedsIndex );
	bool acquireIndex( uint32_t *pIndex );
	void returnIndex( uint32_t nIndex );
	uint8_t *entryAddress( const SIRCacheDesc& desc ) const;

	SIRBuddyAllocator m_Buddy;
	SIRMemorySegment *m_pSegment;
	SIRCacheDesc *m_pEntries;
	uint32_t *m_pActiveIndices;
	uint32_t *m_pActiveSlots = nullptr;
	uint8_t *m_pBase;
	uint32_t m_nEntryCount;
	uint32_t m_nGenerationSeed = 1;
	uint32_t m_nPageSize;
	uint32_t m_nFreshIndex;
	uint32_t m_nFreeHead;
	uint32_t m_nClockHand;
	uint32_t m_nLiveCount;
	uint32_t m_nEvictableCount = 0;
	uint64_t m_nEvicted;
};

#endif // __SIR_CACHEALLOCATOR_H__
