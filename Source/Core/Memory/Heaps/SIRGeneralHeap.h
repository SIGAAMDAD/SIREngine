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

#ifndef __SIR_GENERALHEAP_H__
#define __SIR_GENERALHEAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Memory/SIRMemoryManager.h>

class SIRCompactBucketAllocator;
class SIRFreeListAllocator;
class SIRTLSFAllocator;
class SIRBuddyAllocator;
class SIRPageRunAllocator;
class SIRMemorySegment;
class SIRSharedHeapRegions;

// All backends own disjoint, permanently assigned manager segments. Only the
// compact bucket path has worker-local state; medium and large heaps are
// serialized at this facade, never called concurrently without their mutex.
struct SIRGeneralHeapConfig
{
	SIRCompactBucketAllocator *pSmall;
	SIRFreeListAllocator *pFreeList;
	SIRTLSFAllocator *pTLSF;
	SIRBuddyAllocator *pLarge;
	SIRMemorySegment *pSmallSegment;
	SIRMemorySegment *pMediumSegment;
	SIRMemorySegment *pLargeSegment;
	uint32_t nSmallMaximumBytes = 2048;
	uint32_t nLargeMinimumBytes = 4096;
	bool bUseTLSF;
	SIRPageRunAllocator *pPageRuns = nullptr;
	bool bUsePageRuns = false;
	// Preserve the medium small-object lane for exhausted or unavailable worker seats.
	bool bRetainMediumSmallReserve = true;
	// Optional separately initialized variable-size arena for known long lifetimes.
	SIRMemorySegment *pPersistentSegment = nullptr;
	SIRFreeListAllocator *pPersistentFreeList = nullptr;
	SIRTLSFAllocator *pPersistentTLSF = nullptr;
	// Ordinary allocations may borrow the other variable/page backend on exhaustion.
	bool bAllowCapacityBorrowing = true;
	// Optional shared medium/large regions. Both fixed variable backends may
	// be omitted when this is configured; the small bucket stays exclusive.
	SIRSharedHeapRegions *pSharedRegions = nullptr;
};
enum class SIRHeapRoute : uint32_t
{
	HeapNone,
	HeapSmall,
	HeapMedium,
	HeapLarge,
	HeapPersistent,
	HeapShared
};

class SIRGeneralHeap
{
public:
	SIRGeneralHeap( void );
	SIRGeneralHeap( const SIRGeneralHeap& ) = delete;
	SIRGeneralHeap& operator=( const SIRGeneralHeap& ) = delete;

	bool init( const SIRGeneralHeapConfig& config );
	bool isConfiguredForDomain( SIRMemoryDomain eDomain ) const noexcept;
	const SIRMemorySegment *getBudgetSegment( void ) const noexcept;
	// Worker entry/exit can be explicitly tied to the engine worker lifecycle.
	bool attachThread( void );
	bool detachThread( void );
	void *alloc( size_t nBytes );
	void *allocAligned( size_t nBytes, size_t nAlignment );
	uint32_t allocMany( void **ppMemory, uint32_t nCount, size_t nBytes, size_t nAlignment = 16 );
	uint32_t freeMany( void *const *ppMemory, uint32_t nCount );
	void *allocPersistent( size_t nBytes, size_t nAlignment = 16 );
	void *allocZeroed( size_t nCount, size_t nBytes );
	void *realloc( void *pMemory, size_t nNewBytes );
	void *reallocAligned( void *pMemory, size_t nNewBytes, size_t nAlignment );
	void free( void *pMemory );
	bool tryFree( void *pMemory );
	size_t getUsableSize( const void *pMemory ) const;
	bool owns( const void *pMemory ) const;
	uint32_t drainRemote( void );
	uint32_t serviceThread( uint32_t nMaximum = 128 );
	bool shutdown( void );

private:
	SIRHeapRoute routePointer( const void *pMemory ) const;
	void *allocRaw( size_t nBytes, size_t nAlignment );
	void *allocMedium( size_t nBytes, size_t nAlignment );
	void *allocLarge( size_t nBytes, size_t nAlignment );
	void buildRoutes( void );
	const SIRMemorySegment *segmentForRoute( uint32_t iRoute ) const noexcept;
	bool routeContains( uint32_t iRoute, uintptr_t nPointer ) const noexcept;

	struct SIRRouteRange
	{
		uintptr_t nBase;
		uint64_t nBytes;
	};

	static bool overlap( const SIRMemorySegment *pA, const SIRMemorySegment *pB );

	SIRGeneralHeapConfig m_Config;
	SIRRouteRange m_SmallRange{};
	uintptr_t m_nRouteBase = 0;
	uint64_t m_nRouteSpan = 0;
	uint32_t m_nRouteShift = 0;
	uint8_t m_RouteTable[256]{};
	uint32_t m_nSmallAlignment = 0;
	mutable SIRMutex m_MediumMutex;
	mutable SIRMutex m_LargeMutex;
	mutable SIRMutex m_PersistentMutex;
	bool m_bInitialized;
};

// Process-wide heap; initialized and shut down by the engine composition root.
SIRGeneralHeap& getDefaultHeap( void ) noexcept;

#endif // __SIR_GENERALHEAP_H__
