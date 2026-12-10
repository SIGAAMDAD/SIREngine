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

#include <Resources/SIRFrameExecutionGraph.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>

SIRFrameExecutionGraph::SIRFrameExecutionGraph( SIRResourceGraph& resources, const SIRContainerAllocator *allocator ) noexcept
	: m_resources( resources ), m_allocator( allocator ), m_plan( resources, allocator ), m_bindings( resources, allocator ), m_passes( allocator ), m_activePasses( allocator ),
	  m_scheduleNodes( allocator ), m_scheduleEdges( allocator ), m_schedulePasses( allocator ), m_scheduleStack( allocator ), m_profileRecords( allocator ),
	  m_batchHandles( allocator ), m_scheduledTasks( allocator ), m_liveTasks( allocator ), m_terminalNotifications( allocator ),
	  m_passCompletionQueues{ SIRPriorityQueue<CompletionEvent, CompletionEarlier>( allocator ), SIRPriorityQueue<CompletionEvent, CompletionEarlier>( allocator ),
							  SIRPriorityQueue<CompletionEvent, CompletionEarlier>( allocator ), SIRPriorityQueue<CompletionEvent, CompletionEarlier>( allocator ),
							  SIRPriorityQueue<CompletionEvent, CompletionEarlier>( allocator ), SIRPriorityQueue<CompletionEvent, CompletionEarlier>( allocator ) },
	  m_readyPasses( allocator ), m_dependencies( allocator ), m_waits( allocator ), m_deferredPasses( allocator ), m_workerRecords( allocator )
{
}

SIRFrameExecutionGraph::~SIRFrameExecutionGraph( void ) noexcept
{
	// Destruction cannot invalidate live callback contexts or GPU-owned memory.
	const bool bExecuting = m_frameOpen && m_started;
	if ( bExecuting || m_bindings.hasRetained() || m_plan.isBorrowed() ) {
		SIR_CHECK( false );
		std::abort();
	}
	clearPlan();
	SIRRawStorage::deallocate( m_allocator, m_scratch, static_cast<size_t>( m_config.scratchBytes ), 64 );
}

bool SIRFrameExecutionGraph::initialize( const Config& c ) noexcept
{
	return initializeStorage( c, false );
}

bool SIRFrameExecutionGraph::initializeShared( const Config& rConfig, SIRFrameExecutionGraph& rSource ) noexcept
{
	if ( &rSource == this || rSource.m_sharedPlan || !rSource.plan().isCompiled() ) {
		return false;
	}
	if ( &m_resources != &rSource.m_resources || ( rSource.m_frameOpen && rSource.m_started ) ) {
		return false;
	}
	const SIRFrameExecutionPlan& rPlan = rSource.plan();
	if ( rConfig.passes < rPlan.passes().size() || rConfig.accesses < rPlan.accesses().size() || rConfig.scratchBytes < rPlan.scratchUsage() ) {
		return false;
	}
	if ( !rConfig.scheduler ) {
		for ( const SIRFrameExecutionPlan::Pass& rPass : rPlan.passes() ) {
			if ( rPass.m_pSimulation || rPass.m_eExecutor != SIRTaskExecutor::TaskExecCpu ) {
				return false;
			}
		}
	}
	if ( !initializeStorage( rConfig, true ) || !rSource.m_plan.borrow() ) {
		return false;
	}
	m_sharedPlan = &rSource.m_plan;
	for ( const Pass& rSourcePass : rSource.m_passes ) {
		Pass pass;

		pass.m_pContext = rSourcePass.m_pContext;
		pass.m_bEnabled = rSourcePass.m_bEnabled;
		m_passes.emplace_back( pass );
	}
	selectDispatchMode();
	return true;
}

// All execution capacity is established here, including the bounded ready queue,
// worker records, publication scratch and external completion heaps. A shared
// context does not allocate the compile-only arrays or its own task topology.
// The held-lease capacity is independent of the pass count because GPU work can
// outlive CPU retirement. Failure means the configuration cannot be admitted;
// there is no runtime growth fallback for an already initialized graph.
bool SIRFrameExecutionGraph::initializeStorage( const Config& c, bool bShared ) noexcept
{
	if ( m_initialized || !m_allocator || !c.passes ) {
		return false;
	}
	if ( !c.accesses || !c.edges || !c.frames ) {
		return false;
	}
	if ( !c.gpuLeasesPerFrame || c.frames > UINT32_MAX / c.gpuLeasesPerFrame || c.scratchBytes > SIZE_MAX ) {
		return false;
	}
	if ( !m_passes.reserve( c.passes ) || !m_activePasses.resize( c.passes ) || !m_bindings.initialize( c ) ) {
		return false;
	}
	if ( c.passes > SIRConcurrentRingOps::MAX_CAPACITY ) {
		return false;
	}
	if ( !m_scheduleNodes.resize( c.passes + 1 ) || !m_scheduleEdges.reserve( c.edges ) || !m_schedulePasses.reserve( c.passes ) ) {
		return false;
	}
	if ( !m_scheduleStack.reserve( c.passes ) ) {
		return false;
	}
	if ( c.m_profilePasses && !m_profileRecords.resize( c.passes ) ) {
		return false;
	}
	if ( !bShared && !m_plan.initialize( c ) ) {
		return false;
	}
	for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
		if ( !m_passCompletionQueues[iDomain].reserve( c.passes ) ) {
			return false;
		}
	}
	if ( c.scheduler ) {
		if ( !m_batchHandles.resize( c.passes ) || !m_liveTasks.reserve( c.passes ) || !m_terminalNotifications.initialize( c.passes ) ) {
			return false;
		}
	}
	if ( c.scheduler && !m_scheduledTasks.resize( c.passes ) ) {
		return false;
	}
	for ( uint32_t iPass = 0; iPass < m_scheduledTasks.size(); ++iPass ) {
		m_scheduledTasks[iPass].m_pGraph = this;
		m_scheduledTasks[iPass].m_iPass = iPass;
	}
	if ( !m_dependencies.initialize( c.passes ) || !m_waits.initialize( c.passes ) || !m_deferredPasses.reserve( c.passes ) ) {
		return false;
	}
	if ( c.m_enableReadinessWait ) {
		if ( m_readinessEvent.create() != SIRSemaphoreResult::SemaphoreOk ) {
			return false;
		}
		for ( uint32_t i = 0; i < c.passes; ++i ) {
			m_waits[i].m_event = &m_readinessEvent;
		}
	}
	uint32_t nReadyCapacity = 2;
	while ( nReadyCapacity < c.passes ) {
		nReadyCapacity *= 2;
	}
	if ( !m_readyPasses.initialize( nReadyCapacity ) ) {
		return false;
	}
	if ( c.scheduler && c.m_workerBatches ) {
		const uint32_t nWorkers = c.scheduler->getWorkerCount();
		uint32_t nRecords = std::min( c.passes, nWorkers ? nWorkers : 1u );
		if ( c.m_workerBatchLimit ) {
			nRecords = std::min( nRecords, c.m_workerBatchLimit );
		}
		if ( !m_workerRecords.initialize( nRecords ) ) {
			return false;
		}
		for ( uint32_t iWorker = 0; iWorker < nRecords; ++iWorker ) {
			m_workerRecords[iWorker].m_pFunction = runWorkerBatch;
			m_workerRecords[iWorker].m_pContext = this;
		}
	}
	m_config = c;
	if ( !SIRRawStorage::tryAllocate( m_allocator, static_cast<size_t>( c.scratchBytes ), 64, &m_scratch ) ) {
		return false;
	}
	m_initialized = true;
	return true;
}

