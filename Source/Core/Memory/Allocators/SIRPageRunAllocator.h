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

#ifndef __SIR_PAGE_RUN_ALLOCATOR_H__
#define __SIR_PAGE_RUN_ALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
class SIRMemorySegment;

// Cold large-block alternative to buddy allocation. Metadata is contained in
// the existing manager reservation; page runs are backed by the same segment.
// Not thread-safe: SIRGeneralHeap owns the large-heap mutex.
struct SIRFreeRun
{
	uint32_t nPages;
	uint32_t nNext;
	uint32_t nPrevious;
};

class SIRPageRunAllocator
{
public:
	SIRPageRunAllocator( void );
	static uint64_t getRequiredMetadataBytes( uint64_t nCapacityBytes, uint64_t nPageBytes );
	bool init( SIRMemorySegment *pSegment );
	void *alloc( uint64_t nBytes, uint64_t nAlignment = 16 );
	bool free( void *pMemory );
	bool resizeInPlace( void *pMemory, uint64_t nBytes );
	uint64_t getUsableSize( const void *pMemory ) const;
	bool trimUnusedPages( void );
	uint64_t getAllocatedBytes( void ) const;
	uint32_t getAllocationCount( void ) const;

private:
	static constexpr uint32_t SIR_NONE = std::numeric_limits<uint32_t>::max();

	void *allocInternal( uint64_t nBytes, uint64_t nAlignment );
	uint32_t decodePage( const void *pMemory ) const;
	void unlinkRun( uint32_t nFirst );
	void insertRun( uint32_t nFirst, uint32_t nPages );
	void linkRun( uint32_t nFirst, uint32_t nPages );
	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	SIRFreeRun *m_pFreeRuns;
	uint32_t *m_pAllocationPages;
	uint32_t *m_pFreeEnds = nullptr;
	uint32_t m_nPageCount;
	uint32_t m_nPageBytes;
	uint32_t m_nPageShift = 0;
	uint32_t m_nWarmPrefix = 0;
	uint64_t m_nPreferredPageBytes = 0;
	uint32_t m_nFreeHeads[65]{};
	uint64_t m_nFreeMask = 0;
	uint32_t m_nAllocationCount;
	uint64_t m_nAllocatedBytes;
};

#endif // __SIR_PAGE_RUN_ALLOCATOR_H__
