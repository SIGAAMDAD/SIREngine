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

#ifndef __SIR_BITMAP_ALLOCATOR_H__
#define __SIR_BITMAP_ALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>

class SIRMemorySegment;

// Fixed-stride allocation with out-of-band hierarchical free-bitmaps.
// Payload pages are committed as a contiguous prefix on demand.
// No intrusive writes occur in freed payload slots.
class SIRBitmapAllocator
{
public:
	SIRBitmapAllocator( void );
	SIRBitmapAllocator( const SIRBitmapAllocator& ) = delete;
	SIRBitmapAllocator& operator=( const SIRBitmapAllocator& ) = delete;

	static uint64_t getRequiredMetadataBytes( uint64_t nSegmentBytes, uint32_t nObjectBytes, uint32_t nAlignment = 16 );
	bool init( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment = 16, uint64_t nCommitIncrementBytes = 0 );
	void *alloc( void );
	uint32_t allocMany( void **ppOutput, uint32_t nCount );
	uint32_t freeMany( void *const *ppMemory, uint32_t nCount );
	bool free( void *pMemory );
	bool precommitSlots( uint32_t nSlots );
	bool trimUnusedPages( void );
	bool shutdown( void );

	uint32_t getCapacitySlots( void ) const;
	uint32_t getActiveSlots( void ) const;
	uint32_t getLiveSlots( void ) const;
	uint32_t getSlotStride( void ) const;

private:
	static constexpr uint32_t SIR_BITMAP_LEVELS = 6;

	void updateWordSummary( uint32_t nWordIndex, bool bAvailable );
	void changeFreeRange( uint32_t nBegin, uint32_t nEnd, bool bSetFree );
	bool grow( uint32_t nMinimumSlots );

	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	uint64_t *m_pLevels[SIR_BITMAP_LEVELS];
	uint32_t m_nLevelWords[SIR_BITMAP_LEVELS];
	uint64_t m_nCommittedBytes;
	uint64_t m_nCommitIncrementBytes;
	uint32_t m_nLevels;
	uint32_t m_nStride;
	uint32_t m_nStrideShift = 0;
	uint32_t m_nCapacitySlots;
	uint32_t m_nActiveSlots;
	uint32_t m_nFreeSlots;
	uint32_t m_nLiveSlots;
	uint32_t m_nHotWord;
};

#endif // __SIR_BITMAP_ALLOCATOR_H__
