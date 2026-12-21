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

#ifndef __SIR_TEMPLATE_EXTENT_H__
#define __SIR_TEMPLATE_EXTENT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>

#include <Core/Base/SIRAssertCore.h>
#include <limits>
#include <type_traits>

// Accept integral and scoped-enum compile-time extents without runtime work.
template <typename T, bool bEnum = std::is_enum<T>::value>
struct SIRTemplateExtentNumeric
{
	using type = T;
};

template <typename T>
struct SIRTemplateExtentNumeric<T, true>
{
	using type = typename std::underlying_type<T>::type;
};

template <auto NValue>
struct SIRTemplateExtent
{
	using value_type = decltype( NValue );
	static_assert( std::is_integral<value_type>::value || std::is_enum<value_type>::value, "Size template argument must be integral or an enum class" );
	using numeric_type = typename SIRTemplateExtentNumeric<value_type>::type;
	static_assert( !std::is_same<numeric_type, bool>::value, "Boolean is not a size" );
	static constexpr numeric_type VALUE = static_cast<numeric_type>( NValue );
	static_assert( !std::is_signed<numeric_type>::value || VALUE >= 0, "Size template argument must not be negative" );

	template <typename SizeType>
	static constexpr SizeType as( void ) noexcept
	{
		static_assert( std::is_integral<SizeType>::value && std::is_unsigned<SizeType>::value, "Target size must be an unsigned integer type" );
		static_assert( static_cast<uintmax_t>( VALUE ) <= static_cast<uintmax_t>( std::numeric_limits<SizeType>::max() ),
			"Size template argument exceeds the supported capacity" );
		return static_cast<SizeType>( VALUE );
	}
};

#endif // __SIR_TEMPLATE_EXTENT_H__

#ifndef __SIR_INDEXOPS_H__
#define __SIR_INDEXOPS_H__

#include <stdint.h>
#include <Core/Base/SIRArithmeticOps.h>

class SIRIndexOps final
{
public:
	template <typename Capacity>
	static constexpr bool is_power_of_two( Capacity nCapacity ) noexcept
	{
		return SIRArithmeticOps::isPowerOfTwo( nCapacity );
	}

	// Precondition: nCapacity is a power of two.
	template <typename Index, typename Capacity>
	static constexpr Capacity sequence_to_slot( Index iIndex, Capacity nCapacity ) noexcept
	{
		return static_cast<Capacity>( iIndex ) & ( nCapacity - 1 );
	}

	// Preconditions: capacity > 0, head < capacity, offset < capacity.
	static constexpr uint32_t wrap_offset( uint32_t iHead, uint32_t iOffset, uint32_t nCapacity ) noexcept
	{
		const uint32_t nTail = nCapacity - iHead;
		return iOffset >= nTail ? iOffset - nTail : iHead + iOffset;
	}

	// Sum is already widened and at most one wrap is possible.
	static constexpr uint32_t wrap_once( uint64_t iIndex, uint32_t nCapacity ) noexcept
	{
		return static_cast<uint32_t>( iIndex >= nCapacity ? iIndex - nCapacity : iIndex );
	}

	static constexpr uint32_t advance( uint32_t iIndex, uint32_t nCapacity ) noexcept
	{
		const uint32_t iNext = iIndex + 1;
		return iNext - ( nCapacity & ( 0u - static_cast<uint32_t>( iNext == nCapacity ) ) );
	}

	static constexpr uint32_t retreat( uint32_t iIndex, uint32_t nCapacity ) noexcept
	{
		return iIndex == 0 ? nCapacity - 1 : iIndex - 1;
	}

	template <typename Generation>
	static constexpr Generation next_nonzero( Generation nGeneration ) noexcept
	{
		const Generation nNext = static_cast<Generation>( nGeneration + 1 );
		return nNext == 0 ? Generation( 1 ) : nNext;
	}

