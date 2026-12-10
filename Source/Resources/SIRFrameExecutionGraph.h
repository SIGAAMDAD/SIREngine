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

#ifndef __SIR_FRAME_EXECUTION_GRAPH_H__
#define __SIR_FRAME_EXECUTION_GRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourceLease.h>
#include <Resources/SIRFrameExecutionResources.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Scheduling/SIRSimulationSchedule.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Concurrent/SIRMPMCQueue.h>
#include <Core/Containers/Adaptors/SIRPriorityQueue.h>

// Executes one compiled frame: owns ready tickets, dependency counters, pass
// bindings and dispatch lifetime. SIRFrameExecutionPlan owns declarations and
// compilation; SIRFrameExecutionResources owns all representation grants and
// retention. No callback can mutate the plan or inspect another pass's grants.
// The owner builds/starts/retires frames; workers and providers complete passes.
class SIRFrameExecutionGraph
{
public:
	using Access = SIRFrameExecutionPass::Access;
	using Mode = SIRFrameExecutionPass::SIRExecutionMode;
	using Result = SIRFrameExecutionResult;
	using Config = SIRFrameExecutionConfig;
	SIRFrameExecutionGraph( SIRResourceGraph& resources, const SIRContainerAllocator *allocator ) noexcept;
	~SIRFrameExecutionGraph( void ) noexcept;
	SIRFrameExecutionGraph( const SIRFrameExecutionGraph& ) = delete;
	SIRFrameExecutionGraph& operator=( const SIRFrameExecutionGraph& ) = delete;
	bool initialize( const Config& config ) noexcept;
	// Borrow an immutable compiled plan at initialization. The source must
	// outlive every borrower and cannot be rebuilt while borrowed. Callback
	// contexts and all execution/lease state remain local to this instance.
	bool initializeShared( const Config& rConfig, SIRFrameExecutionGraph& rSource ) noexcept;
	// Reuse retains the immutable plan; bindings and activation remain local.
	Result beginFrame( bool reuse = false ) noexcept;
	// Available only during a non-reuse build. Do not retain the mutable pointer
	// across compile(), discardFrame() or the next beginFrame().
	SIRFrameExecutionPlan *buildPlan( void ) noexcept;
	const SIRFrameExecutionPlan& plan( void ) const noexcept;
	// Rebind only the data for the exact callback compiled into this pass.
	Result bindPass( uint32_t iPass, SIRFrameFunction pFunction, void *pContext ) noexcept;
	Result bindPass( uint32_t iPass, sirTaskFunction_t pFunction, void *pContext ) noexcept;

