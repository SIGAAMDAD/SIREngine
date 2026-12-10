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

#ifndef __SIR_HANDLE_HEAP_H__
#define __SIR_HANDLE_HEAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>
#include <Core/Memory/Heaps/SIRPagedExtentIndex.h>

class SIRMemorySegment;
class SIRFreeListAllocator;

struct SIRMemoryHandle
{
	uint32_t nIndex;
	uint32_t nGeneration;
};

static_assert( sizeof( SIRMemoryHandle ) == 8, "8-byte memory handle" );

// Movable raw-byte allocations with stable generation-checked handles.
// Explicit cold compaction memmoves only unpinned payloads.
// No automatic C++ construction/destruction or pointer fixups.
struct SIRHandleDesc
{
	uint32_t nBlockOffset;
	uint32_t nUserOffset;
	uint32_t nGeneration;
	uint32_t nStatePin; // Bit 0 live; bits 1..16 pin count; bits 17..21 alignment exponent.
};

struct SIRHandleCold
{
	uint32_t nBlockBytes;
	uint32_t nPayloadBytes;
	uint32_t nNextFree;
};

struct SIRHandleExtentLinks
{
	uint32_t nLeft : 28;
	uint32_t nHeightLow : 4;
	uint32_t nRight : 28;
	uint32_t nHeightHigh : 4;
	uint32_t nParent : 28;
	uint32_t nReserved : 4;
};

struct SIRHandleExtentNode
{
	uint32_t nOffset;
	uint32_t nBytes;
	SIRHandleExtentLinks address;
};

static_assert( sizeof( SIRHandleExtentNode ) == 20, "Compact address-index extent node" );

struct SIRCompactionBudget
{
	uint32_t nMaximumDescriptors;
	uint32_t nMaximumCandidates;
	uint32_t nMaximumRelocations;
	uint64_t nMaximumPayloadBytes;
};

struct SIRCompactionProgress
{
	uint32_t nDescriptors;
	uint32_t nCandidates;
	uint32_t nRelocations;
	uint64_t nMovedBytes;
	bool bCompletedPass;
};

class SIRHandleHeap
{
public:
	SIRHandleHeap( void );
	SIRHandleHeap( const SIRHandleHeap& ) = delete;
	SIRHandleHeap& operator=( const SIRHandleHeap& ) = delete;

	static uint64_t getRequiredMetadataBytes( uint32_t nMaxHandles );
	bool init( SIRMemorySegment *pSegment, uint32_t nMaxHandles, uint32_t nSmallReserveBytes = 0, const SIRSmallBlockHeapConfig& config = {} );
	void *alloc( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle );
	// Optional dedicated immovable arena. The caller supplies a disjoint segment.
	bool configurePinnedSegment( SIRMemorySegment *pSegment );
	// Returns one outstanding pin. Unpin before free; storage remains immovable.
	void *allocPinned( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle );
	void *resolve( SIRMemoryHandle handle ) const;
	void *pin( SIRMemoryHandle handle );
	bool unpin( SIRMemoryHandle handle );
	bool free( SIRMemoryHandle handle );
	bool compact( void );
	uint64_t getCompactionPayloadUpperBound( void ) const;
	bool compactWithinBudget( uint64_t nMaximumPayloadBytes );
	// Move at most the supplied payload byte budget; pinned objects are barriers.
	bool compactStep( uint64_t nMaximumPayloadBytes, uint64_t *pMovedBytes );
	bool compactBounded( const SIRCompactionBudget& budget, SIRCompactionProgress *pProgress );
	bool trimUnusedPages( void );
	bool shutdown( void );

	uint64_t getLifetimeGeneration( void ) const;
	uint32_t getLiveCount( void ) const;
	// Largest movable free range; the dedicated pinned arena is excluded.
	uint32_t getLargestFreeRange( void ) const;
	uint32_t getCommittedBytes( void ) const;

private:
	// Resolve consumes only one 16-byte cache-local descriptor.

	static_assert( sizeof( SIRHandleDesc ) == 16, "16-byte hot handle descriptors" );
	static_assert( sizeof( SIRHandleCold ) == 12, "12-byte cold handle descriptors" );
	static constexpr uint32_t SIR_HANDLE_NONE = UINT32_MAX;
	static constexpr uint32_t SIR_EXTENT_NONE = 0x0fffffffu;
	static constexpr uint32_t SIR_FLAT_EXTENTS = 2048;
	static constexpr uint32_t SIR_EXTENTS_PER_PAGE = 128;
	static uint32_t alignmentState( uint32_t nAlignment );
	static uint32_t pinCount( const SIRHandleDesc& desc );
	static uint32_t handleAlignment( const SIRHandleDesc& desc );

	struct BlockPlacement
	{
		uint32_t nBlockOffset;
		uint32_t nUserOffset;
		uint32_t nBlockBytes;
	};

