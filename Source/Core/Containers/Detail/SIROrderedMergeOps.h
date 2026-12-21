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

#ifndef __SIR_ORDEREDMERGEOPS_H__
#define __SIR_ORDEREDMERGEOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Algorithms/SIRBitWords.h>

class SIROrderedMergeOps final
{
public:
	// In-place stable difference. The policy owns comparison and any auxiliary
	// plane updates; the caller destroys the unneeded suffix after compaction.
	template <typename Key, typename Policy>
	static uint32_t compact_difference( const Key *pKeys, uint32_t nKeys, uint32_t nEntries, Policy& rPolicy ) noexcept
	{
		uint32_t iWrite = 0;
		uint32_t iKey = 0;
		for ( uint32_t iRead = 0; iRead < nEntries; ++iRead ) {
			const Key& rKey = rPolicy.key( iRead );
			while ( iKey < nKeys && rPolicy.less( pKeys[iKey], rKey ) ) {
				++iKey;
			}
			if ( iKey < nKeys && !rPolicy.less( rKey, pKeys[iKey] ) ) {
				continue;
			}
			if ( iWrite != iRead ) {
				rPolicy.relocate( iWrite, iRead );
			}
			++iWrite;
		}
		return iWrite;
	}

	template <bool INTERSECTION, typename T>
	static bool merge_unique( SIRVector<T>& rOutput, const SIRVector<T>& rLeft, const SIRVector<T>& rRight )
	{
		uint32_t iLeft = 0;
		uint32_t iRight = 0;
		while ( iLeft < rLeft.size() && iRight < rRight.size() ) {
			const T& rL = rLeft[iLeft];
			const T& rR = rRight[iRight];
			const bool bLeft = rL <= rR;
			const bool bRight = rR <= rL;
			if ( !INTERSECTION || ( bLeft && bRight ) ) {
				const bool eResult = rOutput.emplace_back( bLeft ? rL : rR );
				if ( !eResult ) {
					return eResult;
				}
			}
			iLeft += bLeft;
			iRight += bRight;
		}
		if constexpr ( !INTERSECTION ) {
			if ( iLeft < rLeft.size() ) {
				const bool eResult = append_range( rOutput, rLeft.data() + iLeft, rLeft.size() - iLeft );
				if ( !eResult ) {
					return eResult;
				}
			}
			if ( iRight < rRight.size() ) {
				return append_range( rOutput, rRight.data() + iRight, rRight.size() - iRight );
			}
		}
		return true;
	}

	template <typename T>
	static bool append_range( SIRVector<T>& rOutput, const T *pData, uint32_t nCount )
	{
		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			return rOutput.append_range( pData, nCount );
		}
		for ( uint32_t i = 0; i < nCount; ++i ) {
			const bool eResult = rOutput.emplace_back( pData[i] );
			if ( !eResult ) {
				return eResult;
			}
		}
		return true;
	}

	template <typename T>
	struct RunCursor
	{
		const T *pData;
		uint32_t nCount;
		uint32_t iNext;
	};

	template <bool REJECT_EQUAL, typename T, typename Less>
	static bool merge_run( SIRVector<T>& rOutput, RunCursor<T> old, RunCursor<T>& rIncoming, const Less& rLess )
	{
		while ( old.iNext < old.nCount && rIncoming.iNext < rIncoming.nCount ) {
			const T& rOld = old.pData[old.iNext];
			const T& rNew = rIncoming.pData[rIncoming.iNext];
			const bool bNewBefore = rLess( rNew, rOld );
			if constexpr ( REJECT_EQUAL ) {
				if ( !bNewBefore && !rLess( rOld, rNew ) ) {
					return false;
				}
			}
			bool eResult;
			if ( bNewBefore ) {
				const uint32_t iEnd = SIRAlgorithms::boundRange( rIncoming.pData, rIncoming.iNext + 1, rIncoming.nCount, rOld, rLess );
				eResult = append_range( rOutput, rIncoming.pData + rIncoming.iNext, iEnd - rIncoming.iNext );
				rIncoming.iNext = iEnd;
			} else {
				uint32_t iEnd;
				if constexpr ( REJECT_EQUAL ) {
					iEnd = SIRAlgorithms::boundRange( old.pData, old.iNext + 1, old.nCount, rNew, rLess );
				} else {
					iEnd = SIRAlgorithms::boundRange( old.pData, old.iNext + 1, old.nCount, rNew, SIRAlgorithms::UpperBefore<T, Less>{ rLess } );
				}
				eResult = append_range( rOutput, old.pData + old.iNext, iEnd - old.iNext );
				old.iNext = iEnd;
			}
			if ( !eResult ) {
				return eResult;
			}
		}
		if ( old.iNext < old.nCount ) {
			return append_range( rOutput, old.pData + old.iNext, old.nCount - old.iNext );
		}
		return true;
	}

	template <typename T, typename Storage, typename Less>
	static bool merge_disjoint( SIRVector<T>& rOutput, const Storage& rLeft, const T *pRight, uint32_t nRight, const Less& rLess )
	{
		RunCursor<T> incoming{ pRight, nRight, 0 };
		const bool eResult = merge_run<true>( rOutput, RunCursor<T>{ rLeft.data(), rLeft.size(), 0 }, incoming, rLess );
		if ( !eResult ) {
			return eResult;
		}
		if ( incoming.iNext != incoming.nCount ) {
			return append_range( rOutput, incoming.pData + incoming.iNext, incoming.nCount - incoming.iNext );
		}
		return true;
	}

	template <bool REJECT_EQUAL, typename T, typename Slots, typename Less>
	static bool merge_occupied( SIRVector<T>& rOutput, const Slots& rSlots, const T *pIncoming, uint32_t nCount, const Less& rLess )
	{
		SIROrderedMergeOps::RunCursor<T> incoming{ pIncoming, nCount, 0 };
		uint32_t iOld = rSlots.next_occupied( 0 );
		while ( iOld < rSlots.size() ) {
			const uint32_t iRunEnd = SIRBitWords::find_next( rSlots.occupied(), iOld, rSlots.size(), false );
			const bool eResult =
				SIROrderedMergeOps::merge_run<REJECT_EQUAL>( rOutput, SIROrderedMergeOps::RunCursor<T>{ rSlots.data(), iRunEnd, iOld }, incoming, rLess );
			if ( !eResult ) {
				return eResult;
			}
			iOld = rSlots.next_occupied( iRunEnd );
		}
		if ( incoming.iNext < nCount ) {
			return SIROrderedMergeOps::append_range( rOutput, pIncoming + incoming.iNext, nCount - incoming.iNext );
		}
		return true;
	}
};

#endif // __SIR_ORDEREDMERGEOPS_H__