	Result compile( void ) noexcept;
	// Pump until no further immediate progress is possible. Deferred means
	// execution is still live; the owner must pump again after readiness or a
	// completion event. Do not reset bindings or retire a deferred context.
	Result execute( void ) noexcept;
	// Optional owner wait: returns false if no CPU work can progress.
	bool waitForCPU( void ) noexcept;
	// Optional owner-only wait for a resource readiness signal. Do not call
	// while the owner must pump a provider; timeout is bounded by the caller.
	bool waitForReadiness( uint32_t nMilliseconds ) noexcept;
	bool hasRetainedResources( void ) const noexcept;
	// Retirement work quota for this CPU frame; zero leaves all maintenance to the caller.
	Result endFrame( uint32_t nRetirementBudget = 64 ) noexcept;
	Result discardFrame( void ) noexcept; // only before dispatch
	// Owner requests cancellation; execute continues to drain running/provider work.
	Result cancelFrame( void ) noexcept;
	bool isCancellationRequested( void ) const noexcept;
	Result setPassEnabled( uint32_t nPass, bool bEnabled ) noexcept;
	// Per-pass timestamps and admission attempts, sampled only when enabled.
	struct PassStats
	{
		uint64_t m_readyNs = 0;
		uint64_t m_beginNs = 0;
		uint64_t m_endNs = 0;
		uint64_t m_blockedNs = 0;
		uint32_t m_admissionAttempts = 0;
	};
	// Read only when execution is quiescent (before the next beginFrame).
	bool getPassStats( uint32_t nPass, PassStats& rStats ) const noexcept;
	// Longest measured ready-to-terminal path through the compiled DAG. Includes
	// admission, callback, publication and any external wait in that interval.
	bool getCriticalPathNs( uint64_t& rNanoseconds ) noexcept;
	// Supply observed external completion values, not submitted fence values.
	// Values must be monotonic within each domain; independent domains may
	// advance in any order. Retained leases may outlive endFrame().
	bool complete( SIRCompletionDomain domain, uint64_t value ) noexcept;
	void completeGPU( uint64_t value ) noexcept;

private:
	friend class SIRFrameExecutionRing;
	static constexpr uint32_t DOMAIN_COUNT = static_cast<uint32_t>( SIRCompletionDomain::Count );
	// Mutable state for one execution; immutable declarations live in the plan.
	struct Pass
	{
		void *m_pContext = nullptr;
		bool m_bEnabled = true;
		bool m_bSuccess = false;
		uint32_t m_nPendingDomains = 0;
	};
	// Only native scheduled tasks need a stable pointer for the scheduler ABI.
	// CPU batch and serial execution address passes directly by their index.
	struct ScheduledTask
	{
		SIRFrameExecutionGraph *m_pGraph = nullptr;
		uint32_t m_iPass = 0;
		SIRTaskHandle m_handle{};
	};
	// Immutable edges belong to the compiled plan. These counters belong to
	// this execution only; a final predecessor transfers ownership to the ready
	// queue or to a direct continuation.
	struct DependencyState
	{
		std::atomic<uint32_t> m_remaining{ 0 };
		std::atomic<bool> m_failed{ false };
		std::atomic<bool> m_terminal{ false };
		uint32_t m_iBridgeNext = UINT32_MAX;
	};
	// Cached active adjacency indexed by original pass ID. Inactive ordering
	// bridges are retained only when contraction would exceed the edge/work budget.
	struct ScheduleNode
	{
		uint32_t m_iFirst = 0;
		uint32_t m_nRemaining = 0;
		uint32_t m_iVisited = UINT32_MAX;
		bool m_bLive = false;
		bool m_bReachable = false;
	};
	// Pending publication indexed by its external completion value.
	struct CompletionEvent
	{
		uint64_t m_value;
		uint32_t m_slot;
	};
	// Orders pending completion events by the earliest required value.
	struct CompletionEarlier
	{
		bool operator()( const CompletionEvent& rLeft, const CompletionEvent& rRight ) const noexcept
		{
			return rLeft.m_value > rRight.m_value;
		}
	};
	// Initialization and compiled-plan lifecycle.
	bool initializeStorage( const Config& rConfig, bool bShared ) noexcept;
	void clearPlan( void ) noexcept;
	void selectDispatchMode( void ) noexcept;
	void resetExecution( void ) noexcept;
	bool prepareActivation( void ) noexcept;
	void buildActiveSchedule( void ) noexcept;
	bool contractActiveEdges( void ) noexcept;
	bool visitActiveSuccessors( uint32_t iSource, uint32_t iPass, uint64_t& rBudget ) noexcept;
	void buildBridgedSchedule( void ) noexcept;
	void releaseSuccessor( uint32_t iChild, bool bSuccess, uint32_t *pDirect, uint32_t& rBridgeHead ) noexcept;
	SIRSpan<const uint8_t> activePasses( void ) const noexcept;

	// The common pass lifecycle: admission, callback completion, publication,
	// and dependency release. All three dispatch paths call these methods.
	void pushReady( uint32_t iPass ) noexcept;
	bool popReady( uint32_t& rPass ) noexcept;
	bool admitReady( uint32_t iPass ) noexcept;
	SIRResourceGraph::Result acquirePassResources( uint32_t iPass ) noexcept;
	void resumeBlocked( void ) noexcept;
	void onCallbackComplete( uint32_t iPass, bool bSuccess, uint32_t *pDirect = nullptr ) noexcept;
	bool tryFinalizePass( uint32_t iPass, uint32_t *pDirect = nullptr ) noexcept;
	void finishPass( uint32_t iPass, bool bSuccess, uint32_t *pDirect = nullptr ) noexcept;
	void deferCompletion( uint32_t iPass ) noexcept;
	void retryCapacityDeferred( void ) noexcept;
	Result terminalResult( void ) const noexcept;

	// Dispatch transports: inline, homogeneous worker batches, and native
	// scheduler handles for affinity, priority and raw simulation callbacks.
	Result pumpBatches( void ) noexcept;
	static void runWorkerBatch( void *pContext ) noexcept;
	void launchWorkers( uint32_t nLimit ) noexcept;
	void drainReady( bool bWorker ) noexcept;
	void reapWorkers( void ) noexcept;
	Result pumpScheduler( void ) noexcept;
	SIRTaskResult runPass( uint32_t iPass, SIRTaskHandle task ) noexcept;
	static SIRTaskResult runTask( void *pContext, SIRTaskHandle task ) noexcept;
	static void onTaskTerminal( void *pContext, SIRTaskState eState ) noexcept;
	void dispatchScheduledLocked( void ) noexcept;
	void reapScheduledLocked( void ) noexcept;

