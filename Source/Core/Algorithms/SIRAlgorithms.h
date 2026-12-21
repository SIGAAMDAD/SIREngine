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

#ifndef __SIR_ALGORITHMS_H__
#define __SIR_ALGORITHMS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/SIMD/SIRSIMD.h>

#include <Core/Platform/SIRCompiler.h>
#include <stddef.h>
#include <type_traits>
#include <functional>
#include <algorithm>
#include <utility>
#include <string.h>

template <typename T>
class SIRPriorityLess
{
public:
	bool operator()( const T& left, const T& right ) const noexcept( noexcept( left < right ) )
	{
		return left < right;
	}
};

class SIRAlgorithms final
{
public:
	template <typename T>
	static bool replaceSentinel( T& rSlot, T nValue, T nInvalid, uint32_t& rCount ) noexcept
	{
		const bool bMapped = rSlot != nInvalid;
		rSlot = nValue;
		rCount += uint32_t( nValue != nInvalid ) - uint32_t( bMapped );
		return bMapped;
	}

	template <typename T>
	static uint32_t replaceSentinelRange( T *pSlots, const T *pValues, size_t nCount, T nInvalid, uint32_t nMapped ) noexcept
	{
		for ( size_t i = 0; i < nCount; ++i ) {
			replaceSentinel( pSlots[i], pValues[i], nInvalid, nMapped );
		}
		return nMapped;
	}

	template <typename T, typename Less>
	struct UpperBefore
	{
		const Less& rLess;

		bool operator()( const T& rLeft, const T& rRight ) const
		{
			return !rLess( rRight, rLeft );
		}
	};

	template <typename T, typename Key, typename Before>
	static uint32_t boundRange( const T *pData, uint32_t iFirst, uint32_t iLast, const Key& rKey, const Before& rBefore )
	{
		if ( iFirst >= iLast ) {
			return iFirst;
		}
		uint32_t nCount = iLast - iFirst;
		const T *pFirst = pData + iFirst;
		while ( nCount != 0 ) {
			const uint32_t nHalf = nCount / 2;
			const T *pMiddle = pFirst + nHalf;
			if ( rBefore( *pMiddle, rKey ) ) {
				pFirst = pMiddle + 1;
				nCount -= nHalf + 1;
			} else {
				nCount = nHalf;
			}
		}
		return static_cast<uint32_t>( pFirst - pData );
	}

	template <typename Key>
	struct DirectLess
	{
		bool operator()( const Key& rLeft, const Key& rRight ) const
		{
			return rLeft < rRight;
		}
	};

	template <typename Key>
	struct DirectLessEqual
	{
		bool operator()( const Key& rLeft, const Key& rRight ) const
		{
			return rLeft <= rRight;
		}
	};

	template <typename Record, typename Key, Key Record::*Member, typename Less>
	struct MemberLess
	{
		const Less& rLess;

		bool operator()( const Record& rRecord, const Key& rKey ) const
		{
			return rLess( rRecord.*Member, rKey );
		}
	};

	// Sorted record plane, selected member key; same lower-bound contract as
	// scalar key planes. No allocation or comparison type erasure.
	template <typename Record, typename Key, Key Record::*Member>
	static uint32_t lowerBoundMember( const Record *pRecords, uint32_t nCount, Key nKey ) noexcept
	{
		return boundPower2( pRecords, nCount, nKey, MemberLess<Record, Key, Member, DirectLess<Key>>{ DirectLess<Key>{} } );
	}

	template <typename T, typename Key, typename Before>
	static SIR_FORCEINLINE uint32_t boundPower2( const T *pData, uint32_t nCount, const Key& rKey, const Before& rBefore )
	{
		if ( nCount == 0 ) {
			return 0;
		}
		const T *pFirst = pData;
		while ( nCount > 1 ) {
			const uint32_t nHalf = nCount / 2;
			pFirst = rBefore( pFirst[nHalf - 1], rKey ) ? pFirst + nHalf : pFirst;
			nCount -= nHalf;
		}
		return static_cast<uint32_t>( pFirst - pData ) + rBefore( *pFirst, rKey );
	}