// Drop local execution records before releasing the declarations they reference.
void SIRFrameExecutionGraph::clearPlan( void ) noexcept
{
	m_passes.clear();
	m_bindings.reset();
	if ( m_sharedPlan ) {
		m_sharedPlan->releaseBorrow();
		m_sharedPlan = nullptr;
	} else {
		m_plan.reset();
	}
	m_activationDirty = true;
	m_workerPlan = false;
}

// Reuse changes the execution epoch without changing topology or resource identity.
// A non-reuse frame discards the previous plan and is illegal on a shared root
// with outstanding borrowers. Reused plans validate current permissions when
// active accesses are admitted; no cached permission epoch is required.
SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::beginFrame( bool reuse ) noexcept
{
	if ( !m_initialized || m_frameOpen ) {
		return Result::Invalid;
	}
	if ( reuse && !plan().isCompiled() ) {
		return Result::Invalid;
	}
	if ( !reuse && ( m_sharedPlan || m_plan.isBorrowed() ) ) {
		return Result::Invalid;
	}
	if ( !reuse ) {
		clearPlan();
	}
	m_bindings.resetHistory();
	m_frameOpen = true;
	m_started = false;
	m_frameFailed = false;
	m_cancelRequested.store( false, std::memory_order_relaxed );

	return Result::Ok;
}

