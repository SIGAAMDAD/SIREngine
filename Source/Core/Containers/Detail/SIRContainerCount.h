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

#ifndef __SIR_CONTAINERCOUNT_H__
#define __SIR_CONTAINERCOUNT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Distribute independent count updates without weakening exact size semantics.
// Externally synchronized, like the containers that own the count.
template <uint32_t Shards = 1>
class SIRContainerCount
{
public:
	static_assert( Shards && !( Shards & ( Shards - 1 ) ) && Shards <= 64, "Count shards must be a power of two, at most 64" );

	constexpr SIRContainerCount( void ) noexcept = default;
	constexpr SIRContainerCount( const SIRContainerCount& ) noexcept = default;
	constexpr SIRContainerCount( SIRContainerCount&& ) noexcept = default;
	constexpr SIRContainerCount& operator=( const SIRContainerCount& ) noexcept = default;
	constexpr SIRContainerCount& operator=( SIRContainerCount&& ) noexcept = default;
	~SIRContainerCount( void ) = default;

	SIR_FORCEINLINE constexpr uint32_t& at( uint32_t iKey ) noexcept
	{
		return m_counts[iKey & ( Shards - 1 )];
	}

	constexpr uint32_t size( void ) const noexcept
	{
		uint32_t nTotal = 0;
		for ( uint32_t i = 0; i < Shards; ++i ) {
			nTotal += m_counts[i];
		}
		return nTotal;
	}

	void clear( void ) noexcept
	{
		memset( m_counts, 0, sizeof( m_counts ) );
	}

private:
	uint32_t m_counts[Shards]{};
};
#endif // __SIR_CONTAINERCOUNT_H__
