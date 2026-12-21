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

#ifndef __SIR_BOUNDARYHEAPOPS_H__
#define __SIR_BOUNDARYHEAPOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Memory/Heaps/SIRHeapBlock.h>
#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>

// Physical boundary-tag operations shared by the free-list and TLSF heaps.
// Heap-specific bin selection and mutable storage remain in the owning heap.
class SIRBoundaryHeapOps final
{
public:
	template <typename Heap>
	static bool init( Heap& rHeap,
		SIRMemorySegment *pSegment,
		uint32_t nCommitIncrementBytes,
		uint32_t nSmallReserveBytes,
		const SIRSmallBlockHeapConfig& config, const void *pParent = nullptr )
	{
		if ( rHeap.m_pSegment != nullptr || pSegment == nullptr || pSegment->getReservedBytes() >= UINT32_MAX - 15 ||
			 pSegment->getReservedBytes() < SIRHeapBlock::MINIMUM ) {
			return false;
		}
		uint64_t nIncrement = 0;
		if ( !SIRArithmeticOps::roundUpMultiple(
				 nCommitIncrementBytes != 0 ? nCommitIncrementBytes : pSegment->getPageSize(), pSegment->getPageSize(), &nIncrement ) ) {
			return false;
		}
		if ( nIncrement > UINT32_MAX ) {
			return false;
		}
		SIRSegmentOwnershipClaim claim( pSegment, &rHeap, pParent );
		if ( !claim ) {
			return false;
		}
		rHeap.m_nMissingPages = 0;
		rHeap.m_bOwnsSegment = pParent == nullptr;
		rHeap.m_bAutoSmallReserve = nSmallReserveBytes == SIRSmallBlockHeap::AUTO_RESERVE;
		const uint32_t nUsable = rHeap.m_SmallHeap.initEmbedded( pSegment, nSmallReserveBytes, config );
		if ( nUsable == 0 ) {
			return false;
		}
		rHeap.m_pSegment = pSegment;
		rHeap.m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
		rHeap.m_nCapacityBytes = nUsable;
		rHeap.m_nPageSize = pSegment->getPageSize();
		rHeap.m_nPageShift = SIRBitOps::firstBit( rHeap.m_nPageSize );
		rHeap.m_nIncrementBytes = static_cast<uint32_t>( nIncrement );
		claim.retain();
		return true;
	}

	template <typename Heap>
	static bool requiredBytes( const Heap& rHeap, uint32_t nBytes, uint32_t nAlignment, uint32_t *pBytes )
	{
		if ( pBytes == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > rHeap.m_nPageSize ) {
			return false;
		}
		const uint64_t nWorst = ( static_cast<uint64_t>( SIRHeapBlock::HEADER ) ) + nBytes + ( nAlignment > 16 ? nAlignment - 16 : 0 );
		uint64_t nRounded = 0;
		if ( !SIRArithmeticOps::alignAddress( nWorst, 16, &nRounded ) ) {
			return false;
		}
		if ( nRounded > rHeap.m_nCapacityBytes && ( !rHeap.m_bAutoSmallReserve || nRounded > rHeap.m_pSegment->getReservedBytes() ) ) {
			return false;
		}
		*pBytes = static_cast<uint32_t>( nRounded < SIRHeapBlock::MINIMUM ? SIRHeapBlock::MINIMUM : nRounded );
		return true;
	}

	template <typename Heap>
	static uint32_t usedBytes( const Heap& rHeap, uint32_t nOffset, uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset )
	{
		if ( nAlignment <= 16 ) {
			const uint64_t nUsed = SIR_ALIGN_UP( uint64_t( 16 ) + nBytes, 16ull );
			if ( nUsed > UINT32_MAX ) {
				return 0;
			}
			*pUserOffset = nOffset + 16;
			return static_cast<uint32_t>( nUsed < SIRHeapBlock::MINIMUM ? SIRHeapBlock::MINIMUM : nUsed );
		}
		uint64_t nUserAddress = 0;
		if ( !SIRArithmeticOps::alignAddress( reinterpret_cast<uintptr_t>( rHeap.m_pBase ) + nOffset + 16, nAlignment, &nUserAddress ) ) {
			return 0;
		}
		const uint64_t nUserOffset = nUserAddress - reinterpret_cast<uintptr_t>( rHeap.m_pBase );
		const uint64_t nEnd = nUserOffset + nBytes - nOffset;
		uint64_t nUsed = 0;
		if ( !SIRArithmeticOps::alignAddress( nEnd, 16, &nUsed ) ) {
			return 0;
		}
		if ( nUsed > UINT32_MAX ) {
			return 0;
		}
		*pUserOffset = static_cast<uint32_t>( nUserOffset );
		return static_cast<uint32_t>( nUsed < SIRHeapBlock::MINIMUM ? SIRHeapBlock::MINIMUM : nUsed );
	}

