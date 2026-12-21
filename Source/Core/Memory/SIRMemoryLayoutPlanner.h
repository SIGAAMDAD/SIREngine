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

#ifndef __SIR_MEMORYLAYOUTPLANNER_H__
#define __SIR_MEMORYLAYOUTPLANNER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRMemoryManager.h>

struct SIRMemoryLayoutEntry
{
	uint64_t nReserveBytes;
	uint64_t nCommitLimitBytes;
	uint64_t nAllocatorMetadataBytes;
	bool bBuddyPowerOfTwo;
	bool bUse32BitOffsets;
	uint64_t nPlacementAlignment = 0;
};

struct SIRMemoryLayoutResult
{
	uint64_t nReservedDataBytes;
	uint64_t nEstimatedMetadataBytes;
	uint64_t nRemainingDataBytes;
	uint32_t nSegmentCount;
};

// Half-open execution lifetimes [nBegin, nEnd). Offsets may alias only when
// lifetimes do not overlap. Callers must establish execution ordering first.
struct SIRLifetimeLayoutEntry
{
	uint64_t nBytes;
	uint64_t nAlignment;
	uint32_t nBegin;
	uint32_t nEnd;
};

struct SIRLifetimeLayout
{
	uint64_t nBytes;
	uint64_t nAlignment;
};

// Dry run: never reserves, commits, or publishes any address or segment.
class SIRMemoryLayoutPlanner
{
public:
	// Caller-owned offsets; result published only on success. No heap allocation.
	static bool planLifetimes( const SIRLifetimeLayoutEntry *pEntries, uint32_t nCount, uint64_t *pOffsets, SIRLifetimeLayout *pResult );
	static bool validateLifetimes( const SIRLifetimeLayoutEntry *pEntries, uint32_t nCount, const uint64_t *pOffsets, const SIRLifetimeLayout& rLayout ) noexcept;
	static uint64_t estimateCompactBucketMetadata( uint64_t nSegmentBytes, uint32_t nSlabBytes, uint32_t nWorkerSeats, uint32_t nAlignment );
	static uint64_t estimateCompactBucketColdMetadata( uint64_t nSegmentBytes, uint32_t nSlabBytes, uint32_t nWorkerSeats, uint32_t nAlignment );
	static bool preflight( const SIRMemoryConfig& config,
		const SIRMemoryBudgetProfile& budget,
		const SIRMemoryLayoutEntry *pEntries,
		uint32_t nEntryCount,
		SIRMemoryLayoutResult *pResult );
};

#endif // __SIR_MEMORYLAYOUTPLANNER_H__