// The owner may replace frame-dependent callback data without recompilation.
// Once dispatch starts, workers may dereference the binding at any time; its
// storage must remain valid until the corresponding execution has finished.
SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::bindPass( uint32_t id, SIRFrameFunction pFunction, void *context ) noexcept
{
	if ( !m_frameOpen || m_started || id >= m_passes.size() ) {
		return Result::Invalid;
	}
	if ( !pFunction || plan().passes()[id].m_pFunction != pFunction ) {
		return Result::Invalid;
	}
	m_passes[id].m_pContext = context;
	return Result::Ok;
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::bindPass( uint32_t iPass, sirTaskFunction_t pFunction, void *pContext ) noexcept
{
	if ( !m_frameOpen || m_started || iPass >= m_passes.size() ) {
		return Result::Invalid;
	}
	if ( !pFunction || plan().passes()[iPass].m_pSimulation != pFunction ) {
		return Result::Invalid;
	}
	m_passes[iPass].m_pContext = pContext;
	return Result::Ok;
}

SIRFrameExecutionPlan *SIRFrameExecutionGraph::buildPlan( void ) noexcept
{
	if ( !m_frameOpen || plan().isCompiled() || m_sharedPlan ) {
		return nullptr;
	}
	return &m_plan;
}

// Only homogeneous normal-priority CPU plans use persistent batch execution.
// Mixed priority, provider affinity and raw simulation callbacks use task handles
// with terminal notifications, preserving their native scheduler contracts. Worker
// record count limits concurrent batches, not the number of logical passes.
void SIRFrameExecutionGraph::selectDispatchMode( void ) noexcept
{
	m_workerPlan = m_config.scheduler && m_config.m_workerBatches && !plan().hasSimulationPasses();
	for ( const SIRFrameExecutionPlan::Pass& rPass : plan().passes() ) {
		if ( rPass.m_eExecutor != SIRTaskExecutor::TaskExecCpu || rPass.m_ePriority != SIRTaskPriority::TaskPriorityNormal ) {
			m_workerPlan = false;
		}
	}
	m_workerLimit = m_workerPlan ? std::min( static_cast<uint32_t>( m_passes.size() ), m_workerRecords.size() ) : 0;
}

// Reset only per-frame execution state; the plan may be borrowed by other
// contexts. No worker may still access this context when these relaxed stores
// run. The ready queue is reseeded with roots after stale tickets from an
// unstarted/discarded frame have been drained. Failure flags are per execution.
void SIRFrameExecutionGraph::resetExecution( void ) noexcept
{
	uint32_t iUnused = 0;
	while ( m_readyPasses.pop( iUnused ) ) {
	}
	m_readyCount.store( 0, std::memory_order_relaxed );
	m_terminalCount.store( static_cast<uint32_t>( m_passes.size() ) - m_nActivePasses, std::memory_order_relaxed );
	m_inFlight.store( 0, std::memory_order_relaxed );
	m_blockedCount.store( 0, std::memory_order_relaxed );
	m_deferredPasses.clear();

	// Inactive resource-bearing passes can have a ring-owned previous-version
	// lease already bound before activation. Release it without scheduling work.
	for ( uint32_t i = m_nLivePasses; i < m_schedulePasses.size(); ++i ) {
		m_bindings.release( plan(), m_schedulePasses[i], true );
	}
	for ( uint32_t i = 0; i < m_nLivePasses; ++i ) {
		const uint32_t iPass = m_bCompactSchedule ? m_schedulePasses[i] : i;
		const uint32_t nRemaining = m_bCompactSchedule ? m_scheduleNodes[iPass].m_nRemaining : plan().initialRemaining( iPass );
		DependencyState& rState = m_dependencies[iPass];
		rState.m_remaining.store( nRemaining, std::memory_order_relaxed );
		rState.m_failed.store( false, std::memory_order_relaxed );
		if ( !m_activePasses[iPass] ) {
			// A retained bridge has active ancestors and is not a scheduled root.
			m_bindings.release( plan(), iPass, true );
			continue;
		}
		rState.m_terminal.store( false, std::memory_order_relaxed );
		Pass& rPass = m_passes[iPass];
		rPass.m_bSuccess = false;
		rPass.m_nPendingDomains = 0;
		if ( m_config.m_profilePasses ) {
			m_profileRecords[iPass] = {};
		}
		if ( !nRemaining ) {
			profileReady( iPass );
			pushReady( iPass );
		}
	}
}

void SIRFrameExecutionGraph::pushReady( uint32_t iPass ) noexcept
{
	// Each pass has at most one ready ticket; capacity covers every pass.
	// The count includes a producer that has claimed but not published a slot.
	m_readyCount.fetch_add( 1, std::memory_order_relaxed );
	while ( !m_readyPasses.push( iPass ) ) {
		SIRThread::cpuRelax();
	}
}

bool SIRFrameExecutionGraph::popReady( uint32_t& rPass ) noexcept
{
	if ( !m_readyPasses.pop( rPass ) ) {
		return false;
	}
	m_readyCount.fetch_sub( 1, std::memory_order_relaxed );
	return true;
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::compile( void ) noexcept
{
	if ( !m_frameOpen || plan().isCompiled() || m_sharedPlan ) {
		return Result::Invalid;
	}
	if ( !m_bindings.refresh( plan() ) ) {
		return Result::Invalid;
	}
	const Result eResult = m_plan.compile();
	if ( eResult != Result::Ok ) {
		return eResult;
	}
	for ( void *pContext : m_plan.m_contexts ) {
		Pass pass;
		pass.m_pContext = pContext;
		m_passes.emplace_back( pass );
	}
	m_plan.m_contexts.clear();
	selectDispatchMode();
	return Result::Ok;
}

SIRResourceGraph::Result SIRFrameExecutionGraph::acquirePassResources( uint32_t iPass ) noexcept
{
	if ( m_config.m_profilePasses ) {
		++m_profileRecords[iPass].m_stats.m_admissionAttempts;
	}
	SIRFrameExecutionResources::BlockedResource blocked{};
	const SIRResourceResult eResult = m_bindings.acquire( plan(), iPass, blocked );
	if ( eResult == SIRResourceResult::Busy && blocked.m_handle ) {
		if ( m_config.m_profilePasses ) {
			m_profileRecords[iPass].m_blockedStartNs = SIRPlatformTime::getMonotonicNanoseconds();
		}
		m_blockedCount.fetch_add( 1, std::memory_order_relaxed );
		m_resources.subscribeReadiness( blocked.m_handle, blocked.m_nRevision, m_waits[iPass] );
	}
	return eResult;
}

// Terminal means callback, publication/cancellation and lease handling are done.
// For worker plans, each edge contributes one acq_rel decrement to its child's
// prerequisite counter. The last decrement owns the transition to Ready and
// observes predecessor effects through the RMW chain. Failure is recorded before
// that decrement so a failed ancestor suppresses dependent callbacks. The first
// newly ready child may remain on this worker; other children get queue tickets.
// Provider, worker-batch and serial paths resolve the same atomic counter.
void SIRFrameExecutionGraph::releaseSuccessor( uint32_t iChild, bool bSuccess, uint32_t *pDirect, uint32_t& rBridgeHead ) noexcept
{
	DependencyState& rChild = m_dependencies[iChild];
	if ( !bSuccess ) {
		rChild.m_failed.store( true, std::memory_order_relaxed );
	}
	if ( rChild.m_remaining.fetch_sub( 1, std::memory_order_acq_rel ) != 1 ) {
		return;
	}
	if ( !m_activePasses[iChild] ) {
		rChild.m_iBridgeNext = rBridgeHead;
		rBridgeHead = iChild;
		return;
	}
	profileReady( iChild );
	if ( pDirect && *pDirect == UINT32_MAX ) {
		*pDirect = iChild;
	} else {
		pushReady( iChild );
	}
}

void SIRFrameExecutionGraph::finishPass( uint32_t iPass, bool bSuccess, uint32_t *pDirect ) noexcept
{
	profileEnd( iPass );
	if ( !bSuccess ) {
		m_frameFailed.store( true, std::memory_order_relaxed );
	}
	uint32_t iBridge = UINT32_MAX;
	if ( !m_bCompactSchedule ) {
		for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
			SIRTaskGraphEdge edge{};
			plan().topology().getEdge( iEdge, &edge );
			releaseSuccessor( edge.nAfter, bSuccess, pDirect, iBridge );
		}
	} else {
		uint32_t iNode = iPass;
		bool bNodeSuccess = bSuccess;
		for ( ;; ) {
			for ( uint32_t iEdge = m_scheduleNodes[iNode].m_iFirst; iEdge < m_scheduleNodes[iNode + 1].m_iFirst; ++iEdge ) {
				releaseSuccessor( m_scheduleEdges[iEdge], bNodeSuccess, pDirect, iBridge );
			}
			if ( iBridge == UINT32_MAX ) {
				break;
			}
			iNode = iBridge;
			iBridge = m_dependencies[iNode].m_iBridgeNext;
			bNodeSuccess = !m_dependencies[iNode].m_failed.load( std::memory_order_acquire );
		}
	}
	m_dependencies[iPass].m_terminal.store( true, std::memory_order_release );
	m_terminalCount.fetch_add( 1, std::memory_order_release );
}

// Adapt the scheduler callback to the frame's typed execution context. Raw
// simulation callbacks retain their task handle and native result semantics;
// regular frame callbacks report boolean success. A callback's success is not
// publication: finalize performs that separate operation before successors run.
SIRTaskResult SIRFrameExecutionGraph::runTask( void *pContext, SIRTaskHandle task ) noexcept
{
	ScheduledTask& rTask = *static_cast<ScheduledTask *>( pContext );
	return rTask.m_pGraph->runPass( rTask.m_iPass, task );
}

SIRTaskResult SIRFrameExecutionGraph::runPass( uint32_t iPass, SIRTaskHandle task ) noexcept
{
	if ( isCancellationRequested() ) {
		return SIRTaskResult::TaskResultFailure;
	}
	profileBegin( iPass );
	const SIRFrameExecutionPlan::Pass& rPass = plan().passes()[iPass];
	void *pContext = m_passes[iPass].m_pContext;
	if ( rPass.m_pSimulation ) {
		return rPass.m_pSimulation( pContext, task );
	}
	SIRExecutionContext context;
	m_bindings.bindContext( context, plan(), iPass, m_scratch );
	return rPass.m_pFunction( context, pContext ) ? SIRTaskResult::TaskResultSuccess : SIRTaskResult::TaskResultFailure;
}

// The pass owns its staging writes until the resource owner commits or cancels
// them. Only a completed transaction may release the dependency edges.
bool SIRFrameExecutionGraph::tryFinalizePass( uint32_t iPass, uint32_t *pDirect ) noexcept
{
	Pass& rPass = m_passes[iPass];
	if ( isCancellationRequested() ) {
		rPass.m_bSuccess = false;
	}
	if ( !m_bindings.finalize( plan(), iPass, activePasses(), rPass.m_bSuccess ) ) {
		return false;
	}
	finishPass( iPass, rPass.m_bSuccess, pDirect );
	return true;
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::execute( void ) noexcept
{
	if ( !m_frameOpen || !plan().isCompiled() ) {
		return Result::Invalid;
	}
	if ( !m_started ) {
		const bool bPrepared = prepareActivation() && m_bindings.prepareHistory( plan(), activePasses() );
		if ( !bPrepared || ( !isCancellationRequested() && !m_bindings.pinSnapshots( plan(), activePasses() ) ) ) {
			for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
				m_bindings.release( plan(), iPass, true );
				m_dependencies[iPass].m_terminal.store( true, std::memory_order_release );
			}
			m_frameFailed = true;
			m_started = true;
			m_terminalCount = static_cast<uint32_t>( m_passes.size() );
			return Result::Failed;
		}
		resetExecution();
		m_started = true;
	}
	if ( m_workerPlan ) {
		return pumpBatches();
	}
	if ( m_config.scheduler ) {
		return pumpScheduler();
	}
	resumeBlocked();
	drainReady( false );
	return m_terminalCount.load( std::memory_order_acquire ) == m_passes.size() ? terminalResult() : Result::Deferred;
}

// A ready ticket is the sole owner of admission. A subscribed pass is not in
// the queue; a culled/failed pass completes here without invoking its callback.
bool SIRFrameExecutionGraph::admitReady( uint32_t iPass ) noexcept
{
	if ( isCancellationRequested() || m_dependencies[iPass].m_failed.load( std::memory_order_acquire ) ) {
		m_bindings.release( plan(), iPass, true );
		finishPass( iPass, false );
		return false;
	}
	const SIRResourceResult eResult = acquirePassResources( iPass );
	if ( eResult == SIRResourceResult::Busy ) {
		return false;
	}
	if ( eResult != SIRResourceResult::Ok ) {
		m_bindings.release( plan(), iPass, true );
		finishPass( iPass, false );
		return false;
	}
	return true;
}

// Successful callbacks are not terminal until the resource transaction commits.
// External retention is serialized; independent ordinary publications need no
// frame lock. A provider acknowledgement and a direct CPU callback meet here.
void SIRFrameExecutionGraph::onCallbackComplete( uint32_t iPass, bool bSuccess, uint32_t *pDirect ) noexcept
{
	m_passes[iPass].m_bSuccess = bSuccess;
	if ( m_bindings.hasExternalCompletion( plan(), iPass ) ) {
		SIRScopedLock<SIRSpinLock> lock( m_executionLock );
		if ( !tryFinalizePass( iPass, pDirect ) ) {
			deferCompletion( iPass );
		}
	} else {
		tryFinalizePass( iPass, pDirect );
	}
}

// Recycle only handles whose terminal notification has returned. Logical pass
// completion may precede handle reclamation, so the graph cannot retire until
// both counts are drained. The frame lock protects this compact live list.
void SIRFrameExecutionGraph::reapScheduledLocked( void ) noexcept
{
	uint32_t nRetained = 0;
	for ( uint32_t iPass : m_liveTasks ) {
		if ( !m_config.scheduler->consumeTerminal( m_scheduledTasks[iPass].m_handle, nullptr ) ) {
			m_liveTasks[nRetained++] = iPass;
		}
	}
	m_liveTasks.resize( nRetained );
}

void SIRFrameExecutionGraph::dispatchScheduledLocked( void ) noexcept
{
	resumeBlocked();
	uint32_t iPass = UINT32_MAX;
	while ( popReady( iPass ) ) {
		const SIRFrameExecutionPlan::Pass& rPass = plan().passes()[iPass];
		ScheduledTask& rTask = m_scheduledTasks[iPass];
		if ( !admitReady( iPass ) ) {
			continue;
		}
		SIRTaskTerminalNotification& rNotification = m_terminalNotifications[iPass];
		rNotification.m_function = onTaskTerminal;
		rNotification.m_context = &rTask;
		SIRTaskBatchTask task{ runTask, &rTask, rPass.m_ePriority, rPass.m_eExecutor, &rNotification };
		// The callback can start as soon as submit publishes its queue ticket.
		// Publish all frame-owned state first, then let the terminal hook own it.
		if ( !m_config.scheduler->submit( task, &rTask.m_handle ) ) {
			m_bindings.rollback( plan(), iPass );
			pushReady( iPass );
			break;
		}
		m_liveTasks.emplace_back( iPass );
	}
}

// Real scheduler completion (including a provider's asynchronous acknowledgement)
// is the publication boundary. No frame owner has to discover it by scanning
// task states. The callback runs outside the scheduler mutex and can submit
// newly eligible work on the same completing worker/provider thread.
void SIRFrameExecutionGraph::onTaskTerminal( void *pContext, SIRTaskState eState ) noexcept
{
	ScheduledTask& rTask = *static_cast<ScheduledTask *>( pContext );
	SIRFrameExecutionGraph& rGraph = *rTask.m_pGraph;
	rGraph.onCallbackComplete( rTask.m_iPass, eState == SIRTaskState::TaskCompleted );
	// The scheduler invokes this hook outside its mutex. Wait for the frame
	// dispatch owner rather than dropping a wake on lock contention: a newly
	// ready successor may be the only work left in the entire graph.
	SIRScopedLock<SIRSpinLock> lock( rGraph.m_executionLock );
	rGraph.reapScheduledLocked();
	rGraph.dispatchScheduledLocked();
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::pumpScheduler( void ) noexcept
{
	if ( !m_executionLock.tryLock() ) {
		return Result::Deferred;
	}
	reapScheduledLocked();
	dispatchScheduledLocked();
	const bool bDone = m_liveTasks.empty() && m_terminalCount.load( std::memory_order_acquire ) == m_passes.size();
	m_executionLock.unlock();
	if ( bDone ) {
		return terminalResult();
	}
	// Only the owner may pump Main, or assist CPU execution. Other provider
	// queues are consumed by their registered owner and complete through hooks.
	m_config.scheduler->pumpMain( m_config.passes );
	if ( m_config.m_ownerAssistsCPU ) {
		m_config.scheduler->assistCPU( m_config.passes );
	} else {
		m_config.scheduler->pumpCPU( m_config.passes );
	}
	return Result::Deferred;
}

// Ready tickets and prerequisites are concurrent. Pass-owned admission and
// publication scratch do not share an execution lock; external retention and
// worker-record bookkeeping still use it.
void SIRFrameExecutionGraph::runWorkerBatch( void *pContext ) noexcept
{
	static_cast<SIRFrameExecutionGraph *>( pContext )->drainReady( true );
}

// The execution lock serializes worker-record reuse and launch counts. A worker
// batch is a persistent scheduler record and may process many logical passes.
// Submission failure leaves capacity available for a later owner/worker pump;
// do not mark an unsubmitted record active.
void SIRFrameExecutionGraph::launchWorkers( uint32_t nLimit ) noexcept
{
	for ( uint32_t iWorker = 0; iWorker < m_workerLimit; ++iWorker ) {
		if ( m_workerCount >= m_workerLimit || m_activeWorkers >= nLimit ) {
			break;
		}
		SIRCompiledCPUWork& rWork = m_workerRecords[iWorker];
		if ( rWork.m_eState.load( std::memory_order_acquire ) != SIRCompiledWorkState::Idle ) {
			continue;
		}
		if ( !m_config.scheduler->submitCompiled( rWork ) ) {
			break;
		}
		++m_workerCount;
		++m_activeWorkers;
	}
}

// A worker can finish draining the ready graph before the scheduler has marked
// its stable record Complete. Observe the completion state with acquire ordering
// before rearming it. The frame cannot retire merely because no callbacks are
// currently running; all submitted records must also have finished.
void SIRFrameExecutionGraph::reapWorkers( void ) noexcept
{
	if ( m_activeWorkers == m_workerCount ) {
		return;
	}
	for ( uint32_t iWorker = 0; iWorker < m_workerLimit; ++iWorker ) {
		SIRCompiledCPUWork& rWork = m_workerRecords[iWorker];
		if ( rWork.m_eState.load( std::memory_order_acquire ) == SIRCompiledWorkState::Complete ) {
			rWork.m_eState.store( SIRCompiledWorkState::Idle, std::memory_order_relaxed );
			--m_workerCount;
		}
	}
}

// Collapse the outstanding write fences to a maximum value per domain. A pass
// enters each relevant ordered queue once and records the corresponding bit.
// If all write fences are satisfied but held-reader capacity is exhausted, use
// the extra capacity bit and retry list instead of inventing a fence value.
void SIRFrameExecutionGraph::deferCompletion( uint32_t iPass ) noexcept
{
	Pass& rPass = m_passes[iPass];
	const SIRFrameExecutionResources::Completion required = m_bindings.requiredWrites( plan(), iPass );
	for ( uint32_t iDomain = 0; iDomain < DOMAIN_COUNT; ++iDomain ) {
		if ( required.values[iDomain] <= m_bindings.completedValue( iDomain ) ) {
			continue;
		}
		rPass.m_nPendingDomains |= uint32_t( 1 ) << iDomain;
		if ( !m_passCompletionQueues[iDomain].push( CompletionEvent{ required.values[iDomain], iPass } ) ) {
			SIR_CHECK( false );
			std::abort();
		}
	}
	if ( !rPass.m_nPendingDomains ) {
		// All write fences are satisfied, but the held-reader pool is full.
		rPass.m_nPendingDomains = uint32_t( 1 ) << DOMAIN_COUNT;
		m_deferredPasses.emplace_back( iPass );
	}
}

// This list contains passes whose write timelines are already satisfied but
// whose retained-read slots could not be admitted. Compact in place; retry
// only when a completion can make capacity available. No callback is rerun.
void SIRFrameExecutionGraph::retryCapacityDeferred( void ) noexcept
{
	uint32_t nRetained = 0;
	for ( uint32_t i = 0; i < m_deferredPasses.size(); ++i ) {
		const uint32_t iPass = m_deferredPasses[i];
		m_passes[iPass].m_nPendingDomains = 0;
		if ( !tryFinalizePass( iPass ) ) {
			m_passes[iPass].m_nPendingDomains = uint32_t( 1 ) << DOMAIN_COUNT;
			m_deferredPasses[nRetained++] = iPass;
		}
	}
	m_deferredPasses.resize( nRetained );
}

// Serial execution and persistent CPU batches consume the same ready tickets.
// Worker-only accounting permits parallel batch launches without another lifecycle.
void SIRFrameExecutionGraph::drainReady( bool bWorker ) noexcept
{
	uint32_t iDirect = UINT32_MAX;
	for ( ;; ) {
		uint32_t iPass = iDirect;
		iDirect = UINT32_MAX;
		if ( iPass == UINT32_MAX && !popReady( iPass ) ) {
			if ( !bWorker ) {
				return;
			}
			bool bRetry = false;
			for ( uint32_t iSpin = 0; iSpin < m_config.m_workerSpinLimit; ++iSpin ) {
				if ( !m_inFlight.load( std::memory_order_acquire ) ) {
					break;
				}
				SIRThread::cpuRelax();
				if ( m_readyCount.load( std::memory_order_relaxed ) ) {
					bRetry = true;
					break;
				}
			}
			if ( bRetry ) {
				continue;
			}
			SIRScopedLock<SIRSpinLock> lock( m_executionLock );
			--m_activeWorkers;
			return;
		}
		if ( bWorker ) {
			m_inFlight.fetch_add( 1, std::memory_order_relaxed );
		}
		if ( admitReady( iPass ) ) {
			if ( bWorker ) {
				const uint32_t nReady = m_readyCount.load( std::memory_order_relaxed );
				const uint32_t nLimit = std::min( m_workerLimit, nReady + 1 );
				if ( nReady && m_activeWorkers.load( std::memory_order_relaxed ) < nLimit ) {
					SIRScopedLock<SIRSpinLock> lock( m_executionLock );
					launchWorkers( nLimit );
				}
			}
			const bool bSuccess = runPass( iPass, {} ) == SIRTaskResult::TaskResultSuccess;
			onCallbackComplete( iPass, bSuccess, &iDirect );
		}
		if ( bWorker ) {
			m_inFlight.fetch_sub( 1, std::memory_order_release );
		} else {
			resumeBlocked();
		}
	}
}

// Owner-side progress is intentionally nonblocking when the execution lock is
// contended. A frame is terminal only when every logical pass is terminal and
// all persistent worker records have been reaped. Optional inline execution
// claims one record under the lock, then runs without it to avoid an owner-to-
// worker round trip. Remaining records may be launched by the owner or workers.
SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::pumpBatches( void ) noexcept
{
	if ( !m_executionLock.tryLock() ) {
		return Result::Deferred;
	}
	reapWorkers();
	resumeBlocked();
	if ( m_terminalCount == m_passes.size() && !m_workerCount ) {
		const Result eResult = terminalResult();
		m_executionLock.unlock();
		return eResult;
	}
	// Run one ready batch directly on the owner when assistance is requested.
	// This avoids a queue round-trip for the root of a small frame plan.
	SIRCompiledCPUWork *pInline = nullptr;
	const bool bInlineAllowed = m_config.m_ownerAssistsCPU || !m_config.scheduler->getWorkerCount();
	if ( bInlineAllowed && m_readyCount && m_workerCount < m_workerLimit ) {
		for ( uint32_t iWorker = 0; iWorker < m_workerLimit; ++iWorker ) {
			SIRCompiledCPUWork& rWork = m_workerRecords[iWorker];
			if ( rWork.m_eState.load( std::memory_order_acquire ) == SIRCompiledWorkState::Idle ) {
				pInline = &rWork;
				++m_workerCount;
				++m_activeWorkers;
				break;
			}
		}
	}
	if ( pInline ) {
		// Keep the execution lock until the inline record is claimed so no
		// worker can submit the same record. Inline execution itself unlocks it.
		pInline->m_eState.store( SIRCompiledWorkState::ReservedInline, std::memory_order_relaxed );
		m_executionLock.unlock();
		const bool bRan = m_config.scheduler->runCompiledInline( *pInline );
		SIRScopedLock<SIRSpinLock> lock( m_executionLock );
		if ( !bRan ) {
			pInline->m_eState.store( SIRCompiledWorkState::Idle, std::memory_order_relaxed );
			--m_workerCount;
			--m_activeWorkers;
		}
		reapWorkers();
		if ( !m_workerCount && m_terminalCount.load( std::memory_order_acquire ) == m_passes.size() ) {
			return terminalResult();
		}
		return Result::Deferred;
	}
	if ( m_readyCount ) {
		launchWorkers( std::min( m_workerLimit, m_readyCount.load( std::memory_order_relaxed ) ) );
	}
	m_executionLock.unlock();
	return Result::Deferred;
}

bool SIRFrameExecutionGraph::hasRetainedResources( void ) const noexcept
{
	SIRScopedLock<SIRSpinLock> lock( m_executionLock );
	return m_bindings.hasRetained();
}

bool SIRFrameExecutionGraph::waitForCPU( void ) noexcept
{
	if ( !m_frameOpen || !m_started || !m_config.scheduler ) {
		return false;
	}
	uint32_t nCount = 0;
	if ( m_workerPlan ) {
		return m_config.scheduler->waitCompiled( m_workerRecords.data(), m_workerLimit );
	}
	{
		SIRScopedLock<SIRSpinLock> lock( m_executionLock );
		for ( uint32_t iPass : m_liveTasks ) {
			const SIRFrameExecutionPlan::Pass& rPass = plan().passes()[iPass];
			if ( rPass.m_eExecutor == SIRTaskExecutor::TaskExecCpu ) {
				m_batchHandles[nCount++] = m_scheduledTasks[iPass].m_handle;
			}
		}
	}
	return nCount && m_config.scheduler->waitAnyCPU( m_batchHandles.data(), nCount );
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::endFrame( uint32_t nRetirementBudget ) noexcept
{
	if ( !m_frameOpen || !plan().isCompiled() || !m_started ) {
		return Result::Invalid;
	}
	{
		SIRScopedLock<SIRSpinLock> lock( m_executionLock );
		if ( m_workerCount || !m_liveTasks.empty() || m_terminalCount != m_passes.size() ) {
			return Result::Deferred;
		}
		m_frameOpen = false;
	}
	m_resources.collect( nRetirementBudget );
	return Result::Ok;
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::discardFrame( void ) noexcept
{
	if ( !m_frameOpen || m_started ) {
		return Result::Invalid;
	}
	m_bindings.reset();
	if ( !m_sharedPlan && !m_plan.isBorrowed() ) {
		clearPlan();
	}
	m_frameOpen = false;
	return Result::Ok;
}

// A domain's timeline is monotonic and is advanced under the execution lock.
// Drain eligible retained-read events first, potentially freeing held capacity,
// then process deferred write publications. A multi-domain event clears only
// its own bit; finalization occurs on the final requirement. Ordered queues
// avoid scanning unaffected leases or passes. No external callback is executed
// again as part of this completion path.
bool SIRFrameExecutionGraph::complete( SIRCompletionDomain domain, uint64_t value ) noexcept
{
	SIRScopedLock<SIRSpinLock> lock( m_executionLock );
	if ( !m_bindings.advance( domain, value ) ) {
		return false;
	}
	const uint32_t iDomain = static_cast<uint32_t>( domain );
	SIRPriorityQueue<CompletionEvent, CompletionEarlier>& rPassQueue = m_passCompletionQueues[iDomain];
	while ( !rPassQueue.empty() ) {
		const CompletionEvent event = *rPassQueue.top();
		if ( event.m_value > value ) {
			break;
		}
		rPassQueue.pop();
		Pass& rPass = m_passes[event.m_slot];
		rPass.m_nPendingDomains &= ~( uint32_t( 1 ) << iDomain );
		if ( !rPass.m_nPendingDomains && !tryFinalizePass( event.m_slot ) ) {
			deferCompletion( event.m_slot );
		}
	}
	// A completion can also satisfy a read that was waiting for a held slot,
	// even if no previously held lease was released by this particular event.
	if ( !m_deferredPasses.empty() ) {
		retryCapacityDeferred();
	}
	if ( m_frameOpen && m_started && m_config.scheduler ) {
		if ( m_workerPlan ) {
			resumeBlocked();
			launchWorkers( std::min( m_workerLimit, m_readyCount.load( std::memory_order_relaxed ) ) );
		} else {
			reapScheduledLocked();
			dispatchScheduledLocked();
		}
	}
	return true;
}

void SIRFrameExecutionGraph::completeGPU( uint64_t value ) noexcept
{
	complete( SIRCompletionDomain::Graphics, value );
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::terminalResult( void ) const noexcept
{
	if ( isCancellationRequested() ) {
		return Result::Cancelled;
	}
	return m_frameFailed.load( std::memory_order_relaxed ) ? Result::Failed : Result::Ok;
}

bool SIRFrameExecutionGraph::isCancellationRequested( void ) const noexcept
{
	return m_cancelRequested.load( std::memory_order_acquire );
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::cancelFrame( void ) noexcept
{
	if ( !m_frameOpen || !plan().isCompiled() ) {
		return Result::Invalid;
	}
	m_cancelRequested.store( true, std::memory_order_release );
	// Task handles remain valid until their provider has acknowledged completion.
	// The worker path checks the flag at admission and publication, not by force
	// destroying a running callback's leases.
	if ( m_started && !m_workerPlan && m_config.scheduler ) {
		uint32_t nHandles = 0;
		{
			SIRScopedLock<SIRSpinLock> lock( m_executionLock );
			for ( uint32_t iPass : m_liveTasks ) {
				m_batchHandles[nHandles++] = m_scheduledTasks[iPass].m_handle;
			}
		}
		// Cancellation can synchronously deliver a terminal hook. Never call
		// it while holding the frame lock the hook may need for finalization.
		for ( uint32_t i = 0; i < nHandles; ++i ) {
			m_config.scheduler->cancel( m_batchHandles[i] );
		}
	}
	return Result::Ok;
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::setPassEnabled( uint32_t nPass, bool bEnabled ) noexcept
{
	if ( !m_frameOpen || m_started || nPass >= m_passes.size() ) {
		return Result::Invalid;
	}
	if ( m_passes[nPass].m_bEnabled != bEnabled ) {
		m_passes[nPass].m_bEnabled = bEnabled;
		m_activationDirty = true;
	}
	return Result::Ok;
}

// Frame-local activation uses the immutable graph for reachability. Once
// validated, a compact schedule omits inactive callbacks and dead branches.
bool SIRFrameExecutionGraph::prepareActivation( void ) noexcept
{
	if ( !m_activationDirty && !plan().hasRegeneration() ) {
		return true;
	}
	for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
		const Pass& rPass = m_passes[iPass];
		const SIRFrameExecutionPlan::Pass& rDefinition = plan().passes()[iPass];
		bool bRequired = !rDefinition.m_bCullable && !rDefinition.m_bRegenerate;
		if ( rDefinition.m_bRegenerate ) {
			for ( uint32_t i = rDefinition.m_iFirstAccess; i < rDefinition.m_iFirstAccess + rDefinition.m_nAccesses; ++i ) {
				const SIRCompiledFrameResourceAccess& rAccess = plan().accesses()[i];
				if ( rAccess.m_bRegenerateOutput && m_resources.invalidated( rAccess.m_handle ) ) {
					bRequired = true;
				}
			}
		}
		m_activePasses[iPass] = rPass.m_bEnabled && bRequired;
	}
	for ( uint32_t n = static_cast<uint32_t>( m_passes.size() ); n > 0; --n ) {
		uint32_t iPass = 0;
		if ( !plan().topology().getTopologicalPass( n - 1, &iPass ) ) {
			return false;
		}
		Pass& rPass = m_passes[iPass];
		if ( !rPass.m_bEnabled || m_activePasses[iPass] ) {
			continue;
		}
		for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
			SIRTaskGraphEdge edge{};
			plan().topology().getEdge( iEdge, &edge );
			if ( m_activePasses[edge.nAfter] ) {
				m_activePasses[iPass] = true;
				break;
			}
		}
	}
	for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
		const SIRFrameExecutionPlan::Pass& rDefinition = plan().passes()[iPass];
		if ( !m_activePasses[iPass] ) {
			continue;
		}
		for ( uint32_t i = rDefinition.m_iFirstAccess; i < rDefinition.m_iFirstAccess + rDefinition.m_nAccesses; ++i ) {
			const uint32_t iProducer = plan().accesses()[i].producer();
			if ( iProducer != UINT32_MAX && !m_activePasses[iProducer] ) {
				return false;
			}
		}
	}
	buildActiveSchedule();
	m_activationDirty = false;
	return true;
}

// Walk through inactive ordering nodes until an active successor is reached.
// The source ID is the visitation generation; each destination is added once.
// Both edge capacity and work are bounded to avoid quadratic contraction.
bool SIRFrameExecutionGraph::visitActiveSuccessors( uint32_t iSource, uint32_t iPass, uint64_t& rBudget ) noexcept
{
	for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
		if ( !rBudget ) {
			return false;
		}
		--rBudget;
		SIRTaskGraphEdge edge{};
		plan().topology().getEdge( iEdge, &edge );
		ScheduleNode& rChild = m_scheduleNodes[edge.nAfter];
		if ( !rChild.m_bLive || rChild.m_iVisited == iSource ) {
			continue;
		}
		rChild.m_iVisited = iSource;
		if ( m_activePasses[edge.nAfter] ) {
			if ( m_scheduleEdges.size() == m_config.edges ) {
				return false;
			}
			m_scheduleEdges.emplace_back( edge.nAfter );
			++rChild.m_nRemaining;
		} else {
			m_scheduleStack.emplace_back( edge.nAfter );
		}
	}
	return true;
}

bool SIRFrameExecutionGraph::contractActiveEdges( void ) noexcept
{
	const uint32_t nPasses = static_cast<uint32_t>( m_passes.size() );
	uint64_t nBudget = uint64_t( plan().topology().getEdgeCount() ) * 4 + nPasses;
	m_scheduleEdges.clear();
	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		m_scheduleNodes[iPass].m_iFirst = static_cast<uint32_t>( m_scheduleEdges.size() );
		if ( !m_activePasses[iPass] ) {
			continue;
		}
		m_scheduleStack.clear();
		if ( !visitActiveSuccessors( iPass, iPass, nBudget ) ) {
			return false;
		}
		while ( !m_scheduleStack.empty() ) {
			const uint32_t iNode = m_scheduleStack.back();
			m_scheduleStack.pop_back();
			if ( !visitActiveSuccessors( iPass, iNode, nBudget ) ) {
				return false;
			}
		}
	}
	m_scheduleNodes[nPasses].m_iFirst = static_cast<uint32_t>( m_scheduleEdges.size() );
	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		m_scheduleNodes[iPass].m_bLive = m_activePasses[iPass] != 0;
	}
	return true;
}

// Dense fan-in/fan-out can make explicit edge contraction larger than the
// original graph. Keep only inactive ordering junctions between active passes.
// They propagate dependency completion inline and never enter the ready queue.
void SIRFrameExecutionGraph::buildBridgedSchedule( void ) noexcept
{
	const uint32_t nPasses = static_cast<uint32_t>( m_passes.size() );
	m_scheduleEdges.clear();
	for ( uint32_t i = 0; i < nPasses; ++i ) {
		m_scheduleNodes[i].m_nRemaining = 0;
		m_scheduleNodes[i].m_bReachable = m_activePasses[i] != 0;
	}
	for ( uint32_t i = 0; i < nPasses; ++i ) {
		uint32_t iPass = 0;
		plan().topology().getTopologicalPass( i, &iPass );
		if ( !m_scheduleNodes[iPass].m_bReachable ) {
			continue;
		}
		for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
			SIRTaskGraphEdge edge{};
			plan().topology().getEdge( iEdge, &edge );
			if ( m_scheduleNodes[edge.nAfter].m_bLive ) {
				m_scheduleNodes[edge.nAfter].m_bReachable = true;
			}
		}
	}
	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		ScheduleNode& rNode = m_scheduleNodes[iPass];
		rNode.m_bLive = rNode.m_bLive && rNode.m_bReachable;
		rNode.m_iFirst = static_cast<uint32_t>( m_scheduleEdges.size() );
		if ( !rNode.m_bLive ) {
			continue;
		}
		for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
			SIRTaskGraphEdge edge{};
			plan().topology().getEdge( iEdge, &edge );
			ScheduleNode& rChild = m_scheduleNodes[edge.nAfter];
			if ( rChild.m_bLive && rChild.m_bReachable ) {
				m_scheduleEdges.emplace_back( edge.nAfter );
				++rChild.m_nRemaining;
			}
		}
	}
	m_scheduleNodes[nPasses].m_iFirst = static_cast<uint32_t>( m_scheduleEdges.size() );
}