	template <typename Heap>
	static void coalesceDeferred( Heap& rHeap, uint32_t nOffset )
	{
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		pBlock->nSizeAndFlags &= ~SIRHeapBlock::Deferred;
		const uint32_t nAfter = nOffset + SIRHeapBlock::size( pBlock );
		if ( nAfter < rHeap.m_nCommittedBytes ) {
			const SIRHeapBlockDescriptor *pAfter = rHeap.block( nAfter );
			if ( SIRHeapBlock::isFree( pAfter ) ) {
				const uint32_t nSizeAfter = SIRHeapBlock::size( pAfter );
				const uint32_t nSparse = ( pBlock->nSizeAndFlags | pAfter->nSizeAndFlags ) & SIRHeapBlock::Sparse;
				rHeap.removeFree( nAfter );
				pBlock->nSizeAndFlags = ( SIRHeapBlock::size( pBlock ) + nSizeAfter ) | nSparse;
				rHeap.m_ExternalHeaders.discard( nAfter );
				if ( rHeap.m_nLastBlock == nAfter ) {
					rHeap.m_nLastBlock = nOffset;
				}
			}
		}
		if ( pBlock->nPreviousPhysicalBytes != 0 ) {
			const uint32_t nBefore = nOffset - pBlock->nPreviousPhysicalBytes;
			if ( SIRHeapBlock::isFree( rHeap.block( nBefore ) ) ) {
				SIRHeapBlockDescriptor *pPrevious = rHeap.block( nBefore );
				const uint32_t nPreviousSize = SIRHeapBlock::size( pPrevious );
				rHeap.removeFree( nBefore );
				pPrevious->nSizeAndFlags =
					( nPreviousSize + SIRHeapBlock::size( pBlock ) ) | ( ( pPrevious->nSizeAndFlags | pBlock->nSizeAndFlags ) & SIRHeapBlock::Sparse );
				pBlock->nSizeAndFlags |= SIRHeapBlock::Free;
				if ( rHeap.m_nLastBlock == nOffset ) {
					rHeap.m_nLastBlock = nBefore;
				}
				nOffset = nBefore;
			}
		}
		rHeap.updateNextPrev( nOffset );
		rHeap.insertFree( nOffset );
	}

	template <typename Heap>
	static constexpr uint32_t deferredIndex( uint32_t nBytes ) noexcept
	{
		const uint32_t nUnits = nBytes >> 4;
		constexpr uint32_t HALF = Heap::SIR_DEFERRED_COUNT / 2;
		if ( nBytes <= SIRSmallBlockHeap::MAX_BLOCK_BYTES + SIRHeapBlock::HEADER ) {
			return nUnits & ( HALF - 1 );
		}
		return HALF + ( ( nUnits ^ ( nUnits >> 5 ) ^ ( nUnits >> 9 ) ) & ( HALF - 1 ) );
	}

	template <typename Heap>
	static void flushSlot( Heap& rHeap, uint32_t iSlot )
	{
		const uint32_t nOffset = rHeap.m_szDeferredOffsets[iSlot] - 1;
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		rHeap.m_szDeferredOffsets[iSlot] = pBlock->nPreviousFreeOffset;
		--rHeap.m_nDeferredCount;
		rHeap.m_nDeferredBytes -= SIRHeapBlock::size( pBlock );
		coalesceDeferred( rHeap, nOffset );
	}

	template <typename Heap>
	static uint32_t serviceDeferred( Heap& rHeap, uint32_t nMaximumSteps )
	{
		uint32_t nWork = 0;
		while ( nWork < nMaximumSteps && rHeap.m_nDeferredCount != 0 ) {
			const uint32_t iSlot = rHeap.m_nDeferredServiceCursor;
			if ( rHeap.m_szDeferredOffsets[iSlot] != 0 ) {
				flushSlot( rHeap, iSlot );
			}
			if ( rHeap.m_szDeferredOffsets[iSlot] == 0 ) {
				rHeap.m_nDeferredServiceCursor = ( iSlot + 1 ) & ( Heap::SIR_DEFERRED_COUNT - 1 );
			}
			++nWork;
		}
		return nWork;
	}

