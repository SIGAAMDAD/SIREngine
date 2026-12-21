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

#ifndef __SIR_TASKSCHEDULER_H__
#define __SIR_TASKSCHEDULER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Jobs/SIRTaskTypes.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <Core/Platform/Shared/Threading/SIRSemaphore.h>
#include <atomic>
#include <Core/Memory/Storage/SIRStorageTypes.h>

class SIRMemoryManager;
template <typename T>
class SIRMPMCQueue;
struct SIRTaskSlot;
struct SIRTaskEdge;

struct alignas( 64 ) SIRTaskQueue
{
	SIRSpinLock m_lock{};
	std::atomic<uint32_t> m_nCount{ 0 };
	uint32_t nHead[3];
	uint32_t nTail[3];
	uint32_t nCriticalStreak;
	uint32_t nNormalStreak;
};
struct SIRTaskWorkerContext;

struct SIRTaskSchedulerConfig
{
	uint32_t nTaskCapacity;
	uint32_t nWorkerCount;
	// 0 selects four edges per task slot. SIRAllocation occurs at init only.
	uint32_t nDependencyCapacity = 0;
	// Zero retains the operating system default. Explicit sizing is a runtime-profile choice.
	uint32_t nWorkerStackBytes = 0;
	// Zero selects a bounded power-of-two capacity derived from task capacity.
	uint32_t nCompiledCapacity = 0;
	// All capacities are fixed at initialization. Zero selects bounded defaults.
	uint32_t nCpuIngressCapacity = 0;
	uint32_t nWorkerQueueCapacity = 0;
	uint32_t nIdleSpinMinimum = 16;
	uint32_t nIdleSpinMaximum = 128;
	// Optional caller-supplied locality group for each worker (copied at init).
	const uint16_t *pWorkerLocalityGroups = nullptr;
	// Maximum additional tickets moved after a successful steal; zero disables batching.
	uint32_t nStealBatch = 2;
	bool m_profileWorkers = false;
};

struct SIRTaskSchedulerStats
{
	uint64_t nSubmitted;
	uint64_t nExecuted;
	uint64_t nStealAttempts;
	uint64_t nStealSucceeded;
	uint32_t nReadyCpu;
	uint32_t nActive;
	uint32_t nAwaitingProvider;
	uint64_t nDirectSuccessors;
	uint64_t nMetadataBytes;
	uint64_t nObjectBytes;
	// Requested reservation, not committed or resident memory. Zero = OS default.
	uint64_t nRequestedStackBytes;
	uint64_t nCompiledSubmitted;
	uint64_t nCompiledExecuted;
	uint64_t nAtomicCpuEnqueues;
	uint64_t nCpuQueueFallbacks;
	uint64_t nCompiledLocalEnqueues;
	uint64_t nWorkerSleeps;
	// Optional sums across worker threads. Wake-to-work starts when the
	// condition-variable wait returns, not when a producer signals it.
	uint64_t nWorkerBusyNs;
	uint64_t nWorkerSleepNs;
	uint64_t nWorkerLifetimeNs;
	uint64_t nWakeToWorkNs;
	uint64_t nWakeSamples;
};

// Core executor with bounded task/prerequisite storage and worker-local queues.
// The memory manager supplies all storage during initialization; task and
// dependency hot paths do not allocate. CPU queues use generation-tagged
// concurrent ingress and single-owner deques; bounded overflow and provider
// queues retain intrusive links. Dynamic graph mutation uses the scheduler lock.
// Release terminal handles to recycle their generation-checked slots.
class SIRTaskScheduler
{
public:
	SIRTaskScheduler( void ) noexcept;
	~SIRTaskScheduler();
	SIRTaskScheduler( const SIRTaskScheduler& ) = delete;
	SIRTaskScheduler& operator=( const SIRTaskScheduler& ) = delete;