	template <typename Generation>
	static constexpr bool matches( Generation nStored, Generation nExpected ) noexcept
	{
		return nExpected != 0 && nStored == nExpected;
	}

	template <typename Key>
	static constexpr uint32_t bounded_index( Key nKey, Key nFirstKey, uint32_t nCapacity ) noexcept
	{
		if ( nKey < nFirstKey ) {
			return UINT32_MAX;
		}
		const uint64_t nOffset = static_cast<uint64_t>( nKey ) - static_cast<uint64_t>( nFirstKey );
		return nOffset < nCapacity ? static_cast<uint32_t>( nOffset ) : UINT32_MAX;
	}

	template <uint32_t INDEX_BITS>
	static constexpr uint32_t encode( uint32_t iSlot, uint32_t nGeneration ) noexcept
	{
		return ( nGeneration << INDEX_BITS ) | iSlot;
	}

	template <uint32_t INDEX_BITS>
	static constexpr uint32_t index( uint32_t nHandle ) noexcept
	{
		return nHandle & ( ( uint32_t( 1 ) << INDEX_BITS ) - 1u );
	}

	template <uint32_t INDEX_BITS>
	static constexpr uint32_t generation( uint32_t nHandle ) noexcept
	{
		return nHandle >> INDEX_BITS;
	}

	// Nonempty half-open intervals.
	static constexpr bool overlaps( uint64_t nFirst, uint64_t nLast, uint64_t nOtherFirst, uint64_t nOtherLast ) noexcept
	{
		return nFirst < nOtherLast && nOtherFirst < nLast;
	}

	// Sorted start-plus-count ranges, avoiding end-address overflow.
	template <typename Key>
	static constexpr bool contains_offset( Key nStart, Key nCount, Key nPoint ) noexcept
	{
		return nPoint - nStart < nCount;
	}

	template <typename Key>
	static constexpr Key wide_page_index( Key iPage, uint32_t nShift ) noexcept
	{
		return static_cast<Key>( iPage >> nShift );
	}

	template <typename Key>
	static constexpr uint32_t page_index( Key iPage, uint32_t nShift ) noexcept
	{
		return static_cast<uint32_t>( iPage >> nShift );
	}

	template <typename Key>
	static constexpr uint32_t page_offset( Key iPage, uint32_t nEntries ) noexcept
	{
		return static_cast<uint32_t>( iPage & ( nEntries - 1 ) );
	}

	template <typename Key>
	static constexpr uint32_t radix_index( Key iPage, uint32_t nShift, uint32_t nFanout ) noexcept
	{
		return page_offset( iPage >> nShift, nFanout );
	}
};
#endif // __SIR_INDEXOPS_H__

#ifndef __SIRVIEWOPS_H__
#define __SIRVIEWOPS_H__
#include <stddef.h>
#include <stdint.h>
#include <cassert>

class SIRViewOps final
{
public:
	static constexpr bool fits( size_t nSize, size_t iOffset, size_t nCount ) noexcept
	{
		return iOffset <= nSize && nCount <= nSize - iOffset;
	}

	static constexpr size_t clamp_count( size_t nSize, size_t iOffset, size_t nCount ) noexcept
	{
		const size_t nRemaining = nSize - iOffset;
		return nCount > nRemaining ? nRemaining : nCount;
	}

	template <typename T>
	static constexpr T *try_at( T *pData, size_t nSize, size_t iIndex ) noexcept
	{
		return iIndex < nSize ? pData + iIndex : nullptr;
	}

	template <typename Reference, typename Owner>
	static Reference indexed_value( Owner *pOwner, uint32_t iIndex ) noexcept
	{
		SIR_ASSERT( pOwner != nullptr && iIndex < pOwner->size() );
		return ( *pOwner )[iIndex];
	}

	template <typename Iterator>
	static Iterator post_increment( Iterator& rIterator ) noexcept
	{
		Iterator previous( rIterator );
		++rIterator;
		return previous;
	}
};
#endif