	template <typename Heap>
	static void serviceOnAllocation( Heap& rHeap, uint32_t *pMaintenance )
	{
		if ( pMaintenance == nullptr ) {
			flushPending( rHeap );
		} else {
			*pMaintenance -= serviceDeferred( rHeap, *pMaintenance );
		}
	}

	template <typename Heap>
	static void flushPending( Heap& rHeap )
	{
		for ( uint32_t i = 0; rHeap.m_nDeferredCount != 0 && i < Heap::SIR_DEFERRED_COUNT; ++i ) {
			while ( rHeap.m_szDeferredOffsets[i] != 0 ) {
				flushSlot( rHeap, i );
			}
		}
	}

	template <typename Heap>
	static void deferBlock( Heap& rHeap, uint32_t nOffset, SIRHeapBlockDescriptor *pBlock, uint32_t nSize )
	{
		constexpr uint32_t MAX_DEFERRED_BYTES = 2u << 20;
		constexpr uint32_t MAX_DEFERRED_BLOCK = ( 64u << 10 ) + SIRHeapBlock::HEADER;
		constexpr uint32_t MAX_DEFERRED_ENTRIES = 256;
		const uint32_t nLimit = rHeap.m_nCapacityBytes / 8 < MAX_DEFERRED_BYTES ? rHeap.m_nCapacityBytes / 8 : MAX_DEFERRED_BYTES;
		if ( pBlock->nPreviousFreeOffset != SIRHeapBlock::HEADER || nSize > MAX_DEFERRED_BLOCK || rHeap.m_nDeferredCount == MAX_DEFERRED_ENTRIES ) {
			coalesceDeferred( rHeap, nOffset );
			return;
		}
		if ( nSize > nLimit - rHeap.m_nDeferredBytes ) {
			coalesceDeferred( rHeap, nOffset );
			return;
		}
		const uint32_t iSlot = deferredIndex<Heap>( nSize );
		// One exact pending block per small size avoids trapping small capacity
		// in long chains when the optional slab lane is disabled.
		if ( iSlot < Heap::SIR_DEFERRED_COUNT / 2 && rHeap.m_szDeferredOffsets[iSlot] != 0 ) {
			flushSlot( rHeap, iSlot );
		}
		const uint32_t nHead = rHeap.m_szDeferredOffsets[iSlot];
		if ( nHead != 0 && SIRHeapBlock::size( rHeap.block( nHead - 1 ) ) != nSize ) {
			// Keep each cached chain homogeneous; hash collisions take the regular free path.
			coalesceDeferred( rHeap, nOffset );
			return;
		}
		pBlock->nSizeAndFlags |= SIRHeapBlock::Deferred;
		pBlock->nPreviousFreeOffset = nHead;
		rHeap.m_szDeferredOffsets[iSlot] = nOffset + 1;
		rHeap.m_nDeferredBytes += nSize;
		++rHeap.m_nDeferredCount;
	}

	struct AllocationStart
	{
		void *pMemory;
		uint32_t nWorst;
	};

	template <typename Heap>
	static AllocationStart beginAllocation( Heap& rHeap, uint32_t nBytes, uint32_t nAlignment )
	{
		if ( rHeap.m_pSegment == nullptr ) {
			return { nullptr, 0 };
		}
		uint32_t nSlotBytes = 0;
		void *pSmall = rHeap.m_SmallHeap.alloc( nBytes, nAlignment, &nSlotBytes );
		if ( pSmall != nullptr ) {
			return { pSmall, 0 };
		}
		uint32_t nWorst = 0;
		if ( !rHeap.requiredBytes( nBytes, nAlignment, &nWorst ) ) {
			return { nullptr, 0 };
		}
		if ( nAlignment <= 16 && rHeap.m_nDeferredCount != 0 ) {
			const uint32_t iSlot = deferredIndex<Heap>( nWorst );
			const uint32_t nEncoded = rHeap.m_szDeferredOffsets[iSlot];
			if ( nEncoded != 0 ) {
				const uint32_t nOffset = nEncoded - 1;
				SIRHeapBlockDescriptor *pPending = rHeap.block( nOffset );
				if ( SIRHeapBlock::size( pPending ) == nWorst ) {
					pPending->nSizeAndFlags &= ~SIRHeapBlock::Deferred;
					rHeap.m_szDeferredOffsets[iSlot] = pPending->nPreviousFreeOffset;
					pPending->nPreviousFreeOffset = SIRHeapBlock::HEADER;
					rHeap.m_nDeferredBytes -= nWorst;
					--rHeap.m_nDeferredCount;
					rHeap.m_nAllocatedBlockBytes += nWorst;
					++rHeap.m_nAllocationCount;
					return { rHeap.m_pBase + nOffset + SIRHeapBlock::HEADER, 0 };
				}
			}
		}
		return { nullptr, nWorst };
	}

