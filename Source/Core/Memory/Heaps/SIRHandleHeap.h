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

#ifndef __SIR_HANDLEHEAP_H__
#define __SIR_HANDLEHEAP_H__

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

enum class SIRHandleLifetime : uint8_t
{
	Ordinary,
	Persistent,
	Transient
};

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
	bool init( SIRMemorySegment *pSegment, uint32_t nMaxHandles, uint32_t nSmallReserveBytes = SIRSmallBlockHeap::AUTO_RESERVE, const SIRSmallBlockHeapConfig& config = {} );
	void *alloc( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle );
	// Placement hints for movable bytes. Persistent prefers low-address holes;
	// transient prefers high-address holes. Neither policy pins the allocation.
	void *allocWithLifetime( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle, SIRHandleLifetime eLifetime );
	// Optional dedicated immovable arena. The caller supplies a disjoint segment.
	bool configurePinnedSegment( SIRMemorySegment *pSegment );
	// Returns one outstanding pin. Unpin before free; storage remains immovable.
	void *allocPinned( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle );
	void *resolve( SIRMemoryHandle handle ) const;
	// Physical block span, including any alignment padding. Zero for stale handles.
	uint32_t getAllocationBlockBytes( SIRMemoryHandle handle ) const noexcept;
	// Disjoint input/output arrays; failed entries produce nullptr. Owner-exclusive.
	uint32_t resolveMany( const SIRMemoryHandle *pHandles, void **ppMemory, uint32_t nCount ) const noexcept;
	// Each successful entry acquires one pin, including repeated handles.
	uint32_t pinMany( const SIRMemoryHandle *pHandles, void **ppMemory, uint32_t nCount );
	uint32_t unpinMany( const SIRMemoryHandle *pHandles, uint32_t nCount );
	void *pin( SIRMemoryHandle handle );
	bool unpin( SIRMemoryHandle handle );
	bool free( SIRMemoryHandle handle );
	bool compact( void );
	uint64_t getCompactionPayloadUpperBound( void ) const;
	bool compactWithinBudget( uint64_t nMaximumPayloadBytes );
	// Finite budgets use bounded maintenance; zero moved bytes need not mean a completed pass.
	// UINT64_MAX explicitly requests full compaction.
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
	static constexpr uint32_t SIR_FLAT_BIN_COUNT = 296;
	static constexpr uint32_t SIR_FLAT_BIN_WORDS = ( SIR_FLAT_BIN_COUNT + 63 ) / 64;
	static constexpr uint16_t SIR_FLAT_NONE = UINT16_MAX;
	static uint32_t flatBin( uint32_t nBytes ) noexcept;
	void linkFlatBin( uint32_t iSlot ) noexcept;
	void unlinkFlatBin( uint32_t iSlot ) noexcept;
	void resizeFlatSlot( uint32_t iSlot, uint32_t nBytes ) noexcept;
	uint32_t findFlatFit( uint32_t nMinimum, uint32_t nAlignment ) const noexcept;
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
	template <bool bOrdinary>
	void *allocImpl( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle, SIRHandleLifetime eLifetime );
	template <bool bOrdinary>
	bool allocateExtent( uint32_t nBytes, uint32_t nAlignment, BlockPlacement& placement, SIRHandleLifetime eLifetime );
	uint32_t findLifetimeExtent( uint32_t nBytes, uint32_t nAlignment, BlockPlacement& rPlacement, SIRHandleLifetime eLifetime ) const;
	SIRHandleDesc *validate( SIRMemoryHandle handle ) const;
	bool acquireHandle( uint32_t *pIndex );
	void recycleHandle( uint32_t nIndex );
	bool insertExtent( uint32_t nOffset, uint32_t nBytes );
	bool flushPendingExtent( void );
	void removeExtent( uint32_t nIndex );
	static uint32_t flatHashCount( uint32_t nSlots ) noexcept;
	template <bool bEnd>
	uint32_t flatKey( uint32_t iSlot ) const noexcept;
	uint32_t flatHash( uint32_t nKey ) const noexcept;
	template <bool bEnd>
	uint32_t findFlatBoundary( uint32_t nKey ) const noexcept;
	template <bool bEnd>
	void linkFlatBoundary( uint32_t iSlot ) noexcept;
	template <bool bEnd>
	void unlinkFlatBoundary( uint32_t iSlot ) noexcept;
	uint32_t findFittingExtent( uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const;
	bool provisionExtents( uint32_t nRequired );
	void resetExtentIndex( void );
	void promoteExtents( void );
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
	void consumeFlatSlot( uint32_t iSlot, uint32_t nBytes );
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
	bool m_bAutoSmallReserve = false;
	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	SIRHandleDesc *m_pHandles;
	SIRHandleCold *m_pCold;
	uint32_t *m_pExtentOffsets = nullptr;
	uint32_t *m_pExtentSizes = nullptr;
	uint16_t *m_pFlatStart = nullptr;
	uint16_t *m_pFlatEnd = nullptr;
	uint32_t m_nFlatHashCount = 0;
	uint32_t m_nFlatHashShift = 0;
	uint16_t *m_pFlatNext = nullptr;
	uint16_t *m_pFlatPrevious = nullptr;
	uint16_t m_szFlatBinHeads[SIR_FLAT_BIN_COUNT]{};
	uint64_t m_szFlatBinBits[SIR_FLAT_BIN_WORDS]{};
	uint32_t m_nFlatHighWater = 0;
	uint32_t m_iFlatFree = SIR_HANDLE_NONE;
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
	uint32_t m_nGenerationSeed = 1;
	uint64_t m_nControllerBytes = 0;
	uint32_t m_nFreeHandleHead;
	uint32_t m_nLiveCount;
	uint64_t m_nLifetimeGeneration;
	uint32_t m_nExtentCapacity;
	uint32_t m_nExtentCount;
	uint32_t m_nMissingPages = 0;
	uint32_t m_nPendingOffset = 0;
	uint32_t m_nPendingBytes = 0;
	SIRFreeListAllocator *m_pPinnedHeap = nullptr;
	uint8_t *m_pPinnedBase = nullptr;
};

#endif // __SIR_HANDLEHEAP_H__
