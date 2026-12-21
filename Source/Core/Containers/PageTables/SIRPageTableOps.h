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

#ifndef __SIR_PAGETABLEOPS_H__
#define __SIR_PAGETABLEOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Base/SIRSpan.h>
#include <Core/Containers/Detail/SIRContiguousOps.h>

// Shared storage and batch operations; the caller owns synchronization and storage lifetime.
class SIRPageTableOps final
{
public:
	template <typename T>
	using ExactVector = SIRVector<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT>;

	template <typename Vector>
	static void clear_sentinel( Vector& rVector, uint32_t nCount ) noexcept
	{
		if ( nCount != 0 ) {
			memset( rVector.data(), 0xff, size_t( nCount ) * sizeof( *rVector.data() ) );
		}
	}

	template <typename Vector>
	static bool initialize_sentinel( Vector& rVector, uint32_t nCount ) noexcept
	{
		const bool eResult = rVector.resize( nCount );
		if ( eResult ) {
			clear_sentinel( rVector, nCount );
		}
		return eResult;
	}

	template <typename T>
	static constexpr bool is_page_integer( void ) noexcept
	{
		return std::is_integral<T>::value && std::is_unsigned<T>::value && !std::is_same<T, bool>::value;
	}

	template <typename Key, typename Value>
	static bool validate_batch( const SIRSpan<const Key>& rKeys, const SIRSpan<Value>& rValues ) noexcept
	{
		return SIRContiguousOps::validate_lookup_batch( rKeys, rValues );
	}

	template <typename Table, typename Key, typename Value>
	static bool resolve_batch( const Table& rTable, const SIRSpan<const Key>& rKeys, const SIRSpan<Value>& rValues ) noexcept
	{
		const bool eResult = validate_batch( rKeys, rValues );
		if ( !eResult ) {
			return eResult;
		}
		SIRContiguousOps::lookup_batch( rTable, rKeys.data(), rValues.data(), rKeys.size() );
		return true;
	}

	template <typename T>
	static bool validate_leaf_range( bool bValid, size_t nAvailable, const SIRSpan<const T>& rValues, const SIRSpan<const T>& rStorage ) noexcept
	{
		if ( !bValid || rValues.size() > nAvailable ) {
			return false;
		}
		if ( rValues.empty() ) {
			return true;
		}
		return !rValues.data() || SIRMemoryOps::rangesOverlap( rValues.data(), rValues.size_bytes(), rStorage.data(), rStorage.size_bytes() ) ? false : true;
	}

	template <typename T>
	static SIR_FORCEINLINE bool replace( T& rSlot, T nValue, T nInvalid, uint32_t& rCount ) noexcept
	{
		return SIRAlgorithms::replaceSentinel( rSlot, nValue, nInvalid, rCount );
	}

	static constexpr SIRContainerFootprint footprint( uint64_t nBytes, uint64_t nPayload ) noexcept
	{
		return { 0, nBytes, 0, 0, nPayload };
	}
};
#endif // __SIR_PAGETABLEOPS_H__
