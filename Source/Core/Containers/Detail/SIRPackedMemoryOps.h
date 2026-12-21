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

#ifndef __SIR_PACKEDMEMORYOPS_H__
#define __SIR_PACKEDMEMORYOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>
#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRBitWords.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Containers/Detail/SIRSegmentedOps.h>

class SIRPackedMemoryOps final
{
public:
	template <typename Before>
	static uint32_t lower_bound_word( uint64_t nOccupied, uint32_t iWordBase, uint32_t iEnd, const Before& rBefore )
	{
		if ( nOccupied == UINT64_MAX ) {
			uint32_t iFirst = iWordBase;
			uint32_t nCount = 64;
			while ( nCount != 0 ) {
				const uint32_t nHalf = nCount / 2;
				const uint32_t iMid = iFirst + nHalf;
				if ( rBefore( iMid ) ) {
					iFirst = iMid + 1;
					nCount -= nHalf + 1;
				} else {
					nCount = nHalf;
				}
			}
			return iFirst;
		}
		SIRSIMDKernelTable& rKernels = SIRSIMD::getBitManipulationKernels();
		if ( rKernels.getBackend() != SIRSIMDBackend::BMI2 ) {
			while ( nOccupied != 0 ) {
				const uint32_t iSlot = iWordBase + SIRBitOps::firstBit( nOccupied );
				if ( !rBefore( iSlot ) ) {
					return iSlot;
				}
				nOccupied &= nOccupied - 1;
			}
			return iEnd;
		}
		uint32_t iRank = 0;
		uint32_t nCount = SIRBitOps::nativeCount( nOccupied );
		const uint32_t nTotal = nCount;
		while ( nCount != 0 ) {
			const uint32_t nHalf = nCount / 2;
			const uint32_t iMid = iRank + nHalf;
			const uint32_t iSlot = iWordBase + rKernels.selectSetBit( nOccupied, iMid );
			if ( rBefore( iSlot ) ) {
				iRank = iMid + 1;
				nCount -= nHalf + 1;
			} else {
				nCount = nHalf;
			}
		}
		return iRank == nTotal ? iEnd : iWordBase + rKernels.selectSetBit( nOccupied, iRank );
	}

	// Resolve an arbitrary subrange within a single occupancy word. Unlike
	// a physical binary search, this never visits unconstructed gap slots.
	template <typename Slots, typename Before>
	static uint32_t lower_bound_single_word( const Slots& rSlots, uint32_t iFirst, uint32_t iEnd, const Before& rBefore )
	{
		if ( iFirst == iEnd ) {
			return iEnd;
		}
		const uint32_t iWord = iFirst >> 6;
		const uint32_t iBase = iWord << 6;
		const uint64_t nMask = ( UINT64_MAX << ( iFirst & 63u ) ) & ( UINT64_MAX >> ( 63u - ( ( iEnd - 1 ) & 63u ) ) );
		return lower_bound_word( rSlots.occupied()[iWord] & nMask, iBase, iEnd, rBefore );
	}

	template <bool PREVIOUS_FIRST, typename Slots, typename Before>
	static uint32_t lower_bound_range( const Slots& rSlots, uint32_t iLo, uint32_t iHi, const Before& rBefore )
	{
		while ( iLo < iHi ) {
			const uint32_t iMid = iLo + ( iHi - iLo ) / 2;
			uint32_t iProbe = iMid;
			if constexpr ( PREVIOUS_FIRST ) {
				if ( !rSlots.has_value( iMid ) ) {
					iProbe = SIRBitWords::find_previous( rSlots.occupied(), iLo, iMid, true );
					if ( iProbe == UINT32_MAX ) {
						iProbe = SIRBitWords::find_next( rSlots.occupied(), iMid + 1, iHi, true );
						if ( iProbe == iHi ) {
							return iLo;
						}
					}
				}
			} else {
				iProbe = rSlots.next_occupied( iMid );
				if ( iProbe >= iHi ) {
					iHi = iMid;
					continue;
				}
			}
			const bool bBefore = rBefore( iProbe );
			iLo = bBefore ? iProbe + 1 : iLo;
			iHi = bBefore ? iHi : iProbe;
		}
		return iLo;
	}