void SIRFrameExecutionGraph::buildActiveSchedule( void ) noexcept
{
	const uint32_t nPasses = static_cast<uint32_t>( m_passes.size() );
	m_schedulePasses.clear();
	m_nActivePasses = 0;
	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		m_nActivePasses += m_activePasses[iPass] != 0;
	}
	m_nLivePasses = nPasses;
	m_bCompactSchedule = m_nActivePasses != nPasses;
	if ( !m_bCompactSchedule ) {
		return;
	}
	// Reverse reachability eliminates every branch that cannot reach active work.
	for ( uint32_t i = nPasses; i > 0; --i ) {
		uint32_t iPass = 0;
		plan().topology().getTopologicalPass( i - 1, &iPass );
		ScheduleNode& rNode = m_scheduleNodes[iPass];
		rNode = {};
		rNode.m_bLive = m_activePasses[iPass] != 0;
		for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); !rNode.m_bLive && iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
			SIRTaskGraphEdge edge{};
			plan().topology().getEdge( iEdge, &edge );
			rNode.m_bLive = m_scheduleNodes[edge.nAfter].m_bLive;
		}
	}
	if ( !contractActiveEdges() ) {
		buildBridgedSchedule();
	}
	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		if ( !m_activePasses[iPass] ) {
			m_dependencies[iPass].m_terminal.store( true, std::memory_order_relaxed );
			if ( m_config.m_profilePasses ) {
				m_profileRecords[iPass] = {};
			}
		}
		if ( m_scheduleNodes[iPass].m_bLive ) {
			m_schedulePasses.emplace_back( iPass );
		}
	}
	m_nLivePasses = static_cast<uint32_t>( m_schedulePasses.size() );
	// Remember only culled passes which might own resource pins before dispatch.
	for ( uint32_t iPass = 0; iPass < nPasses; ++iPass ) {
		if ( !m_scheduleNodes[iPass].m_bLive && plan().passes()[iPass].m_nAccesses ) {
			m_schedulePasses.emplace_back( iPass );
		}
	}
}