	bool init( SIRMemoryManager *pMemory, const SIRTaskSchedulerConfig& config ) noexcept;
	// Must be called by the owning initialization thread, outside callbacks.
	bool shutdown( void ) noexcept;
	bool submit( const SIRTaskBatchTask& task, SIRTaskHandle *pHandle ) noexcept;
	// Prerequisites must be previously submitted tasks; successful terminal
	// prerequisites are already satisfied. Failed/cancelled ones cancel the
	// new task. Registration and publication are atomic under the scheduler lock.
	bool submitAfter( const SIRTaskBatchTask& task, const SIRTaskHandle *pPrerequisites, uint32_t nPrerequisites, SIRTaskHandle *pHandle ) noexcept;
	// Registers a complete acyclic batch behind one scheduler lock. No task
	// starts before every task and dependency is installed. Rejection leaves
	// capacity and pOutHandles unchanged. Edges must have before < after.
	bool submitBatch( const SIRTaskBatchDesc& batch, SIRTaskHandle *pOutHandles ) noexcept;
	// Persistent normal-priority CPU records bypass the dynamic slot allocator.
	// Their owners must drain them before destroying the record or scheduler.
	bool submitCompiled( SIRCompiledCPUWork& rWork ) noexcept;
	bool runCompiledInline( SIRCompiledCPUWork& rWork ) noexcept;
	bool waitCompiled( const SIRCompiledCPUWork *pWork, uint32_t nCount ) noexcept;
	// Suspended callbacks retain their dependencies and may be resumed or completed by their owner.
	bool resumeTask( SIRTaskHandle task ) noexcept;
	bool completeSuspended( SIRTaskHandle task, SIRTaskResult eResult ) noexcept;
	bool cancel( SIRTaskHandle task ) noexcept;
	bool isCancellationRequested( SIRTaskHandle task ) noexcept;
	SIRTaskState getState( SIRTaskHandle task ) noexcept;
	// Read state and executor under one lock for provider ownership checks.
	bool queryTask( SIRTaskHandle task, SIRTaskState *pState, SIRTaskExecutor *pExecutor ) noexcept;
	// Blocking wait is valid only from a non-worker thread and for CPU tasks.
	bool waitTask( SIRTaskHandle task ) noexcept;
	// Wait for any terminal CPU task in the supplied active set.
	bool waitAnyCPU( const SIRTaskHandle *pTasks, uint32_t nTasks ) noexcept;
	bool releaseTask( SIRTaskHandle task ) noexcept;
	// Observe a terminal state and recycle its handle with one lock acquisition.
	bool consumeTerminal( SIRTaskHandle task, SIRTaskState *state ) noexcept;
	// Nonterminal entries receive TaskInvalid (or TaskSuspended when requested);
	// terminal handles are recycled under a single scheduler lock.
	uint32_t consumeTerminals( const SIRTaskHandle *tasks, uint32_t count, SIRTaskState *states, bool bObserveSuspended = false ) noexcept;
	// Executes owner-affine callbacks only on the initialization thread.
	uint32_t pumpMain( uint32_t nMaximumTasks ) noexcept;
	// Owner-thread CPU fallback for configurations with zero workers.
	uint32_t pumpCPU( uint32_t nMaximumTasks ) noexcept;
	// Optional owner assistance for CPU callbacks that cannot block on the owner.
	uint32_t assistCPU( uint32_t nMaximumTasks ) noexcept;
	// Bounded main-owner service: main, CPU fallback/assistance, and providers
	// explicitly bound to the same owner (e.g. the SDL/OpenGL context thread).
	// Does not poll native fences or complete a deferred callback.
	uint64_t pumpOwner( uint32_t nMaximumPerExecutor, bool bAssistCPU = false ) noexcept;
	// Each provider registers exactly one callback owner. The caller is the
	// render/physics/audio safe-point thread, never the realtime audio callback.
	bool bindProviderOwner( SIRTaskExecutor eExecutor ) noexcept;
	uint32_t pumpProvider( SIRTaskExecutor eExecutor, uint32_t nMaximumTasks ) noexcept;
	// Provider owner only; checks ready work before sleeping. A false return
	// includes timeout or an explicit wake without ready work.
	bool waitProviderReady( SIRTaskExecutor eExecutor, uint64_t nTimeoutNs ) noexcept;
	bool wakeProvider( SIRTaskExecutor eExecutor ) noexcept;
	// Main owner snapshots progress before pumping, then waits only if unchanged
	// and no owner-affine work is already ready. True means service again.
	uint64_t progressRevision( void ) const noexcept;
	bool waitOwnerProgress( uint64_t nObserved, uint64_t nTimeoutNs ) noexcept;
	void notifyOwner( void ) noexcept;
	// Only the registered provider owner may signal a deferred task. Cancellation
	// keeps provider-owned resources alive until this acknowledgement arrives.
	bool completeProvider( SIRTaskHandle task, SIRTaskResult eResult ) noexcept;
	uint32_t getActiveCount( void ) noexcept;
	bool isQuiescent( void ) noexcept;
	uint32_t taskCapacity( void ) const noexcept;
	uint32_t dependencyCapacity( void ) const noexcept;
	// Immutable after successful initialization and until shutdown.
	uint32_t getWorkerCount( void ) const noexcept
	{
		return m_nWorkerCount;
	}
	SIRTaskSchedulerStats getStats( void ) noexcept;

private:
	static void workerEntry( void *pUserData ) noexcept;
	static void *allocateCompiledMetadata( void *pContext, size_t nBytes, size_t nAlignment ) noexcept;
	static void releaseCompiledMetadata( void *pContext, void *pData, size_t nBytes, size_t nAlignment ) noexcept;
	bool initializeCompiled( uint32_t nCapacity ) noexcept;
	bool initializeCpuQueues( uint32_t nIngressCapacity, uint32_t nLocalCapacity ) noexcept;
	void destroyCpuQueues( void ) noexcept;
	bool enqueueAtomicCPU( uint32_t iSlot, uint32_t iPriority ) noexcept;
	uint32_t claimCpuTicket( uint64_t nTicket ) noexcept;
	uint32_t dequeueAtomicCPU( uint32_t iWorker ) noexcept;
	uint32_t popCpuPriority( uint32_t iWorker, uint32_t iPriority ) noexcept;
	bool publishCompiled( SIRCompiledCPUWork& rWork ) noexcept;
	bool popCompiled( SIRCompiledCPUWork *& rpWork ) noexcept;
	bool tryRunCompiled( void ) noexcept;
	void workerLoop( uint32_t nWorker ) noexcept;
	uint64_t beginWorkerProfile( uint32_t nWorker ) noexcept;
	void endWorkerProfile( uint32_t nWorker, uint64_t nStart ) noexcept;
	bool isCurrentHandleLocked( SIRTaskHandle task ) const noexcept;
	void enqueueLocked( uint32_t nSlot ) noexcept;
	void notifyOwnerLocked( void ) noexcept;
	bool hasOwnerWorkLocked( void ) const noexcept;
	void wakeProviderLocked( uint32_t iProvider ) noexcept;
	uint32_t dequeueLocked( SIRTaskExecutor eExecutor, uint32_t nWorker = UINT32_MAX ) noexcept;
	uint32_t dequeueQueueLocked( SIRTaskQueue& queue, bool bFromTail ) noexcept;
	uint32_t selectPriorityLocked( SIRTaskQueue& queue ) noexcept;
	void unlinkQueueSlot( SIRTaskQueue& rQueue, uint32_t nSlot ) noexcept;
	bool cancelQueuedLocked( uint32_t nSlot ) noexcept;
	void finishTask( uint32_t nSlot, SIRTaskResult eResult ) noexcept;
	SIRTaskTerminalNotification *finishTaskLocked( uint32_t nSlot, SIRTaskResult eResult, uint32_t *direct = nullptr ) noexcept;
	static void deliverTerminal( SIRTaskTerminalNotification *pNotification ) noexcept;
	bool releaseTaskLocked( SIRTaskHandle task, SIRTaskState *state ) noexcept;
	uint32_t pumpExecutor( SIRTaskExecutor eExecutor, uint32_t nMaximumTasks ) noexcept;
	void unlinkEdgeLocked( uint32_t nEdge ) noexcept;
	void cancelTreeLocked( uint32_t nSlot ) noexcept;
	void resolveDependentsLocked( uint32_t nSlot, bool bSucceeded, uint32_t *direct = nullptr ) noexcept;