	template <typename Heap>
	static void linkFree( Heap& rHeap, uint32_t nOffset, uint32_t& rHead, SIRHeapBlockDescriptor *pBlock )
	{
		pBlock->nSizeAndFlags |= SIRHeapBlock::Free;
		pBlock->nPreviousFreeOffset = SIRHeapBlock::NONE;
		pBlock->nNextFreeOffset = rHead;
		if ( rHead != SIRHeapBlock::NONE ) {
			rHeap.block( rHead )->nPreviousFreeOffset = nOffset;
		}
		rHead = nOffset;
	}

	template <typename Heap>
	static void unlinkFree( Heap& rHeap, uint32_t& rHead, SIRHeapBlockDescriptor *pBlock )
	{
		if ( pBlock->nPreviousFreeOffset == SIRHeapBlock::NONE ) {
			rHead = pBlock->nNextFreeOffset;
		} else {
			rHeap.block( pBlock->nPreviousFreeOffset )->nNextFreeOffset = pBlock->nNextFreeOffset;
		}
		if ( pBlock->nNextFreeOffset != SIRHeapBlock::NONE ) {
			rHeap.block( pBlock->nNextFreeOffset )->nPreviousFreeOffset = pBlock->nPreviousFreeOffset;
		}
	}

	template <typename Heap>
	static bool releaseUnusedSmallReservation( Heap& rHeap )
	{
		if ( rHeap.m_pSegment == nullptr || rHeap.m_nCommittedBytes != 0 || rHeap.m_SmallHeap.getCommittedBytes() != 0 ) {
			return false;
		}
		if ( rHeap.getAllocationCount() != 0 ) {
			return false;
		}
		rHeap.m_nCapacityBytes = rHeap.m_SmallHeap.initEmbedded( rHeap.m_pSegment, 0 );
		rHeap.m_bAutoSmallReserve = false;
		return true;
	}

	template <typename Heap>
	static SIRHeapBlockDescriptor *block( const Heap& rHeap, uint32_t nOffset )
	{
		return rHeap.m_ExternalHeaders.get( nOffset, reinterpret_cast<SIRHeapBlockDescriptor *>( rHeap.m_pBase + nOffset ) );
	}

	template <typename Heap>
	static void updateNextPrev( Heap& rHeap, uint32_t nOffset )
	{
		const uint32_t nNext = nOffset + SIRHeapBlock::size( rHeap.block( nOffset ) );
		if ( nNext < rHeap.m_nCommittedBytes ) {
			rHeap.block( nNext )->nPreviousPhysicalBytes = SIRHeapBlock::size( rHeap.block( nOffset ) );
		}
	}

