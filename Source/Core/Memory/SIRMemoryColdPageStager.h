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

#ifndef __SIR_MEMORY_COLD_PAGE_STAGER_H__
#define __SIR_MEMORY_COLD_PAGE_STAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

class SIRMemoryManager;
class SIRMemorySegment;

struct SIRColdStageReport
{
	uint64_t nRequestedBytes;
	uint64_t nNewCommittedBytes;
	uint32_t nCompletedRanges;
	uint32_t nFailedRange;
};

// Explicit cold staging only. Never decommits live data or reclaims pages.
// Entries must be submitted ordered by segment, then increasing offset.
// Adjacent/overlapping entries within one segment are grouped into one commit.
struct SIRStageRange
{
	SIRMemorySegment *pSegment;
	uint64_t nOffset;
	uint64_t nBytes;
};

class SIRMemoryColdPageStager
{
public:
	SIRMemoryColdPageStager( void );
	bool init( SIRMemoryManager *pManager, uint32_t nCapacity );
	bool add( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes );
	SIRColdStageReport commitStaged( void );
	void clear( void );

private:
	SIRStageRange *m_pRanges;
	uint32_t m_nCapacity;
	uint32_t m_nCount;
	SIRMemoryManager *m_pManager;
};

#endif // __SIR_MEMORY_COLD_PAGE_STAGER_H__