	template <typename Before>
	static uint32_t lower_bound_gap_word( uint64_t nOccupied, uint32_t iWordBase, uint32_t iEnd, const Before& rBefore )
	{
		const uint32_t iGreater = lower_bound_word( nOccupied, iWordBase, iEnd, rBefore );
		const uint32_t nBelow = iGreater - iWordBase;
		if ( nBelow == 0 ) {
			return iWordBase;
		}
		const uint64_t nBelowMask = nBelow == 64 ? UINT64_MAX : ( uint64_t( 1 ) << nBelow ) - 1;
		const uint64_t nPrevious = nOccupied & nBelowMask;
		return nPrevious == 0 ? iWordBase : iWordBase + SIRBitOps::lastBit( nPrevious ) + 1;
	}

	struct Gap
	{
		uint32_t iLeft;
		uint32_t iRight;
		bool bUseLeft;
	};

	struct ChangedRange
	{
		uint32_t iFirst;
		uint32_t iLast;
	};

	// Bounded local density repair before opening a distant gap. The smallest
	// ancestor window with 25% slack is redistributed with the incoming entry
	// included. Outside slots and their logical order remain untouched.
	struct LocalInsert
	{
		uint32_t iTarget;
		uint32_t iVacant;
		ChangedRange range;
	};

	static constexpr bool needs_local_repair( const LocalInsert& rInsert ) noexcept
	{
		const uint32_t nDistance = rInsert.iTarget > rInsert.iVacant ? rInsert.iTarget - rInsert.iVacant : rInsert.iVacant - rInsert.iTarget;
		return nDistance >= 64;
	}

	template <bool CACHE_KEYS, typename KeyOf, typename Slots, typename Keys, typename Entry>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline, cold ) )
#endif
	static bool
	try_insert_local( Slots& rSlots, Keys& rKeys, Entry& rEntry, LocalInsert& rInsert ) noexcept
	{
		constexpr uint32_t MIN_WINDOW = 128;
		constexpr uint32_t MAX_WINDOW = 1024;
		if ( !needs_local_repair( rInsert ) ) {
			return false;
		}
		const uint32_t nCapacity = rSlots.size();
		const uint32_t iAnchor = rInsert.iTarget == nCapacity ? nCapacity - 1 : rInsert.iTarget;
		for ( uint32_t nWindow = MIN_WINDOW; nWindow <= MAX_WINDOW; nWindow *= 2 ) {
			const uint32_t iBegin = iAnchor & ~( nWindow - 1 );
			const uint32_t nExtent = SIRSegmentedOps::run_length( nWindow, nCapacity - iBegin );
			if ( nExtent < MIN_WINDOW ) {
				continue;
			}
			const uint32_t iEnd = iBegin + nExtent;
			const uint32_t nCount = count_occupied( rSlots.occupied(), iBegin, iEnd );
			if ( nCount + 1 > nExtent - nExtent / 4 ) {
				continue;
			}
			const uint32_t nBefore = count_occupied( rSlots.occupied(), iBegin, rInsert.iTarget );
			uint32_t iWrite = iBegin;
			for ( uint32_t iSlot = rSlots.next_occupied( iBegin ); iSlot < iEnd; ) {
				const uint32_t iNext = rSlots.next_occupied( iSlot + 1 );
				move_occupied<CACHE_KEYS>( rSlots, rKeys, iSlot, iWrite );
				++iWrite;
				iSlot = iNext;
			}
			for ( uint32_t nRemaining = nCount + 1; nRemaining != 0; --nRemaining ) {
				const uint32_t iRank = nRemaining - 1;
				const uint32_t iDestination = iBegin + iRank * nExtent / ( nCount + 1 );
				if ( iRank == nBefore ) {
					rSlots.construct_at( iDestination, std::move( rEntry ) );
					if constexpr ( CACHE_KEYS ) {
						rKeys.set( iDestination, KeyOf{}( rSlots[iDestination] ) );
					}
					rSlots.mark_occupied( iDestination );
				} else {
					const uint32_t iSource = iBegin + iRank - ( iRank > nBefore ? 1 : 0 );
					move_occupied<CACHE_KEYS>( rSlots, rKeys, iSource, iDestination );
				}
			}
			rInsert.range = { iBegin, iEnd - 1 };
			return true;
		}
		return false;
	}

	template <bool CACHE_KEYS, typename Slots, typename Keys>
	static uint32_t open_gap( Slots& rSlots, Keys& rKeys, uint32_t iTarget, const Gap& rGap )
	{
		if ( rGap.bUseLeft ) {
			rSlots.shift_left( rGap.iLeft, iTarget - 1 );
			if constexpr ( CACHE_KEYS ) {
				rKeys.shift_left( rGap.iLeft, iTarget - 1 );
			}
			return iTarget - 1;
		}
		rSlots.shift_right( iTarget, rGap.iRight );
		if constexpr ( CACHE_KEYS ) {
			rKeys.shift_right( iTarget, rGap.iRight );
		}
		return iTarget;
	}

	template <uint32_t RUN_SIZE, bool CACHE_KEYS, typename T, typename Slots, typename Keys, typename KeyOf>
	static void distribute( Slots& rSlots, Keys& rKeys, const T *pData, uint32_t nCount, const KeyOf& rKeyOf )
	{
		for ( uint32_t iIndex = 0; iIndex < nCount; ) {
			const uint32_t nRun = SIRSegmentedOps::run_length( nCount - iIndex, RUN_SIZE );
			rSlots.construct_range( iIndex * 2, pData + iIndex, nRun );
			if constexpr ( CACHE_KEYS ) {
				for ( uint32_t iKey = 0; iKey < nRun; ++iKey ) {
					rKeys.set( iIndex * 2 + iKey, rKeyOf( pData[iIndex + iKey] ) );
				}
			}
			iIndex += nRun;
		}
	}

	template <bool bPreferLeftOnTie>
	static Gap nearest_gap( const uint64_t *pOccupied, uint32_t iTarget, uint32_t nCapacity ) noexcept
	{
		const uint32_t iLeft = SIRBitWords::find_previous( pOccupied, 0, iTarget, false );
		const uint32_t iRight = SIRBitWords::find_next( pOccupied, iTarget, nCapacity, false );
		const bool bUseLeft =
			iLeft != UINT32_MAX &&
			( iRight == nCapacity || ( bPreferLeftOnTie ? iTarget - iLeft - 1 <= iRight - iTarget : iTarget - iLeft - 1 < iRight - iTarget ) );
		return { iLeft, iRight, bUseLeft };
	}