	template <typename Heap>
	static bool grow( Heap& rHeap, uint32_t nMinimumBytes, bool bAllowTransfer )
	{
		const uint32_t nTailFree = rHeap.m_nLastBlock != SIRHeapBlock::NONE && SIRHeapBlock::isFree( rHeap.block( rHeap.m_nLastBlock ) )
									   ? SIRHeapBlock::size( rHeap.block( rHeap.m_nLastBlock ) )
									   : 0;
		uint64_t nRequired = nMinimumBytes > nTailFree ? nMinimumBytes - nTailFree : rHeap.m_nPageSize;
		const uint32_t nOld = rHeap.m_nCommittedBytes;
		if ( nRequired > rHeap.m_nCapacityBytes - nOld ) {
			// Only the unrestricted path may transfer and trim slab capacity.
			if ( !rHeap.m_bAutoSmallReserve || !bAllowTransfer ) {
				return false;
			}
			rHeap.m_nCapacityBytes = rHeap.m_SmallHeap.yieldCapacity( uint64_t( nOld ) + nRequired, rHeap.m_nPageSize );
			if ( nRequired > rHeap.m_nCapacityBytes - nOld ) {
				return false;
			}
		}
		uint64_t nGrow = 0;
		uint64_t nTarget = 0;
		if ( !SIRArithmeticOps::roundUpMultiple( nRequired, rHeap.m_nIncrementBytes, &nGrow ) ) {
			return false;
		}
		if ( !SIRArithmeticOps::alignAddress( static_cast<uint64_t>( nOld ) + nGrow, rHeap.m_nPageSize, &nTarget ) ) {
			return false;
		}
		if ( nTarget > rHeap.m_nCapacityBytes ) {
			nTarget = rHeap.m_nCapacityBytes;
		}
		uint32_t nAdded = static_cast<uint32_t>( nTarget ) - nOld;
		if ( !rHeap.m_pSegment->commit( nOld, nAdded ) ) {
			// commit the minimum page-rounded growth when the preferred batch
			// exceeds the remaining global commitment budget.
			if ( !SIRArithmeticOps::roundUpMultiple( nRequired, rHeap.m_nPageSize, &nGrow ) ) {
				return false;
			}
			if ( nGrow > rHeap.m_nCapacityBytes - nOld || !rHeap.m_pSegment->commit( nOld, nGrow ) ) {
				return false;
			}
			nAdded = static_cast<uint32_t>( nGrow );
			nTarget = static_cast<uint64_t>( nOld ) + nGrow;
		}
		rHeap.m_nCommittedBytes = static_cast<uint32_t>( nTarget );
		if ( rHeap.m_nLastBlock != SIRHeapBlock::NONE && SIRHeapBlock::isFree( rHeap.block( rHeap.m_nLastBlock ) ) ) {
			rHeap.removeFree( rHeap.m_nLastBlock );
			rHeap.block( rHeap.m_nLastBlock )->nSizeAndFlags += nAdded;
			rHeap.insertFree( rHeap.m_nLastBlock );
		} else {
			SIRHeapBlockDescriptor *pNew = rHeap.block( nOld );
			pNew->nPreviousPhysicalBytes = rHeap.m_nLastBlock == SIRHeapBlock::NONE ? 0 : SIRHeapBlock::size( rHeap.block( rHeap.m_nLastBlock ) );
			pNew->nSizeAndFlags = nAdded;
			rHeap.m_nLastBlock = nOld;
			rHeap.insertFree( nOld );
		}
		return true;
	}

	template <typename Heap>
	static void refreshMissingPages( Heap& rHeap )
	{
		const uint32_t nPages = rHeap.m_nCommittedBytes >> rHeap.m_nPageShift;
		rHeap.m_nMissingPages = nPages - static_cast<uint32_t>( rHeap.m_pSegment->countCommittedPages( 0, nPages ) );
	}

	template <typename Heap>
	static bool ensureAllocationBacked( Heap& rHeap, uint32_t nOffset, uint32_t nUsed, uint32_t nSize )
	{
		if ( rHeap.m_nMissingPages == 0 ) {
			return true;
		}
		const uint64_t nFirst = nOffset >> rHeap.m_nPageShift;
		const uint64_t nRequired = uint64_t( nOffset ) + ( nSize - nUsed >= SIRHeapBlock::MINIMUM ? nUsed + uint64_t( SIRHeapBlock::HEADER ) : nSize );
		const uint64_t nEnd = ( nRequired + rHeap.m_nPageSize - 1 ) >> rHeap.m_nPageShift;
		const uint64_t nPages = nEnd - nFirst;
		const uint32_t nMissing = static_cast<uint32_t>( nPages - rHeap.m_pSegment->countCommittedPages( nFirst, nPages ) );
		if ( nMissing == 0 ) {
			return true;
		}
		if ( !rHeap.m_pSegment->commit( nFirst << rHeap.m_nPageShift, nPages << rHeap.m_nPageShift ) ) {
			return false;
		}
		rHeap.m_nMissingPages -= nMissing;
		return true;
	}

	struct ResolvedAllocation
	{
		SIRHeapBlockDescriptor *pBlock;
		uint32_t nOffset;
		uint32_t nUserOffset;
		uint32_t nBlockBytes;
	};