	bool ensureBacked( uint32_t nOffset, uint32_t nBytes );
	bool allocateExtent( uint32_t nBytes, uint32_t nAlignment, BlockPlacement& placement );
	SIRHandleDesc *validate( SIRMemoryHandle handle ) const;
	bool acquireHandle( uint32_t *pIndex );
	void recycleHandle( uint32_t nIndex );
	bool insertExtent( uint32_t nOffset, uint32_t nBytes );
	bool flushPendingExtent( void );
	void removeExtent( uint32_t nIndex );
	uint32_t lowerBoundOffset( uint32_t nOffset ) const;
	uint32_t findFittingExtent( uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const;
	bool provisionExtents( uint32_t nRequired );
	void resetExtentIndex( void );
	void promoteExtents( void );
	uint32_t buildAddressTree( uint32_t nFirst, uint32_t nCount, uint32_t nParent );
	void demoteExtents( void );
	uint32_t acquireExtent( void );
	void recycleExtent( uint32_t nIndex );
	SIRHandleExtentNode& extentNode( uint32_t nIndex ) const;
	bool insertTreeExtent( uint32_t nOffset, uint32_t nBytes );
	void unlinkTreeExtent( uint32_t nIndex );
	uint32_t findTreeExtent( uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const;
	void treeNeighbors( uint32_t nOffset, uint32_t *pPrevious, uint32_t *pNext ) const;
	uint32_t extentOffset( uint32_t nIndex ) const;
	uint32_t extentBytes( uint32_t nIndex ) const;
	void consumeExtent( uint32_t nIndex, uint32_t nBytes );
	template <bool bSizeTree>
	SIRHandleExtentLinks& getLinks( uint32_t nIndex );
	template <bool bSizeTree>
	const SIRHandleExtentLinks& getLinks( uint32_t nIndex ) const;
	template <bool bSizeTree>
	uint32_t& root( void );
	template <bool bSizeTree>
	uint32_t rootValue( void ) const;
	template <bool bSizeTree>
	uint8_t treeHeight( uint32_t nNode ) const;
	template <bool bSizeTree>
	void updateHeight( uint32_t nNode );
	template <bool bSizeTree>
	uint32_t rotateLeft( uint32_t nNode );
	template <bool bSizeTree>
	uint32_t rotateRight( uint32_t nNode );
	template <bool bSizeTree>
	void rebalance( uint32_t nNode );
	template <bool bSizeTree>
	void replaceNode( uint32_t nNode, uint32_t nReplacement );
	template <bool bSizeTree>
	void treeInsert( uint32_t nIndex );
	template <bool bSizeTree>
	void treeRemove( uint32_t nIndex );
	template <bool bSizeTree>
	uint32_t treeFirst( uint32_t nNode ) const;
	template <bool bSizeTree>
	uint32_t treeLast( uint32_t nNode ) const;
	template <bool bSizeTree>
	uint32_t treeNext( uint32_t nIndex ) const;
	void trimLogicalTail( void );
	bool prepareBlock( uint32_t nOffset, uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const;
	uint32_t sortActive( void );
	uint32_t radixSortActive( uint32_t nHead );
	uint32_t mergeSortedRuns( uint32_t nLeft, uint32_t nRight );
	bool less( uint32_t nLeft, uint32_t nRight ) const;

	SIRSmallBlockHeap m_SmallHeap;
	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	SIRHandleDesc *m_pHandles;
	SIRHandleCold *m_pCold;
	uint32_t *m_pExtentOffsets = nullptr;
	uint32_t *m_pExtentSizes = nullptr;
	SIRHandleExtentNode **m_pExtentPages = nullptr;
	uint32_t m_nExtentProvisioned = 0;
	uint32_t m_nNextExtent = 0;
	uint32_t m_nFreeExtentHead = SIR_EXTENT_NONE;
	uint32_t m_nAddressRoot = SIR_EXTENT_NONE;
	SIRPagedExtentIndex m_SizeIndex;
	uint64_t extentSizeKey( uint32_t nIndex ) const;
	uint32_t m_nMovableLive = 0;
	uint32_t m_nSortedHead = SIR_HANDLE_NONE;
	uint32_t m_nCompactionCursor = 0;
	uint32_t m_nCompactionSearchOffset = 0;
	uint32_t m_nCompactionGeneration = 0;
	bool m_bTreeExtents = false;
	bool m_bSortedValid = false;
	uint32_t m_nCapacity;
	uint64_t m_nPageBytes = 0;
	uint32_t m_nCommitted;
	uint32_t m_nHighWater;
	uint32_t m_nMaxHandles;
	uint32_t m_nNextHandle;
	uint32_t m_nFreeHandleHead;
	uint32_t m_nLiveCount;
	uint64_t m_nLifetimeGeneration;
	uint32_t m_nExtentCapacity;
	uint32_t m_nExtentCount;
	mutable uint32_t m_nExtentMaximum = 0;
	uint32_t m_nMissingPages = 0;
	uint32_t m_nPendingOffset = 0;
	uint32_t m_nPendingBytes = 0;
	SIRFreeListAllocator *m_pPinnedHeap = nullptr;
	uint8_t *m_pPinnedBase = nullptr;
};

#endif // __SIR_HANDLE_HEAP_H__
