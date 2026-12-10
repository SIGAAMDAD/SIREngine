// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_CONTAINER_COUNT_H__
#define __SIR_CONTAINER_COUNT_H__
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

	SIR_FORCEINLINE uint32_t& at( uint32_t iKey ) noexcept
	{
		return m_counts[iKey & ( Shards - 1 )];
	}

	uint32_t size( void ) const noexcept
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
#endif // __SIR_CONTAINER_COUNT_H__