	template <typename Heap>
	static bool resolveAllocated( const Heap& rHeap, const void *pMemory, ResolvedAllocation& rAllocation )
	{
		if ( rHeap.m_nAllocationCount == 0 ) {
			return false;
		}
		const uintptr_t nBase = reinterpret_cast<uintptr_t>( rHeap.m_pBase );
		const uintptr_t nUser = reinterpret_cast<uintptr_t>( pMemory );
		if ( nUser < nBase + SIRHeapBlock::HEADER || nUser - nBase >= rHeap.m_nCommittedBytes || ( nUser & 15 ) != 0 ) {
			return false;
		}
		const uint32_t nUserOffset = static_cast<uint32_t>( nUser - nBase );
		if ( rHeap.m_nMissingPages != 0 && !rHeap.m_pSegment->isPageCommitted( ( nUserOffset - 4 ) >> rHeap.m_nPageShift ) ) {
			return false;
		}
		uint32_t nOffset = SIRHeapBlock::NONE;
		std::memcpy( &nOffset, rHeap.m_pBase + nUserOffset - 4, sizeof( nOffset ) );
		if ( ( nOffset & 15 ) != 0 || nOffset >= rHeap.m_nCommittedBytes - SIRHeapBlock::HEADER ) {
			return false;
		}
		if ( rHeap.m_nMissingPages != 0 && !rHeap.m_pSegment->isPageCommitted( nOffset >> rHeap.m_nPageShift ) ) {
			return false;
		}
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		const uint32_t nSize = SIRHeapBlock::size( pBlock );
		if ( SIRHeapBlock::isFree( pBlock ) || SIRHeapBlock::isDeferred( pBlock ) || nSize < SIRHeapBlock::MINIMUM ) {
			return false;
		}
		if ( nSize > rHeap.m_nCommittedBytes - nOffset || nUserOffset >= nOffset + nSize || nOffset + pBlock->nPreviousFreeOffset != nUserOffset ) {
			return false;
		}
		rAllocation = { pBlock, nOffset, nUserOffset, nSize };
		return true;
	}

	template <typename Heap>
	static bool free( Heap& rHeap, void *pMemory )
	{
		if ( rHeap.m_pSegment == nullptr || pMemory == nullptr ) {
			return false;
		}
		const uintptr_t nSmallOffset = uintptr_t( pMemory ) - uintptr_t( rHeap.m_SmallHeap.m_pBase );
		if ( nSmallOffset >= rHeap.m_SmallHeap.m_nLoanedBytes && nSmallOffset < rHeap.m_SmallHeap.m_nDataBytes ) {
			return rHeap.m_SmallHeap.freeOwnedOffset( static_cast<uint32_t>( nSmallOffset ) ) != 0;
		}
		ResolvedAllocation allocation;
		if ( !resolveAllocated( rHeap, pMemory, allocation ) ) {
			return false;
		}
		rHeap.m_nAllocatedBlockBytes -= allocation.nBlockBytes;
		--rHeap.m_nAllocationCount;
		deferBlock( rHeap, allocation.nOffset, allocation.pBlock, allocation.nBlockBytes );
		return true;
	}

	template <typename Heap>
	static uint32_t getUsableSize( const Heap& rHeap, const void *pMemory )
	{
		if ( rHeap.m_pSegment == nullptr || pMemory == nullptr ) {
			return 0;
		}
		if ( rHeap.m_SmallHeap.owns( pMemory ) ) {
			return rHeap.m_SmallHeap.getUsableSize( pMemory );
		}
		ResolvedAllocation allocation;
		return resolveAllocated( rHeap, pMemory, allocation ) ? allocation.nOffset + allocation.nBlockBytes - allocation.nUserOffset : 0;
	}

	template <typename Heap>
	static bool resizeInPlace( Heap& rHeap, void *pMemory, uint32_t nBytes )
	{
		if ( rHeap.m_pSegment == nullptr || pMemory == nullptr || nBytes == 0 ) {
			return false;
		}
		if ( rHeap.m_SmallHeap.owns( pMemory ) ) {
			return nBytes <= rHeap.m_SmallHeap.getUsableSize( pMemory );
		}
		ResolvedAllocation allocation;
		if ( !resolveAllocated( rHeap, pMemory, allocation ) ) {
			return false;
		}
		rHeap.flushPending();
		const uint32_t nUser = allocation.nUserOffset;
		const uint32_t nOffset = allocation.nOffset;
		SIRHeapBlockDescriptor *pBlock = allocation.pBlock;
		const uint32_t nOld = allocation.nBlockBytes;
		const uint64_t nRequired = ( uint64_t( nUser - nOffset ) + nBytes + 15 ) & ~15ull;
		if ( nRequired > rHeap.m_nCapacityBytes - nOffset ) {
			return false;
		}
		const uint32_t nUsed = static_cast<uint32_t>( nRequired );
		if ( nUsed <= nOld && nOld - nUsed < SIRHeapBlock::MINIMUM ) {
			return true;
		}
		const uint32_t nAfter = nOffset + nOld;
		uint32_t nAvailable = nOld;
		uint32_t nSparse = 0;
		const bool bNeighborFree = nAfter < rHeap.m_nCommittedBytes && SIRHeapBlock::isFree( rHeap.block( nAfter ) );
		if ( bNeighborFree ) {
			nAvailable += SIRHeapBlock::size( rHeap.block( nAfter ) );
			nSparse = rHeap.block( nAfter )->nSizeAndFlags & SIRHeapBlock::Sparse;
		}
		if ( nUsed > nAvailable ) {
			return false;
		}
		if ( nUsed > nOld && nSparse != 0 ) {
			if ( !ensureAllocationBacked( rHeap, nAfter, nUsed - nOld, nAvailable - nOld ) ) {
				return false;
			}
		}
		if ( bNeighborFree ) {
			rHeap.removeFree( nAfter );
			rHeap.m_ExternalHeaders.discard( nAfter );
		}
		const uint32_t nFinal = nAvailable - nUsed >= SIRHeapBlock::MINIMUM ? nUsed : nAvailable;
		pBlock->nSizeAndFlags = nFinal;
		if ( nFinal != nAvailable ) {
			const uint32_t nRemainder = nOffset + nFinal;
			SIRHeapBlockDescriptor *pRemainder = rHeap.block( nRemainder );
			pRemainder->nPreviousPhysicalBytes = nFinal;
			pRemainder->nSizeAndFlags = ( nAvailable - nFinal ) | nSparse;
			rHeap.insertFree( nRemainder );
			rHeap.updateNextPrev( nRemainder );
			if ( nOffset + nAvailable == rHeap.m_nCommittedBytes ) {
				rHeap.m_nLastBlock = nRemainder;
			}
		} else {
			rHeap.updateNextPrev( nOffset );
			if ( nOffset + nAvailable == rHeap.m_nCommittedBytes ) {
				rHeap.m_nLastBlock = nOffset;
			}
		}
		rHeap.m_nAllocatedBlockBytes = rHeap.m_nAllocatedBlockBytes - nOld + nFinal;
		return true;
	}