	// Numeric keys use a fixed-trip-count lower bound.
	template <typename Key, typename Less>
	static uint32_t lowerBoundPower2( const Key *pKeys, uint32_t nCount, const Key& rKey, const Less& rLess )
	{
		if constexpr ( std::is_arithmetic<Key>::value && std::is_same<Less, std::less<Key>>::value ) {
			return boundPower2( pKeys, nCount, rKey, rLess );
		}
		return boundRange( pKeys, 0, nCount, rKey, rLess );
	}

	// At most eight initialized numeric keys. The overlapping 4-lane
	// loads are combined into one rank mask, without reading padding.
	template <typename Key>
	static SIR_FORCEINLINE uint32_t lowerBoundSmall8( const Key *pKeys, uint32_t nCount, Key nKey ) noexcept
	{
		static_assert( sizeof( Key ) == 4 && std::is_integral<Key>::value, "Requires 32-bit integer keys" );
		return SIRSIMD::getKernels().lowerBound32( { pKeys, nCount, sizeof( Key ), std::is_signed<Key>::value }, uint32_t( nKey ) );
	}

	// Narrow the sorted range without branches on key values, then rank one
	// fully live 32-key window. Tail overlap keeps every load inside the array.
	template <typename Key, typename Less>
	static SIR_FORCEINLINE uint32_t lowerBoundBlocked32( const Key *pKeys, uint32_t nCount, Key nKey, const Less& rLess )
	{
		if constexpr ( sizeof( Key ) == 4 && std::is_integral<Key>::value && std::is_same<Less, std::less<Key>>::value ) {
			if ( nCount >= 32 ) {
				const Key *pFirst = pKeys;
				uint32_t nRemaining = nCount;
				while ( nRemaining > 32 ) {
					const uint32_t nHalf = nRemaining / 2;
					pFirst = rLess( pFirst[nHalf - 1], nKey ) ? pFirst + nHalf : pFirst;
					nRemaining -= nHalf;
				}
				const Key *pLastWindow = pKeys + nCount - 32;
				pFirst = pFirst < pLastWindow ? pFirst : pLastWindow;
				return uint32_t( pFirst - pKeys ) +
					   SIRSIMD::getKernels().lowerBound32( { pFirst, 32, sizeof( Key ), std::is_signed<Key>::value }, uint32_t( nKey ) );
			}
		}
		return boundPower2( pKeys, nCount, nKey, rLess );
	}

	// Shared ordered lower bound: comparator and layout remain caller-owned.
	template <typename T, typename Less>
	static uint32_t lowerBoundOrdered( const T *pKeys, uint32_t nCount, const T& value, const Less& rLess )
	{
		if constexpr ( ( std::is_same<T, uint32_t>::value || std::is_same<T, int32_t>::value ) && std::is_same<Less, std::less<T>>::value ) {
			if ( nCount <= 32 ) {
				return SIRSIMD::getKernels().lowerBound32( { pKeys, nCount, sizeof( T ), std::is_signed<T>::value }, uint32_t( value ) );
			}
		}
		return boundRange( pKeys, 0, nCount, value, rLess );
	}

	// Preserve the first matching edge, including duplicates. Process four
	// destinations together; do not examine payloads of arbitrary object types.
	template <typename Edge>
	static uint32_t findDestination( const Edge *pEdges, uint32_t nCount, uint32_t nKey ) noexcept
	{
		if constexpr ( std::is_standard_layout<Edge>::value && std::is_trivially_copyable<Edge>::value && sizeof( Edge ) == 8 ) {
			if constexpr ( offsetof( Edge, nDestination ) == 0 ) {
				return SIRSIMD::getKernels().findProjected32( { pEdges, nCount, sizeof( Edge ), false }, nKey );
			}
		}
		return findProjectedU32<Edge, &Edge::nDestination>( pEdges, nCount, nKey );
	}

	template <typename Record, uint32_t Record::*Member>
	static uint32_t findProjectedU32( const Record *pRecords, uint32_t nCount, uint32_t nKey ) noexcept
	{
		uint32_t i = 0;
		if ( nCount >= 4 ) {
			for ( ; nCount - i >= 4; i += 4 ) {
				const uint32_t szKeys[4] = { uint32_t( pRecords[i].*Member ),
					uint32_t( pRecords[i + 1].*Member ),
					uint32_t( pRecords[i + 2].*Member ),
					uint32_t( pRecords[i + 3].*Member ) };
				const uint32_t nMask = SIRSIMDInline::matchU32Mask4( szKeys, nKey );
				if ( nMask != 0 ) {
					return i + SIRBitOps::firstBit32( nMask );
				}
			}
		}
		for ( ; i < nCount; ++i ) {
			if ( pRecords[i].*Member == nKey ) {
				return i;
			}
		}
		return nCount;
	}

