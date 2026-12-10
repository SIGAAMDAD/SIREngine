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

#ifndef __SIR_SCRIPT_OPTIMIZATION_COORDINATOR_H__
#define __SIR_SCRIPT_OPTIMIZATION_COORDINATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Core/SIRScriptOptimizationProtocol.h>
#include <Scripting/Core/SIRScriptCachedProgramSource.h>
#include <Core/Platform/Shared/SIRThread.h>

// Transport owns its process and full-framed IPC. Each receive returns either
// one complete 200-byte reply, BUSY for no reply, or a terminal error. Sending
// is likewise atomic for one complete 160-byte request. Callbacks are invoked
// only by the scripting owner lane, never concurrently or recursively.
static constexpr uint32_t SIR_SCRIPT_OPT_TRANSPORT_ABI_REVISION = 1;

struct SIRScriptOptimizationTransportAPI
{
	uint32_t nABIRevision;
	void *pUser;
	SIRScriptResult ( *pStart )( void *pUser ) noexcept;
	void ( *pStop )( void *pUser ) noexcept;
	SIRScriptResult ( *pSend )( void *pUser, const uint8_t *pWire, uint32_t nBytes ) noexcept;
	SIRScriptResult ( *pReceive )( void *pUser, uint8_t *pWire, uint32_t nCapacity, uint32_t *pReceived ) noexcept;
};
enum class SIRScriptOptimizationJobState : uint8_t
{
	ScriptJobEmpty = 0,
	ScriptJobQueued = 1,
	ScriptJobInFlight = 2,
	ScriptJobCompleted = 3,
	ScriptJobFailed = 4,
	ScriptJobCanceled = 5
};

struct SIRScriptOptimizationJobHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRScriptOptimizationJobInfo
{
	uint64_t nJobId;
	SIRScriptOptimizationJobState eState;
	SIRScriptResult eResult;
	SIRScriptCodeHandle code;
	SIRScriptCachedEntryHandle entry;
	bool bAwaitingReply;
};

struct SIRScriptOptimizationJobSlot
{
	SIRScriptOptimizationRequest request;
	SIRScriptOptimizationJobInfo info;
	uint64_t nSequence;
	uint32_t nGeneration;
	bool bOccupied;
	bool bActivate;
};

struct SIRScriptOptimizationPumpStats
{
	uint32_t nSent;
	uint32_t nReceived;
	uint32_t nCompleted;
	uint32_t nFailed;
	uint32_t nIgnoredCanceled;
};

// Bounded owner-thread control plane for a separately hosted compiler/optimizer.
// Transport callbacks handle real child process/pipes; this layer owns job
// identity, state transitions, validation, and cache-to-runtime activation.
class SIRScriptOptimizationCoordinator
{
public:
	SIRScriptOptimizationCoordinator( void ) noexcept;
	SIRScriptOptimizationCoordinator( const SIRScriptOptimizationCoordinator& ) = delete;
	~SIRScriptOptimizationCoordinator( void ) noexcept;

	SIRScriptOptimizationCoordinator& operator=( const SIRScriptOptimizationCoordinator& ) = delete;

	SIRScriptResult configure(
		const SIRScriptOptimizationTransportAPI& transport,
		SIRScriptCachedProgramSource *pSource,
		SIRScriptCodeManager *pManager
	) noexcept;
	SIRScriptResult start( void ) noexcept;
	SIRScriptResult submit( const SIRScriptOptimizationRequest& request, bool bActivate, SIRScriptOptimizationJobHandle *pHandle ) noexcept;
	SIRScriptResult cancel( SIRScriptOptimizationJobHandle handle ) noexcept;
	SIRScriptResult query( SIRScriptOptimizationJobHandle handle, SIRScriptOptimizationJobInfo *pInfo ) const noexcept;
	SIRScriptResult release( SIRScriptOptimizationJobHandle handle ) noexcept;
	SIRScriptResult pump( uint32_t nSendBudget, uint32_t nReceiveBudget, SIRScriptOptimizationPumpStats *pStats ) noexcept;
	SIRScriptResult workerFailed( void ) noexcept;
	// Retry only after the crashed worker has stopped; keep the public handle,
	// but issue a new wire ID so stale replies cannot match the retried job.
	SIRScriptResult retryFailed( SIRScriptOptimizationJobHandle handle ) noexcept;
	SIRScriptResult shutdown( void ) noexcept;

protected:
private:
	static constexpr uint32_t MAX_JOBS = 64;
	static uint32_t nextGeneration( uint32_t nGeneration ) noexcept;
	bool isOwnerThread( void ) const noexcept;
	int32_t resolve( SIRScriptOptimizationJobHandle handle ) const noexcept;
	int32_t findByJobId( uint64_t nJobId ) const noexcept;
	void failWorker( void ) noexcept;
	void processReply( const SIRScriptOptimizationReply& reply, SIRScriptOptimizationPumpStats *pStats ) noexcept;
	void failJob( SIRScriptOptimizationJobSlot& slot, SIRScriptResult eResult ) noexcept;

	SIRScriptOptimizationTransportAPI m_Transport;
	SIRScriptCachedProgramSource *m_pSource;
	SIRScriptCodeManager *m_pManager;
	const SIRThreadId m_OwnerThread;
	uint64_t m_nNextJobId;
	uint64_t m_nNextSequence;
	SIRScriptOptimizationJobSlot m_szJobs[MAX_JOBS];
	bool m_bConfigured;
	bool m_bRunning;
	bool m_bInCallback;
};

#endif // __SIR_SCRIPT_OPTIMIZATION_COORDINATOR_H__