	// Frame-ring operations: query execution and transfer history pins without
	// accessing mutable pass records or dependency counters.
	bool hasStarted( void ) const noexcept;
	bool isPassTerminal( uint32_t iPass ) const noexcept;
	bool profilingEnabled( void ) const noexcept;
	bool crossFrameVersionsEnabled( void ) const noexcept;
	bool hasPreviousLease( uint32_t iAccess ) const noexcept;
	bool bindPreviousVersion( uint32_t iAccess, uint64_t nVersion ) noexcept;
	void markPreviousBound( void ) noexcept;
	void releaseCompletedHistory( void ) noexcept;
	SIRSpan<SIRFrameExecutionResources::HistoryOutput> historyOutputs( void ) noexcept;
	Result previousVersion( SIRResourceHandle handle, uint64_t& rVersion ) const noexcept;

	// Optional diagnostic hooks.
	void profileReady( uint32_t iPass ) noexcept;
	void profileBegin( uint32_t iPass ) noexcept;
	void profileEnd( uint32_t iPass ) noexcept;

	SIRResourceGraph& m_resources;
	const SIRContainerAllocator *m_allocator;
	SIRFrameExecutionPlan m_plan;
	SIRFrameExecutionResources m_bindings;
	SIRFrameExecutionPlan *m_sharedPlan = nullptr;
	Config m_config{};
	// Internal diagnostic scratch for blocked time and critical-path analysis.
	struct ProfileRecord
	{
		PassStats m_stats{};
		uint64_t m_blockedStartNs = 0;
		uint64_t m_pathNs = 0;
	};
	SIRVector<Pass> m_passes;
	SIRVector<uint8_t> m_activePasses;
	SIRVector<ScheduleNode> m_scheduleNodes;
	SIRVector<uint32_t> m_scheduleEdges;
	SIRVector<uint32_t> m_schedulePasses;
	SIRVector<uint32_t> m_scheduleStack;
	uint32_t m_nLivePasses = 0;
	uint32_t m_nActivePasses = 0;
	bool m_bCompactSchedule = false;
	SIRVector<ProfileRecord> m_profileRecords;
	SIRVector<SIRTaskHandle> m_batchHandles;
	SIRVector<ScheduledTask> m_scheduledTasks;
	SIRVector<uint32_t> m_liveTasks;
	SIRConcurrentStorage<SIRTaskTerminalNotification> m_terminalNotifications;
	SIRPriorityQueue<CompletionEvent, CompletionEarlier> m_passCompletionQueues[DOMAIN_COUNT];
	SIRMPMCQueue<uint32_t> m_readyPasses;
	SIRConcurrentStorage<DependencyState> m_dependencies;
	SIRSemaphore m_readinessEvent;
	SIRConcurrentStorage<SIRResourceGraph::ReadinessWait> m_waits;
	std::atomic<uint32_t> m_blockedCount{ 0 };
	std::atomic<bool> m_cancelRequested{ false };
	SIRVector<uint32_t> m_deferredPasses;
	SIRConcurrentStorage<SIRCompiledCPUWork> m_workerRecords;
	// Protect external completion heaps and worker-record lifecycle, not the
	// normal pass callback or its resource publication.
	mutable SIRSpinLock m_executionLock;
	std::atomic<uint32_t> m_readyCount{ 0 };
	std::atomic<uint32_t> m_terminalCount{ 0 };
	uint32_t m_workerCount = 0;
	uint32_t m_workerLimit = 0;
	std::atomic<uint32_t> m_activeWorkers{ 0 };
	std::atomic<uint32_t> m_inFlight{ 0 };
	bool m_workerPlan = false;
	void *m_scratch = nullptr;
	bool m_activationDirty = true;
	bool m_initialized = false;
	bool m_frameOpen = false;
	bool m_started = false;
	std::atomic<bool> m_frameFailed{ false };
};

SIR_FORCEINLINE const SIRFrameExecutionPlan& SIRFrameExecutionGraph::plan( void ) const noexcept
{
	return m_sharedPlan ? *m_sharedPlan : m_plan;
}

#endif // __SIR_FRAME_EXECUTION_GRAPH_H__
