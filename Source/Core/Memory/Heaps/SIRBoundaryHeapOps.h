// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_BOUNDARY_HEAP_OPS_H__
#define __SIR_BOUNDARY_HEAP_OPS_H__
#include <Core/SIRPCH.h>
#include <Core/Algorithms/SIRArithmeticOps.h>
#include <Core/Math/SIRMath.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Memory/Heaps/SIRHeapBlock.h>
#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>

// Physical boundary-tag operations shared by the free-list and TLSF heaps.
// Heap-specific bin selection and mutable storage remain in the owning heap.
class SIRBoundaryHeapOps final
{
public:
	template <typename Heap>
	static bool init(
		Heap& rHeap,
		SIRMemorySegment *pSegment,
		uint32_t nCommitIncrementBytes,
		uint32_t nSmallReserveBytes,
		const SIRSmallBlockHeapConfig& config
	)
	{
		if ( rHeap.m_pSegment != nullptr || pSegment == nullptr || pSegment->getReservedBytes() >= UINT32_MAX - 15 ||
			 pSegment->getReservedBytes() < SIRHeapBlock::MINIMUM ) {
			return false;
		}
		uint64_t nIncrement = 0;
		if ( !SIRArithmeticOps::roundUpMultiple(
				 nCommitIncrementBytes != 0 ? nCommitIncrementBytes : pSegment->getPageSize(), pSegment->getPageSize(), &nIncrement
			 ) ) {
			return false;
		}
		if ( nIncrement > UINT32_MAX ) {
			return false;
		}
		rHeap.m_bSparse = false;
		const uint32_t nUsable = rHeap.m_SmallHeap.init( pSegment, nSmallReserveBytes, config );
		if ( nUsable == 0 ) {
			return false;
		}
		rHeap.m_pSegment = pSegment;
		rHeap.m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
		rHeap.m_nCapacityBytes = nUsable;
		rHeap.m_nPageSize = pSegment->getPageSize();
		rHeap.m_nIncrementBytes = static_cast<uint32_t>( nIncrement );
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
		if ( nRounded > rHeap.m_nCapacityBytes ) {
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
	static void flushPending( Heap& rHeap )
	{
		if ( rHeap.m_nPendingOffset == SIRHeapBlock::NONE ) {
			return;
		}
		uint32_t nOffset = rHeap.m_nPendingOffset;
		rHeap.m_nPendingOffset = SIRHeapBlock::NONE;
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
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
		if ( rHeap.m_nPendingOffset != SIRHeapBlock::NONE ) {
			SIRHeapBlockDescriptor *pPending = rHeap.block( rHeap.m_nPendingOffset );
			if ( nAlignment <= 16 && SIRHeapBlock::size( pPending ) == nWorst && pPending->nPreviousFreeOffset == 16 ) {
				void *pMemory = rHeap.m_pBase + rHeap.m_nPendingOffset + 16;
				rHeap.m_nPendingOffset = SIRHeapBlock::NONE;
				rHeap.m_nAllocatedBlockBytes += nWorst;
				++rHeap.m_nAllocationCount;
				return { pMemory, 0 };
			}
			rHeap.flushPending();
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
		rHeap.m_nCapacityBytes = rHeap.m_SmallHeap.init( rHeap.m_pSegment, 0 );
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
	static bool grow( Heap& rHeap, uint32_t nMinimumBytes )
	{
		const uint32_t nTailFree = rHeap.m_nLastBlock != SIRHeapBlock::NONE && SIRHeapBlock::isFree( rHeap.block( rHeap.m_nLastBlock ) )
									   ? SIRHeapBlock::size( rHeap.block( rHeap.m_nLastBlock ) )
									   : 0;
		uint64_t nRequired = nMinimumBytes > nTailFree ? nMinimumBytes - nTailFree : rHeap.m_nPageSize;
		const uint32_t nOld = rHeap.m_nCommittedBytes;
		if ( nRequired > rHeap.m_nCapacityBytes - nOld ) {
			return false;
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
	static bool free( Heap& rHeap, void *pMemory )
	{
		if ( rHeap.m_pSegment == nullptr || pMemory == nullptr ) {
			return false;
		}
		if ( rHeap.m_SmallHeap.owns( pMemory ) ) {
			return rHeap.m_SmallHeap.free( pMemory ) != 0;
		}
		if ( rHeap.m_nAllocationCount == 0 ) {
			return false;
		}
		const uintptr_t nBase = reinterpret_cast<uintptr_t>( rHeap.m_pBase );
		const uintptr_t nUser = reinterpret_cast<uintptr_t>( pMemory );
		if ( nUser < nBase + 16 || nUser >= nBase + rHeap.m_nCommittedBytes || ( nUser & 15 ) != 0 ) {
			return false;
		}
		if ( rHeap.m_bSparse && !rHeap.m_pSegment->isPageCommitted( ( nUser - nBase - 4 ) / rHeap.m_nPageSize ) ) {
			return false;
		}
		uint32_t nOffset = SIRHeapBlock::NONE;
		std::memcpy( &nOffset, rHeap.m_pBase + ( nUser - nBase ) - 4, 4 );
		if ( nOffset % 16 != 0 || nOffset >= rHeap.m_nCommittedBytes - 16 || nOffset == rHeap.m_nPendingOffset ) {
			return false;
		}
		if ( rHeap.m_bSparse && !rHeap.m_pSegment->isPageCommitted( nOffset / rHeap.m_nPageSize ) ) {
			return false;
		}
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		const uint32_t nSize = SIRHeapBlock::size( pBlock );
		if ( SIRHeapBlock::isFree( pBlock ) || nSize < SIRHeapBlock::MINIMUM || nSize > rHeap.m_nCommittedBytes - nOffset ||
			 nOffset + pBlock->nPreviousFreeOffset != nUser - nBase ) {
			return false;
		}
		rHeap.flushPending();
		rHeap.m_nAllocatedBlockBytes -= nSize;
		--rHeap.m_nAllocationCount;
		rHeap.m_nPendingOffset = nOffset;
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
		if ( rHeap.m_nAllocationCount == 0 ) {
			return 0;
		}
		const uintptr_t nBase = reinterpret_cast<uintptr_t>( rHeap.m_pBase );
		const uintptr_t nUser = reinterpret_cast<uintptr_t>( pMemory );
		if ( nUser < nBase + SIRHeapBlock::HEADER || nUser >= nBase + rHeap.m_nCommittedBytes || ( nUser & 15 ) != 0 ) {
			return 0;
		}
		if ( rHeap.m_bSparse && !rHeap.m_pSegment->isPageCommitted( ( nUser - nBase - 4 ) / rHeap.m_nPageSize ) ) {
			return 0;
		}
		uint32_t nOffset = SIRHeapBlock::NONE;
		std::memcpy( &nOffset, rHeap.m_pBase + ( nUser - nBase ) - 4, sizeof( nOffset ) );
		if ( ( nOffset & 15 ) != 0 || nOffset > rHeap.m_nCommittedBytes - SIRHeapBlock::HEADER || nOffset == rHeap.m_nPendingOffset ) {
			return 0;
		}
		if ( rHeap.m_bSparse && !rHeap.m_pSegment->isPageCommitted( nOffset / rHeap.m_nPageSize ) ) {
			return 0;
		}
		const SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		const uint32_t nSize = SIRHeapBlock::size( pBlock );
		const uint32_t nUserOffset = static_cast<uint32_t>( nUser - nBase );
		if ( SIRHeapBlock::isFree( pBlock ) || nSize < SIRHeapBlock::MINIMUM || nSize > rHeap.m_nCommittedBytes - nOffset ||
			 nOffset + pBlock->nPreviousFreeOffset != nUserOffset || nUserOffset >= nOffset + nSize ) {
			return 0;
		}
		return nOffset + nSize - nUserOffset;
	}

	template <typename Heap>
	static bool resizeInPlace( Heap& rHeap, void *pMemory, uint32_t nBytes )
	{
		const uint32_t nOldCapacity = rHeap.getUsableSize( pMemory );
		if ( nBytes == 0 || nOldCapacity == 0 ) {
			return false;
		}
		if ( rHeap.m_SmallHeap.owns( pMemory ) ) {
			return nBytes <= nOldCapacity;
		}
		rHeap.flushPending();
		const uint32_t nUser = static_cast<uint32_t>( static_cast<uint8_t *>( pMemory ) - rHeap.m_pBase );
		uint32_t nOffset = 0;
		std::memcpy( &nOffset, rHeap.m_pBase + nUser - 4, sizeof( nOffset ) );
		SIRHeapBlockDescriptor *pBlock = rHeap.block( nOffset );
		const uint32_t nOld = SIRHeapBlock::size( pBlock );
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
			if ( !SIRHeapBlock::backAllocation( rHeap.m_pSegment, nAfter, nUsed - nOld, nAvailable - nOld, rHeap.m_nPageSize ) ) {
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
					return false;
				}
				if ( rHeap.m_ExternalHeaders.canEvacuate( nOffset, nSize ) ) {
					entry.nSizeAndFlags |= SIRHeapBlock::Sparse;
					if ( !rHeap.m_ExternalHeaders.evacuate( nOffset, nSize, entry ) ) {
						rHeap.m_bSparse = true;
						return false;
					}
					rHeap.m_bSparse = true;
				} else {
					rHeap.m_bSparse |= ( entry.nSizeAndFlags & SIRHeapBlock::Sparse ) != 0;
				}
			}
			nOffset += nSize;
		}
		if ( rHeap.m_nLastBlock == SIRHeapBlock::NONE || !SIRHeapBlock::isFree( rHeap.block( rHeap.m_nLastBlock ) ) ) {
			return true;
		}
		const uint32_t nStart = rHeap.m_nLastBlock;
		uint64_t nKeep = 0;
		const uint64_t nKeepStart = nStart % rHeap.m_nPageSize == 0 ? nStart : static_cast<uint64_t>( nStart ) + SIRHeapBlock::MINIMUM;
		if ( !SIRArithmeticOps::alignAddress( nKeepStart, rHeap.m_nPageSize, &nKeep ) ) {
			return false;
		}
		if ( nKeep >= rHeap.m_nCommittedBytes ) {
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
		if ( rHeap.m_nCommittedBytes == 0 ) {
			rHeap.m_bSparse = false;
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
		rHeap.m_ExternalHeaders.reset();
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
		if ( nSparse != 0 && !SIRHeapBlock::backAllocation( rHeap.m_pSegment, nOffset, nUsed, nOldSize, rHeap.m_nPageSize ) ) {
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
#endif // __SIR_BOUNDARY_HEAP_OPS_H__
