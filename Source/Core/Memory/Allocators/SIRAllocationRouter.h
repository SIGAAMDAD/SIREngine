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

#ifndef __SIR_ALLOCATIONROUTER_H__
#define __SIR_ALLOCATIONROUTER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRJobScratchAllocator.h>
#include <atomic>

class SIRSizeClassAllocator;
class SIRReclaimableSizeClassAllocator;
class SIRFreeListAllocator;
class SIRTLSFAllocator;
class SIRBuddyAllocator;
class SIRFrameAllocator;

enum class SIRAllocationLifetime : uint8_t
{
	LifetimeArbitrary,
	LifetimeJob,
	LifetimeFrame
};

enum class SIRRoutingBacking : uint8_t
{
	RouteNone,
	RoutePool,
	RouteReclaimable,
	RouteFreeList,
	RouteTlsf,
	RouteBuddy,
	RouteJob,
	RouteFrame
};

struct SIRRoutedAllocation
{
	void *pMemory;
	uint32_t nBytes;
	uint32_t nBacking;
};

struct SIRAllocationRouterConfig
{
	SIRSizeClassAllocator *pPoolClasses;
	SIRReclaimableSizeClassAllocator *pReclaimableClasses;
	SIRFreeListAllocator *pFreeList;
	SIRTLSFAllocator *pTLSF;
	SIRBuddyAllocator *pBuddy;
	SIRJobScratchAllocator *pJobs;
	SIRFrameAllocator *pFrames;
	uint32_t nSmallMaximumBytes;
	uint32_t nLargeMinimumBytes;
	bool bUseReclaimableSmall;
	bool bUseTLSFMedium;
	bool bAllowCapacityBorrowing = true;
};

// Optional, fixed dispatch. Backend access follows each backend's ownership
// contract; route statistics are maintained by the owning thread.
// Optional fallback between arbitrary-lifetime backends; records the actual owner.
// Job/frame lifetime allocations are reclaimed only by their epoch owner.
class SIRAllocationRouter
{
public:
	SIRAllocationRouter( void );
	bool init( const SIRAllocationRouterConfig& config );
	bool alloc( uint32_t nBytes,
		uint32_t nAlignment,
		SIRRoutedAllocation *pResult,
		SIRAllocationLifetime nLifetime = SIRAllocationLifetime::LifetimeArbitrary,
		SIRJobScratchToken job = { UINT32_MAX, 0 } );
	bool free( SIRRoutedAllocation *pAllocation );
	// Owner-thread phase switch. In frame execution, arbitrary allocation is
	// denied and transient allocation cannot grow committed backing.
	bool setFrameExecution( bool bEnabled ) noexcept;
	uint64_t getRoutedCount( SIRRoutingBacking backing ) const;

private:
	static bool validateBackends( const SIRAllocationRouterConfig& config );
	SIRAllocationRouterConfig m_Config;
	uint64_t m_nCounts[static_cast<size_t>( SIRRoutingBacking::RouteFrame ) + 1];
	uintptr_t m_nOwnerToken;
	bool m_bInitialized;
	bool m_bFrameExecution = false;
};

#endif // __SIR_ALLOCATIONROUTER_H__
