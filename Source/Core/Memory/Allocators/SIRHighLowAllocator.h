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

#ifndef __SIR_HIGH_LOW_ALLOCATOR_H__
#define __SIR_HIGH_LOW_ALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>

class SIRMemorySegment;

// Two-ended hunk: low allocations grow upward; high allocations grow downward.
// Separate marks can rewind either end independently. No individual free().
// trimUnusedPages decommits only complete pages not containing live allocations.
class SIRHighLowAllocator
{
public:
	SIRHighLowAllocator( void );
	SIRHighLowAllocator( const SIRHighLowAllocator& ) = delete;
	SIRHighLowAllocator& operator=( const SIRHighLowAllocator& ) = delete;

	bool init( SIRMemorySegment *pSegment );

	void *allocLow( uint64_t nBytes, uint64_t nAlignment = 16 );
	void *allocHigh( uint64_t nBytes, uint64_t nAlignment = 16 );

	uint64_t getLowMark( void ) const;
	uint64_t getHighMark( void ) const;
	bool rewindLow( uint64_t nMark );
	bool rewindHigh( uint64_t nMark );
	bool reset( void );
	bool trimUnusedPages( void );
	bool shutdown( void );

	uint64_t getLowUsedBytes( void ) const;
	uint64_t getHighUsedBytes( void ) const;
	uint64_t getAvailableBytes( void ) const;

private:
	SIRMemorySegment *m_pSegment;
	uintptr_t m_nBase = 0;
	uintptr_t m_nCapacity = 0;
	uintptr_t m_nPageBytes = 0;
	uintptr_t m_nLowUsed;
	uintptr_t m_nHighUsed;
	uintptr_t m_nLowCommittedEnd;
	uintptr_t m_nHighCommittedBegin;
};

#endif // __SIR_HIGH_LOW_ALLOCATOR_H__