	template <typename Heap>
	static bool trimUnusedPages( Heap& rHeap )
	{
		if ( rHeap.m_pSegment == nullptr || !rHeap.m_SmallHeap.trimUnusedPages() ) {
			return false;
		}
		rHeap.flushPending();
		for ( uint32_t nOffset = 0; nOffset < rHeap.m_nCommittedBytes; ) {
			SIRHeapBlockDescriptor& entry = *rHeap.block( nOffset );
			const uint32_t nSize = SIRHeapBlock::size( &entry );
			if ( nOffset != rHeap.m_nLastBlock && SIRHeapBlock::isFree( &entry ) ) {
				if ( !SIRHeapBlock::trimInterior( rHeap.m_pSegment, nOffset, entry, rHeap.m_nPageSize ) ) {
					refreshMissingPages( rHeap );
					return false;
				}
				if ( rHeap.m_ExternalHeaders.canEvacuate( nOffset, nSize ) ) {
					entry.nSizeAndFlags |= SIRHeapBlock::Sparse;
					if ( !rHeap.m_ExternalHeaders.evacuate( nOffset, nSize, entry ) ) {
						refreshMissingPages( rHeap );
						return false;
					}
				}
			}
			nOffset += nSize;
		}
		refreshMissingPages( rHeap );
		if ( rHeap.m_nLastBlock == SIRHeapBlock::NONE || !SIRHeapBlock::isFree( rHeap.block( rHeap.m_nLastBlock ) ) ) {
			if ( rHeap.m_bAutoSmallReserve ) {
				rHeap.m_nCapacityBytes = rHeap.m_SmallHeap.reclaimCapacity( rHeap.m_nCommittedBytes, rHeap.m_nPageSize );
			}
			return true;
		}
		const uint32_t nStart = rHeap.m_nLastBlock;
		uint64_t nKeep = 0;
		const uint64_t nKeepStart = ( nStart & ( rHeap.m_nPageSize - 1 ) ) == 0 ? nStart : static_cast<uint64_t>( nStart ) + SIRHeapBlock::MINIMUM;
		if ( !SIRArithmeticOps::alignAddress( nKeepStart, rHeap.m_nPageSize, &nKeep ) ) {
			return false;
		}
		if ( nKeep >= rHeap.m_nCommittedBytes ) {
			if ( rHeap.m_bAutoSmallReserve ) {
				rHeap.m_nCapacityBytes = rHeap.m_SmallHeap.reclaimCapacity( rHeap.m_nCommittedBytes, rHeap.m_nPageSize );
			}
			return true;
		}
		const uint32_t nPreviousSize = rHeap.block( nStart )->nPreviousPhysicalBytes;
		// unlink before decommit: free-list links may reside in the pages released.
		rHeap.removeFree( nStart );
		if ( !rHeap.m_pSegment->decommit( nKeep, rHeap.m_nCommittedBytes - nKeep ) ) {
			rHeap.insertFree( nStart );
			return false;
		}
		if ( nKeep == nStart ) {
			rHeap.m_ExternalHeaders.discard( nStart );
			rHeap.m_nLastBlock = nStart == 0 ? SIRHeapBlock::NONE : nStart - nPreviousSize;
		} else {
			rHeap.block( nStart )->nSizeAndFlags = static_cast<uint32_t>( nKeep - nStart ) | ( rHeap.block( nStart )->nSizeAndFlags & SIRHeapBlock::Sparse );
			rHeap.insertFree( nStart );
		}
		rHeap.m_nCommittedBytes = static_cast<uint32_t>( nKeep );
		refreshMissingPages( rHeap );
		if ( rHeap.m_bAutoSmallReserve ) {
			rHeap.m_nCapacityBytes = rHeap.m_SmallHeap.reclaimCapacity( rHeap.m_nCommittedBytes, rHeap.m_nPageSize );
		}
		return true;
	}