// Consume only signaled subscriptions. The registry owns links until removal;
// the ready queue becomes the sole execution owner after unsubscribe returns.
// This is called by the control-plane owner, or under m_executionLock.
void SIRFrameExecutionGraph::resumeBlocked( void ) noexcept
{
	if ( !m_blockedCount.load( std::memory_order_acquire ) ) {
		return;
	}
	for ( uint32_t i = 0; i < m_passes.size(); ++i ) {
		SIRResourceGraph::ReadinessWait& rWait = m_waits[i];
		if ( !rWait.m_waiting.load( std::memory_order_acquire ) ) {
			continue;
		}
		if ( !rWait.m_signaled.load( std::memory_order_acquire ) && !isCancellationRequested() ) {
			continue;
		}
		m_resources.unsubscribeReadiness( rWait );
		m_blockedCount.fetch_sub( 1, std::memory_order_relaxed );
		if ( m_config.m_profilePasses ) {
			ProfileRecord& rProfile = m_profileRecords[i];
			rProfile.m_stats.m_blockedNs += SIRPlatformTime::getMonotonicNanoseconds() - rProfile.m_blockedStartNs;
		}
		pushReady( i );
	}
}

void SIRFrameExecutionGraph::profileReady( uint32_t nPass ) noexcept
{
	if ( m_config.m_profilePasses ) {
		m_profileRecords[nPass].m_stats.m_readyNs = SIRPlatformTime::getMonotonicNanoseconds();
	}
}

