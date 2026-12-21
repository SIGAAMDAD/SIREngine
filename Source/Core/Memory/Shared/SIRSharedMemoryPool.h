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

#ifndef __SIR_SHAREDMEMORYPOOL_H__
#define __SIR_SHAREDMEMORYPOOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

class SIRMemorySegment;

struct SIRSharedMemoryRegion
{
	SIRMemorySegment *pSegment;
	uint64_t nOffsetBytes;
	uint64_t nReservedBytes;
};

// Startup-only region carving from ONE manager segment. Every region starts
// and ends at an OS-page boundary; clients own different pages, not segments.
// No implicit heap fallback or individually releasable reservations.
class SIRSharedMemoryPool
{
public:
	SIRSharedMemoryPool( void );
	SIRSharedMemoryPool( const SIRSharedMemoryPool& ) = delete;
	SIRSharedMemoryPool& operator=( const SIRSharedMemoryPool& ) = delete;
	bool init( SIRMemorySegment *pSegment );
	bool shutdown( void );
	bool allocateRegion( uint64_t nBytes, SIRSharedMemoryRegion& region );
	// Cold rollback only; the caller must release all borrowers first.
	bool releaseLastRegion( const SIRSharedMemoryRegion& region );
	uint64_t getAvailableBytes( void ) const;
	SIRMemorySegment *getSegment( void ) const;

	static void *getBase( const SIRSharedMemoryRegion& region );
	static bool commit( const SIRSharedMemoryRegion& region, uint64_t nOffset, uint64_t nBytes );
	static bool decommit( const SIRSharedMemoryRegion& region, uint64_t nOffset, uint64_t nBytes );

private:
	SIRMemorySegment *m_pSegment;
	uintptr_t m_nCursor;
	uintptr_t m_nPageBytes = 0;
	uintptr_t m_nCapacity = 0;
};

#endif // __SIR_SHAREDMEMORYPOOL_H__