	template <typename Heap>
	static bool shutdown( Heap& rHeap )
	{
		if ( rHeap.m_pSegment == nullptr || rHeap.getAllocationCount() != 0 || !rHeap.trimUnusedPages() ) {
			return false;
		}
		if ( rHeap.m_nCommittedBytes != 0 ) {
			return false;
		}
		if ( !rHeap.m_ExternalHeaders.reset() || ( rHeap.m_bOwnsSegment && !rHeap.m_pSegment->releaseAllocator( &rHeap ) ) ) {
			return false;
		}
		rHeap.m_pSegment = nullptr;
		rHeap.m_pBase = nullptr;
		return true;
	}

	template <typename Heap>
	static uint32_t getAllocationCount( const Heap& rHeap )
	{
		return rHeap.m_nAllocationCount + rHeap.m_SmallHeap.getLiveCount();
	}

	template <typename Heap>
	static uint32_t getCommittedBytes( const Heap& rHeap )
	{
		return rHeap.m_pSegment == nullptr ? 0 : static_cast<uint32_t>( rHeap.m_pSegment->getCommittedBytes() );
	}

	template <typename Heap>
	static uint32_t getAllocatedBlockBytes( const Heap& rHeap )
	{
		return rHeap.m_nAllocatedBlockBytes + rHeap.m_SmallHeap.getAllocatedSlotBytes();
	}

	template <typename Heap>
	static bool enableExternalFreeHeaders( Heap& rHeap )
	{
		return rHeap.m_pSegment != nullptr && rHeap.m_ExternalHeaders.enable( rHeap.m_pSegment );
	}

	template <typename Heap>
	static void *allocateBlock( Heap& rHeap, uint32_t nOffset, uint32_t nUsed, uint32_t nUserOffset, uint32_t nClass )
	{
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		const uint32_t nOldSize = SIRHeapBlock::size( pBlock );
		const uint32_t nSparse = pBlock->nSizeAndFlags & SIRHeapBlock::Sparse;
		if ( nSparse != 0 && !ensureAllocationBacked( rHeap, nOffset, nUsed, nOldSize ) ) {
			return nullptr;
		}
		rHeap.removeSelectedFree( nOffset, nClass );
		pBlock = rHeap.m_ExternalHeaders.materialize( nOffset, reinterpret_cast<SIRHeapBlockDescriptor *>( rHeap.m_pBase + nOffset ) );
		if ( nOldSize - nUsed >= SIRHeapBlock::MINIMUM ) {
			const uint32_t nRemainder = nOffset + nUsed;
			SIRHeapBlockDescriptor *pRemainder = rHeap.block( nRemainder );
			pRemainder->nPreviousPhysicalBytes = nUsed;
			pRemainder->nSizeAndFlags = ( nOldSize - nUsed ) | nSparse;
			rHeap.insertFree( nRemainder );
			if ( rHeap.m_nLastBlock == nOffset ) {
				rHeap.m_nLastBlock = nRemainder;
			}
			pBlock->nSizeAndFlags = nUsed;
			rHeap.updateNextPrev( nRemainder );
		} else {
			pBlock->nSizeAndFlags = nOldSize;
		}
		pBlock->nPreviousFreeOffset = nUserOffset - nOffset;
		std::memcpy( rHeap.m_pBase + nUserOffset - 4, &nOffset, 4 );
		rHeap.m_nAllocatedBlockBytes += SIRHeapBlock::size( pBlock );
		++rHeap.m_nAllocationCount;
		return rHeap.m_pBase + nUserOffset;
	}
};
#endif // __SIR_BOUNDARYHEAPOPS_H__