void SIRFrameExecutionGraph::profileBegin( uint32_t nPass ) noexcept
{
	if ( m_config.m_profilePasses ) {
		m_profileRecords[nPass].m_stats.m_beginNs = SIRPlatformTime::getMonotonicNanoseconds();
	}
}

void SIRFrameExecutionGraph::profileEnd( uint32_t nPass ) noexcept
{
	if ( m_config.m_profilePasses ) {
		m_profileRecords[nPass].m_stats.m_endNs = SIRPlatformTime::getMonotonicNanoseconds();
	}
}

bool SIRFrameExecutionGraph::getPassStats( uint32_t nPass, PassStats& rStats ) const noexcept
{
	if ( !m_config.m_profilePasses || m_frameOpen || nPass >= m_passes.size() ) {
		return false;
	}
	rStats = m_profileRecords[nPass].m_stats;
	return true;
}

SIRFrameExecutionGraph::Result SIRFrameExecutionGraph::previousVersion( SIRResourceHandle handle, uint64_t& rVersion ) const noexcept
{
	if ( !m_started ) {
		return Result::Deferred;
	}
	for ( uint32_t iPass = 0; iPass < m_passes.size(); ++iPass ) {
		const SIRFrameExecutionPlan::Pass& rPass = plan().passes()[iPass];
		for ( uint32_t i = rPass.m_iFirstAccess; i < rPass.m_iFirstAccess + rPass.m_nAccesses; ++i ) {
			if ( !m_bindings.isExported( i ) || m_bindings.history()[i].m_handle != handle ) {
				continue;
			}
			// Terminal release is after publication and the transferred pin. The
			// ring owner does not reset or move these pins until CPU retirement.
			if ( !m_dependencies[iPass].m_terminal.load( std::memory_order_acquire ) ) {
				return Result::Deferred;
			}
			const SIRResourceLease& rLease = m_bindings.history()[i].m_lease;
			if ( !rLease ) {
				return Result::Failed;
			}
			rVersion = rLease.version();
			return Result::Ok;
		}
	}
	return Result::Invalid;
}

