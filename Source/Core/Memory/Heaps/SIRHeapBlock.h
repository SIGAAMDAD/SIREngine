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

#ifndef __SIR_HEAPBLOCK_H__
#define __SIR_HEAPBLOCK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRMemorySegment.h>
#include <cstdint>

// Raw 16-byte in-band boundary-tag header shared by the two concrete heaps.
// Offsets always address 16-byte aligned blocks, and 0xffffffff is invalid.
struct SIRHeapBlockDescriptor
{
	uint32_t nPreviousPhysicalBytes;
	uint32_t nSizeAndFlags;
	uint32_t nPreviousFreeOffset;
	uint32_t nNextFreeOffset;
};

static_assert( sizeof( SIRHeapBlockDescriptor ) == 16, "16-byte heap block header" );

class SIRHeapBlock
{
public:
	static constexpr uint32_t NONE = UINT32_MAX;
	static constexpr uint32_t Free = 1;
	static constexpr uint32_t Sparse = 2;
	static constexpr uint32_t Deferred = 4;
	static constexpr uint32_t HEADER = 16;
	static constexpr uint32_t MINIMUM = 32;

	// Retain the header page; only full payload pages may be decommitted.
	static bool trimInterior( SIRMemorySegment *pSegment, uint32_t nOffset, SIRHeapBlockDescriptor& block, uint64_t nPage )
	{
		const uint64_t nBegin = ( uint64_t( nOffset ) + HEADER + nPage - 1 ) & ~( nPage - 1 );
		const uint64_t nEnd = ( uint64_t( nOffset ) + size( &block ) ) & ~( nPage - 1 );
		if ( nBegin >= nEnd ) {
			return true;
		}
		if ( !pSegment->decommit( nBegin, nEnd - nBegin ) ) {
			return false;
		}
		block.nSizeAndFlags |= Sparse;
		return true;
	}

	// Back the allocated prefix and, if split, the new remainder header.
	static bool backAllocation( SIRMemorySegment *pSegment, uint32_t nOffset, uint32_t nUsed, uint32_t nSize, uint64_t nPage )
	{
		const uint64_t nBegin = uint64_t( nOffset ) & ~( nPage - 1 );
		const uint64_t nRequired = uint64_t( nOffset ) + ( nSize - nUsed >= MINIMUM ? nUsed + uint64_t( HEADER ) : nSize );
		const uint64_t nEnd = ( nRequired + nPage - 1 ) & ~( nPage - 1 );
		return nBegin >= nEnd || pSegment->commit( nBegin, nEnd - nBegin );
	}

	static uint32_t size( const SIRHeapBlockDescriptor *pBlock ) noexcept
	{
		return pBlock->nSizeAndFlags & ~15u;
	}

	static constexpr bool isDeferred( const SIRHeapBlockDescriptor *pBlock ) noexcept
	{
		return ( pBlock->nSizeAndFlags & Deferred ) != 0;
	}

	static bool isFree( const SIRHeapBlockDescriptor *pBlock ) noexcept
	{
		return ( pBlock->nSizeAndFlags & Free ) != 0;
	}
};

#endif // __SIR_HEAPBLOCK_H__
