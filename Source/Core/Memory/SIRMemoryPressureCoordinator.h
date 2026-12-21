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

#ifndef __SIR_MEMORYPRESSURECOORDINATOR_H__
#define __SIR_MEMORYPRESSURECOORDINATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>
#include <Core/Platform/Shared/Threading/SIRSync.h>

class SIRMemoryManager;
class SIRMemorySegment;

enum class SIRReclaimOwnerType : uint8_t
{
	ReclaimSlab,
	ReclaimSizeClasses,
	ReclaimThreadSeat,
	ReclaimBuddy,
	ReclaimCache,
	ReclaimHandle,
	ReclaimFreeList,
	ReclaimTlsf,
	ReclaimPool,
	ReclaimFrame,
	ReclaimRing,
	ReclaimCacheEvict,
	ReclaimSizeClassesPressure,
	ReclaimCompactBucket
};

struct SIRReclaimOwnerConfig
{
	void *pAllocator;
	SIRMemorySegment *const *ppSegments;
	uint32_t nSegmentCount;
	uint32_t nOwnerType;
	uint32_t nPriority;
	uint32_t nSeat;
	uint32_t nWarmSlabs;
	uint32_t nMaximumVictims;
};

enum class SIRBudgetPressureLevel : uint8_t
{
	Low,
	Moderate,
	High,
	Severe,
	Critical
};

struct SIRBudgetPressure
{
	uint64_t nHeadroomBytes;
	SIRBudgetPressureLevel eLevel;
};

struct SIRPressureStats
{
	uint64_t nRequestedBytes;
	uint64_t nReclaimedBytes;
	uint64_t nUnfulfilledBytes;
	uint64_t nCanceledBytes;
	uint32_t nPendingOwners;
	uint32_t nOwnerCount;
};

// Cold coordinator: requests are atomic and never invoke allocator functions.
// ONLY the allocator-owning thread calls serviceOwner at a quiescent safepoint.
// All storage comes from the manager's permanent metadata reservation.
struct SIROwner
{
	void *pAllocator;
	SIRMemorySegment **ppSegments;
	uint32_t nSegmentCount;
	uint32_t nType;
	uint32_t nSeat;
	uint32_t nWarmSlabs;
	uint32_t nMaximumVictims;
	uint32_t nPriority;
	std::atomic<uint64_t> nPendingBytes;
	std::atomic<uint32_t> nServicing;
	SIROwner( void );
};

class SIRMemoryPressureCoordinator
{
public:
	SIRMemoryPressureCoordinator( void );

	bool init( SIRMemoryManager *pManager, uint32_t nOwnerCapacity );
	bool registerOwner( const SIRReclaimOwnerConfig& config, uint32_t *pIndex );
	bool requestReclaim( uint64_t nTargetBytes );
	// Cold observation of global and selected domain headroom; reserved
	// commitment credits count as unavailable to new commitments.
	bool queryBudgetPressure( uint32_t nDomain, SIRBudgetPressure& rPressure ) const;
	static SIRBudgetPressure classifyBudget( uint64_t nLimit, uint64_t nCommitted, uint64_t nCredits ) noexcept;
	uint64_t serviceOwner( uint32_t nIndex );
	uint32_t findNextPendingOwner( uint32_t nMaxPriority = UINT32_MAX ) const;
	SIRPressureStats getStats( void ) const;
	bool cancelPending( void );
	bool shutdown( void );

private:
	bool trimOwner( SIROwner& owner, uint64_t nTargetBytes );
	uint64_t countOwnerCommitted( const SIROwner& owner ) const;

	SIRMemoryManager *m_pManager;
	SIROwner *m_pOwners;
	uint32_t m_nOwnerCapacity;
	std::atomic<uint32_t> m_nOwnerCount;
	std::atomic<uint64_t> m_nRequestedBytes;
	std::atomic<uint64_t> m_nReclaimedBytes;
	std::atomic<uint64_t> m_nCanceledBytes;
	mutable SIRMutex m_RequestMutex;
};

#endif // __SIR_MEMORYPRESSURECOORDINATOR_H__
