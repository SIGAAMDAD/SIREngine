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

#ifndef __SIR_TASKFENCETRACKER_H__
#define __SIR_TASKFENCETRACKER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Jobs/SIRTaskTypes.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>

class SIRMemoryManager;
class SIRTaskScheduler;
struct SIRTaskFenceRecord;

// Runs on the registered provider safe-point thread. A false return leaves
// the task pending and the finalizer may be retried. A successful finalizer
// must release all provider-side references before dependents can become ready.
typedef bool ( *sirTaskFenceFinalize_t )( void *pContext ) noexcept;

// Tracks monotonic D3d12/Vulkan-style completion fences for deferred provider
// tasks. All methods after init() are single-owner-thread operations. Nothing
// allocates during tracking, cancellation or completion. The provider owns
// native fences, commands and GRDG pins; this tracker owns only task tickets.
class SIRTaskFenceTracker
{
public:
	SIRTaskFenceTracker( void ) noexcept;
	~SIRTaskFenceTracker();
	SIRTaskFenceTracker( const SIRTaskFenceTracker& ) = delete;
	SIRTaskFenceTracker& operator=( const SIRTaskFenceTracker& ) = delete;

	// Must run on the provider thread. Metadata is retained in the SIR domain
	// until its manager is shut down; no hidden heap fallback.
	bool init( SIRMemoryManager *pMemory, SIRTaskScheduler *pScheduler, SIRTaskExecutor eProvider, uint32_t nCapacity ) noexcept;
	// Refuses teardown while a provider still owns any tracked native work.
	bool shutdown( void ) noexcept;
	bool hasCapacity( void ) const noexcept;
	uint32_t getPendingCount( void ) const noexcept;
	// Actual observed native progress only. Device-loss cleanup never advances it.
	bool getObservedCompletion( uint64_t& rnValue ) const noexcept;

	// Register while the callback is RUNNING (before issuing native work), or
	// after it returns PENDING. Values must be nondecreasing and above the last
	// observed completion fence; several tasks may share one fence value.
	bool track( SIRTaskHandle task, uint64_t nFenceValue, sirTaskFenceFinalize_t pfnFinalize = nullptr, void *pContext = nullptr ) noexcept;
	// Roll back only the latest registration while its callback is still
	// RUNNING, if native submission failed and it will return FAILURE.
	bool untrackLast( SIRTaskHandle task ) noexcept;
	// Call after observing native fence advancement, at the provider safe
	// point (never from a realtime callback). Acknowledgement makes dependent
	// tasks runnable only after pfnFinalize has returned true.
	bool advanceCompleted( uint64_t nCompletedFence, SIRTaskResult eResult, uint32_t *pnAcknowledged ) noexcept;
	// SIRDevice-loss path. Valid only AFTER all native work has been quiesced;
	// invokes finalizers before failing remaining deferred tasks. The tracker
	// stops accepting new work; a retry uses failQuiesced again.
	bool failQuiesced( uint32_t *pnAcknowledged ) noexcept;

private:
	bool isOwner( void ) const noexcept;
	bool drain( uint64_t nCompletedFence, SIRTaskResult eResult, uint32_t *pnAcknowledged ) noexcept;

	SIRTaskScheduler *m_pScheduler;
	SIRTaskFenceRecord *m_pRecords;
	SIRThreadId m_OwnerThread;
	SIRTaskExecutor m_eProvider;
	uint64_t m_nLastTrackedFence;
	uint64_t m_nCompletedFence;
	uint32_t m_nCapacity;
	uint32_t m_nHead;
	uint32_t m_nPending;
	bool m_bDraining;
	bool m_bQuiesced = false;
	bool m_bInitialized;
	bool m_bEverInitialized;
};

#endif // __SIR_TASKFENCETRACKER_H__