	SIRMutex m_Mutex;
	SIRConditionVariable m_Ready;
	SIRConditionVariable m_Finished;
	SIRMemoryManager *m_pMemory;
	SIRTaskSlot *m_pSlots;
	// Cold pointer table keeps the dynamic task slot within one cache line.
	SIRTaskTerminalNotification **m_terminalNotifications = nullptr;
	uint32_t m_nTerminalNotifications = 0;
	SIRContainerAllocator m_compiledAllocator{};
	SIRMPMCQueue<SIRCompiledCPUWork *> *m_pCompiledQueue = nullptr;
	SIRMPMCQueue<uint64_t> *m_pCpuIngress[3]{};
	uint32_t m_nIdleSpinMinimum = 0;
	uint32_t m_nIdleSpinMaximum = 0;
	uint32_t m_nStealBatch = 0;
	uint64_t m_nRetiredWorkerSleeps = 0;
	uint64_t m_nRetiredBusyNs = 0;
	uint64_t m_nRetiredSleepNs = 0;
	uint64_t m_nRetiredLifetimeNs = 0;
	uint64_t m_nRetiredWakeNs = 0;
	uint64_t m_nRetiredWakeSamples = 0;
	bool m_profileWorkers = false;
	uint32_t m_nOwnerCriticalStreak = 0;
	uint32_t m_nOwnerNormalStreak = 0;
	uint64_t m_nAtomicCpuEnqueues = 0;
	uint64_t m_nCpuQueueFallbacks = 0;
	std::atomic<uint64_t> m_nCompiledLocalEnqueues{ 0 };
	uint64_t m_nCompiledMetadataBytes = 0;
	alignas( 64 ) std::atomic<uint32_t> m_nCompiledReady{ 0 };
	std::atomic<uint32_t> m_nCompiledOutstanding{ 0 };
	std::atomic<uint32_t> m_nCompiledWaiters{ 0 };
	std::atomic<uint64_t> m_nCompiledSubmitted{ 0 };
	std::atomic<uint64_t> m_nCompiledExecuted{ 0 };
	std::atomic<uint32_t> m_nSleepingWorkers{ 0 };
	uint32_t m_nDynamicWaiters = 0;
	SIRTaskEdge *m_pEdges;
	SIRTaskQueue *m_pLocalQueues;
	SIRTaskWorkerContext *m_pWorkerContexts;
	SIRThread *m_pWorkers;
	SIRThreadId m_OwnerThread;
	SIRThreadId m_ProviderOwners[3];
	bool m_bProviderBound[3];
	SIRSemaphore m_providerEvents[3];
	bool m_bProviderWaiting[3]{};
	bool m_bProviderNotified[3]{};
	SIRSemaphore m_ownerEvent;
	bool m_bOwnerWaiting = false;
	bool m_bOwnerNotified = false;
	std::atomic<uint64_t> m_nProgress{ 0 };
	SIRTaskQueue m_GlobalQueues[static_cast<uint32_t>( SIRTaskExecutor::TaskExecCount )];
	uint32_t m_nFreeHead;
	uint32_t m_nFreeEdgeHead;
	uint32_t m_nDependencyCapacity;
	uint32_t m_nTaskCapacity;
	uint32_t m_nWorkerCount;
	uint32_t m_nNextIngress = 0;
	std::atomic<uint32_t> m_nReadyCpu;
	uint32_t m_nActive;
	uint32_t m_nPendingProviders;
	uint32_t m_nManagedTasks = 0;
	uint32_t m_nExecutingProviders;
	uint64_t m_nSubmitted;
	uint64_t m_nExecuted;
	std::atomic<uint64_t> m_nStealAttempts;
	std::atomic<uint64_t> m_nStealSucceeded;
	uint64_t m_nDirectSuccessors = 0;
	uint64_t m_nMetadataBytes = 0;
	uint64_t m_nRequestedStackBytes = 0;
	bool m_bInitialized;
	std::atomic<bool> m_bClosing;
	bool m_bEverInitialized;
};

#endif // __SIR_TASKSCHEDULER_H__