private:
	// iBegin is word-aligned. The final partial word is masked exactly.
	static uint32_t count_occupied( const uint64_t *pWords, uint32_t iBegin, uint32_t iEnd ) noexcept
	{
		if ( iBegin >= iEnd ) {
			return 0;
		}
		uint32_t nCount = 0;
		const uint32_t iLastWord = iEnd / 64;
		const uint32_t nWords = iLastWord - iBegin / 64;
		if ( nWords != 0 ) {
			nCount = static_cast<uint32_t>( SIRBitWords::count_words( pWords + iBegin / 64, nWords ) );
		}
		if ( iEnd % 64 != 0 ) {
			nCount += SIRBitOps::nativeCount( pWords[iLastWord] & SIRBitWords::mask_tail( iEnd % 64 ) );
		}
		return nCount;
	}

	template <bool CACHE_KEYS, typename Slots, typename Keys>
	static void move_occupied( Slots& rSlots, Keys& rKeys, uint32_t iSource, uint32_t iDestination )
	{
		if ( iSource == iDestination ) {
			return;
		}
		SIR_ASSERT(
			( rSlots.has_value( iSource ) && !rSlots.has_value( iDestination ) ) &&
			"SIRPackedStorageOps::move_occupied: rSlots.has_value( iSource ) && !rSlots.has_value( iDestination )" );
		rSlots.construct_at( iDestination, std::move( rSlots[iSource] ) );
		if constexpr ( CACHE_KEYS ) {
			rKeys.set( iDestination, rKeys[iSource] );
		}
		rSlots.destroy_at( iSource );
		rSlots.clear_occupied( iSource );
		rSlots.mark_occupied( iDestination );
	}
};

#endif // __SIR_PACKEDMEMORYOPS_H__