	template <typename Record, int32_t Record::*Member>
	static uint32_t findProjectedI32( const Record *pRecords, uint32_t nCount, int32_t nKey ) noexcept
	{
		uint32_t i = 0;
		if ( nCount >= 4 ) {
			for ( ; nCount - i >= 4; i += 4 ) {
				const uint32_t szKeys[4] = { uint32_t( pRecords[i].*Member ),
					uint32_t( pRecords[i + 1].*Member ),
					uint32_t( pRecords[i + 2].*Member ),
					uint32_t( pRecords[i + 3].*Member ) };
				const uint32_t nMask = SIRSIMDInline::matchU32Mask4( szKeys, uint32_t( nKey ) );
				if ( nMask != 0 ) {
					return i + SIRBitOps::firstBit32( nMask );
				}
			}
		}
		for ( ; i < nCount; ++i ) {
			if ( pRecords[i].*Member == nKey ) {
				return i;
			}
		}
		return nCount;
	}

	static uint32_t findU32( const uint32_t *pKeys, uint32_t nCount, uint32_t nKey ) noexcept
	{
		if ( nCount == 0 ) {
			return 0;
		}
		const uint32_t i = SIRSIMD::getSearchKernels().findU32( pKeys, nCount, nKey );
		return i == UINT32_MAX ? nCount : i;
	}

	template <typename Key>
	static uint32_t lowerBoundScalar( const Key *pKeys, uint32_t nCount, const Key& rKey ) noexcept
	{
		return boundRange( pKeys, 0, nCount, rKey, DirectLess<Key>{} );
	}

	template <typename Key>
	static uint32_t upperBoundScalar( const Key *pKeys, uint32_t nCount, Key nKey ) noexcept
	{
		return boundRange( pKeys, 0, nCount, nKey, DirectLessEqual<Key>{} );
	}

	template <typename Record, typename Key, Key Record::*Member>
	static uint32_t upperBoundMember( const Record *pRecords, uint32_t nCount, Key nKey ) noexcept
	{
		return boundRange( pRecords, 0, nCount, nKey, MemberLess<Record, Key, Member, DirectLessEqual<Key>>{ DirectLessEqual<Key>{} } );
	}

	static uint32_t lowerBoundU32( const uint32_t *pKeys, uint32_t nCount, uint32_t nKey ) noexcept
	{
		return lowerBoundScalar( pKeys, nCount, nKey );
	}

	template <typename T>
	static void compactEight( T *pOutput, const T *pInput, uint32_t nMask ) noexcept
	{
		static_assert( std::is_integral<T>::value && sizeof( T ) == 4, "Compaction requires 32-bit integral lanes" );
		SIRSIMD::getPackingKernels().compactEight( reinterpret_cast<uint32_t *>( pOutput ), reinterpret_cast<const uint32_t *>( pInput ), nMask );
	}

	template <typename T>
	static void replaceWithLast( T *pDestination, T *pLast ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Swap erase requires nothrow move assignment" );
		if constexpr ( std::is_scalar<T>::value && !std::is_volatile<T>::value ) {
			*pDestination = *pLast;
		} else if ( pDestination != pLast ) {
			*pDestination = std::move( *pLast );
		}
	}

	template <typename T>
	static void fill( T *pData, size_t nCount, const T& rValue ) noexcept( std::is_nothrow_copy_assignable<T>::value )
	{
		if ( nCount == 0 ) {
			return;
		}
		if constexpr ( std::is_integral<T>::value && std::is_trivially_copyable<T>::value ) {
			if ( rValue == T( 0 ) ) {
				memset( pData, 0, nCount * sizeof( T ) );
				return;
			}
			if constexpr ( sizeof( T ) == 1 ) {
				const unsigned char nByte = static_cast<unsigned char>( rValue );
				memset( pData, nByte, nCount );
				return;
			}
		}

		for ( size_t iIndex = 0; iIndex < nCount; ++iIndex ) {
			pData[iIndex] = rValue;
		}
	}