// A flag check before waiting closes the race with another completion path
// consuming a permit. The registry posts only once per subscription, while
// the frame owner remains responsible for admission after wakeup.
bool SIRFrameExecutionGraph::waitForReadiness( uint32_t nMilliseconds ) noexcept
{
	if ( !m_config.m_enableReadinessWait || !m_frameOpen || !m_started ) {
		return false;
	}
	if ( !m_blockedCount.load( std::memory_order_acquire ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_passes.size(); ++i ) {
		if ( m_waits[i].m_waiting.load( std::memory_order_acquire ) && m_waits[i].m_signaled.load( std::memory_order_acquire ) ) {
			return true;
		}
	}
	return m_readinessEvent.waitFor( nMilliseconds ) == SIRSemaphoreResult::SemaphoreOk;
}

// Compute only on demand after the frame has drained. The diagnostic scratch
// shares the optional profiling allocation; regular execution pays no DAG walk.
bool SIRFrameExecutionGraph::getCriticalPathNs( uint64_t& rNanoseconds ) noexcept
{
	if ( !m_config.m_profilePasses || m_frameOpen || !m_started ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_passes.size(); ++i ) {
		m_profileRecords[i].m_pathNs = 0;
	}
	rNanoseconds = 0;
	for ( uint32_t i = 0; i < m_passes.size(); ++i ) {
		uint32_t iPass = 0;
		if ( !plan().topology().getTopologicalPass( i, &iPass ) ) {
			return false;
		}
		ProfileRecord& rProfile = m_profileRecords[iPass];
		const PassStats& rStats = rProfile.m_stats;
		if ( rStats.m_readyNs && rStats.m_endNs >= rStats.m_readyNs ) {
			const uint64_t nElapsed = rStats.m_endNs - rStats.m_readyNs;
			rProfile.m_pathNs += nElapsed;
		}
		rNanoseconds = std::max( rNanoseconds, rProfile.m_pathNs );
		for ( uint32_t iEdge = plan().topology().firstOutgoing( iPass ); iEdge != UINT32_MAX; iEdge = plan().topology().nextOutgoing( iEdge ) ) {
			SIRTaskGraphEdge edge{};
			plan().topology().getEdge( iEdge, &edge );
			ProfileRecord& rChild = m_profileRecords[edge.nAfter];
			rChild.m_pathNs = std::max( rChild.m_pathNs, rProfile.m_pathNs );
		}
	}
	return true;
}

SIRSpan<const uint8_t> SIRFrameExecutionGraph::activePasses( void ) const noexcept
{
	return SIRSpan<const uint8_t>( m_activePasses.data(), m_passes.size() );
}

bool SIRFrameExecutionGraph::hasStarted( void ) const noexcept
{
	return m_started;
}

bool SIRFrameExecutionGraph::isPassTerminal( uint32_t iPass ) const noexcept
{
	return m_dependencies[iPass].m_terminal.load( std::memory_order_acquire );
}

bool SIRFrameExecutionGraph::profilingEnabled( void ) const noexcept
{
	return m_config.m_profilePasses;
}

bool SIRFrameExecutionGraph::crossFrameVersionsEnabled( void ) const noexcept
{
	return m_config.m_crossFrameVersions;
}

bool SIRFrameExecutionGraph::hasPreviousLease( uint32_t iAccess ) const noexcept
{
	return m_bindings.hasLease( iAccess );
}

bool SIRFrameExecutionGraph::bindPreviousVersion( uint32_t iAccess, uint64_t nVersion ) noexcept
{
	const uint32_t iPass = plan().readerOwner( iAccess );
	return m_bindings.bindPrevious( plan().accesses()[iAccess], plan().passes()[iPass].m_nGroup, iAccess, nVersion );
}

void SIRFrameExecutionGraph::markPreviousBound( void ) noexcept
{
	m_bindings.markPreviousBound();
}

void SIRFrameExecutionGraph::releaseCompletedHistory( void ) noexcept
{
	SIRSpan<SIRFrameExecutionResources::HistoryOutput> outputs = m_bindings.history();
	for ( uint32_t i = 0; i < outputs.size() && i < plan().accesses().size(); ++i ) {
		if ( isPassTerminal( plan().readerOwner( i ) ) ) {
			outputs[i].m_lease.reset();
		}
	}
}

SIRSpan<SIRFrameExecutionResources::HistoryOutput> SIRFrameExecutionGraph::historyOutputs( void ) noexcept
{
	return m_bindings.history();
}
