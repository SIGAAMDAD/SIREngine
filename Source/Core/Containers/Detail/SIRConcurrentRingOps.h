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

#ifndef __SIR_CONCURRENTRINGOPS_H__
#define __SIR_CONCURRENTRINGOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRSpan.h>

class SIRConcurrentRingOps
{
public:
	static constexpr uint32_t CACHE_LINE = 64;
	static constexpr uint32_t MAX_CAPACITY = uint32_t( 1 ) << 30;
	static constexpr uint32_t RETRY_LIMIT = 32;
	static constexpr uint64_t HALF_RANGE = uint64_t( 1 ) << 63;

	static constexpr bool valid_capacity( uint32_t nCapacity ) noexcept
	{
		return nCapacity >= 2 && nCapacity <= MAX_CAPACITY && ( nCapacity & ( nCapacity - 1 ) ) == 0;
	}

	// Unsigned modular comparison, valid when observed positions differ by less
	// than half a counter range; no operation may span an entire counter epoch.
	static constexpr bool before( uint64_t iLeft, uint64_t iRight ) noexcept
	{
		return iLeft - iRight >= HALF_RANGE;
	}

	template <typename T>
	static void write_batch( T *pRing, uint32_t nCapacity, uint32_t iStart, SIRSpan<const T> rInput ) noexcept
	{
		const size_t nFirst = std::min( size_t( nCapacity - iStart ), rInput.size() );
		memcpy( pRing + iStart, rInput.data(), nFirst * sizeof( T ) );
		if ( nFirst != rInput.size() ) {
			memcpy( pRing, rInput.data() + nFirst, ( rInput.size() - nFirst ) * sizeof( T ) );
		}
	}

	template <typename T>
	static void read_batch( const T *pRing, uint32_t nCapacity, uint32_t iStart, SIRSpan<T> rOutput ) noexcept
	{
		const size_t nFirst = std::min( size_t( nCapacity - iStart ), rOutput.size() );
		memcpy( rOutput.data(), pRing + iStart, nFirst * sizeof( T ) );
		if ( nFirst != rOutput.size() ) {
			memcpy( rOutput.data() + nFirst, pRing, ( rOutput.size() - nFirst ) * sizeof( T ) );
		}
	}
};

#endif // __SIR_CONCURRENTRINGOPS_H__