	template <typename T>
	static void swap( T& rLeft, T& rRight ) noexcept( std::is_nothrow_swappable<T>::value )
	{
		std::swap( rLeft, rRight );
	}

	template <typename T>
	static void swap( T *pLeft, T *pRight, size_t nCount ) noexcept( std::is_nothrow_swappable<T>::value )
	{
		using std::swap;
		for ( size_t i = 0; i < nCount; ++i ) {
			swap( pLeft[i], pRight[i] );
		}
	}

	template <typename T, typename Less = std::less<T>>
	static void sort( T *pData, size_t nCount, Less compare = Less{} )
	{
		if ( nCount > 1 ) {
			std::sort( pData, pData + nCount, compare );
		}
	}

	template <typename T>
	static void copy( T *pDestination, const T *pSource, size_t nCount )
	{
		for ( size_t i = 0; i < nCount; ++i ) {
			pDestination[i] = pSource[i];
		}
	}

	template <typename T>
	static uint32_t find( const T *pData, uint32_t nCount, const T& rValue )
	{
		if constexpr ( std::is_same<T, uint32_t>::value ) {
			if ( nCount >= 8 ) {
				return findU32( pData, nCount, rValue );
			}
		} else if constexpr ( std::is_same<T, uint8_t>::value ) {
			if ( nCount >= 16 ) {
				const uint32_t iFound = SIRSIMD::getKernels().findByte( pData, nCount, rValue );
				return iFound == UINT32_MAX ? nCount : iFound;
			}
		}
		uint32_t i = 0;
		while ( i < nCount && !( pData[i] == rValue ) ) {
			++i;
		}
		return i;
	}

	template <typename T, typename Compare>
	static void siftUp( T *pValues, uint32_t iChild, Compare& rCompare ) noexcept
	{
		if ( iChild == 0 ) {
			return;
		}
		uint32_t iParent = ( iChild - 1 ) / 4;
		if ( !rCompare( pValues[iParent], pValues[iChild] ) ) {
			return;
		}
		T value = std::move( pValues[iChild] );
		do {
			pValues[iChild] = std::move( pValues[iParent] );
			iChild = iParent;
			if ( iChild == 0 ) {
				break;
			}
			iParent = ( iChild - 1 ) / 4;
		} while ( rCompare( pValues[iParent], value ) );
		pValues[iChild] = std::move( value );
	}

	template <typename T, typename Compare>
	static void siftDown( T *pValues, uint32_t nCount, uint32_t iParent, Compare& rCompare ) noexcept
	{
		T value = std::move( pValues[iParent] );
		while ( iParent < nCount / 4 + ( nCount % 4 > 1 ) ) {
			uint32_t iChild = iParent * 4 + 1;
			const uint32_t nChildren = nCount - iChild;
			if ( nChildren >= 4 ) {
				if constexpr ( std::is_arithmetic<T>::value && std::is_same<Compare, SIRPriorityLess<T>>::value ) {
					const T left = pValues[iChild];
					const T leftNext = pValues[iChild + 1];
					const T right = pValues[iChild + 2];
					const T rightNext = pValues[iChild + 3];
					const bool bLeft = left < leftNext;
					const bool bRight = right < rightNext;
					const T bestLeft = bLeft ? leftNext : left;
					const T bestRight = bRight ? rightNext : right;
					const bool bUseRight = bestLeft < bestRight;
					iChild += bUseRight ? 2u + static_cast<uint32_t>( bRight ) : static_cast<uint32_t>( bLeft );
				} else {
					const uint32_t iLeft = iChild + static_cast<uint32_t>( rCompare( pValues[iChild], pValues[iChild + 1] ) );
					const uint32_t iRight = iChild + 2 + static_cast<uint32_t>( rCompare( pValues[iChild + 2], pValues[iChild + 3] ) );
					iChild = rCompare( pValues[iLeft], pValues[iRight] ) ? iRight : iLeft;
				}
			} else {
				for ( uint32_t i = iChild + 1; i < nCount; ++i ) {
					iChild = rCompare( pValues[iChild], pValues[i] ) ? i : iChild;
				}
			}
			if ( !rCompare( value, pValues[iChild] ) ) {
				break;
			}
			pValues[iParent] = std::move( pValues[iChild] );
			iParent = iChild;
		}
		pValues[iParent] = std::move( value );
	}
};
#endif // __SIR_ALGORITHMS_H__
