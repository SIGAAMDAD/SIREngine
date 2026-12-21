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

#ifndef __SIR_SEGMENTEDOPS_H__
#define __SIR_SEGMENTEDOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


class SIRSegmentedOps final
{
public:
	template <uint32_t EXTENT>
	static constexpr uint32_t block_index( uint32_t iIndex ) noexcept
	{
		static_assert( EXTENT != 0, "Empty block extent" );
		return iIndex / EXTENT;
	}

	template <uint32_t EXTENT>
	static constexpr uint32_t block_offset( uint32_t iIndex ) noexcept
	{
		static_assert( EXTENT != 0, "Empty block extent" );
		return iIndex % EXTENT;
	}

	static constexpr uint32_t run_length( uint32_t nRemaining, uint32_t nAvailable ) noexcept
	{
		return nRemaining < nAvailable ? nRemaining : nAvailable;
	}

	struct SplitRun
	{
		uint32_t nFirst;
		uint32_t nSecond;
	};

	// Preconditions: iStart <= capacity, count <= capacity. For zero count,
	// neither span needs to denote allocated storage.
	static constexpr SplitRun split_run( uint32_t nCapacity, uint32_t iStart, uint32_t nCount ) noexcept
	{
		const uint32_t nFirst = run_length( nCount, nCapacity - iStart );
		return { nFirst, nCount - nFirst };
	}

	template <typename T, typename Visitor>
	static constexpr void visit_run( T *pData, uint32_t nCount, Visitor& rVisitor )
	{
		for ( uint32_t i = 0; i < nCount; ++i ) {
			rVisitor( pData[i] );
		}
	}
};

#endif // __SIR_SEGMENTEDOPS_H__
