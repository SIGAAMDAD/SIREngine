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

#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Containers/Concurrent/SIRMPMCQueue.h>
#include <Core/Containers/Concurrent/SIRWorkStealingDeque.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/System/SIRPlatformTime.h>

#include <limits.h>
#include <new>
#include <stdlib.h>

// Thread-local ownership forbids worker-side blocking waits and teardown.
static thread_local SIRTaskScheduler *s_pRunningScheduler = nullptr;
static thread_local uint32_t s_nRunningWorker = UINT32_MAX;
static thread_local bool s_bRunningCompiled = false;
static constexpr uint32_t SIR_TASK_NONE = UINT32_MAX;
static constexpr uint32_t SIR_TASK_ATOMIC_QUEUE = UINT32_MAX - 1;

struct SIRTaskSlot
{
	sirTaskFunction_t pFunction;
	void *pContext;
	uint32_t nGeneration;
	uint32_t nNext;
	uint32_t nPrev;
	uint32_t nQueueWorker;
	uint32_t nIncomingHead;
	uint32_t nOutgoingHead;
	uint32_t nRemaining;
	uint32_t nCascadeNext;
	bool bCascadeQueued;
	std::atomic<SIRTaskState> eState;
	std::atomic<uint32_t> m_queueClaim{ 0 };
	SIRTaskPriority ePriority;
	SIRTaskExecutor eExecutor;
	bool bCancellationRequested;
	bool bMaySuspend;
};

struct SIRTaskEdge
{
	uint32_t nParent;
	uint32_t nChild;
	uint32_t nParentPrev;
	uint32_t nParentNext;
	uint32_t nChildPrev;
	uint32_t nChildNext;
};

struct alignas( 64 ) SIRTaskWorkerContext
{
	SIRTaskWorkerContext( SIRTaskScheduler *pOwner, uint32_t iWorker, const SIRContainerAllocator *pAllocator ) noexcept
		: pScheduler( pOwner ), nWorker( iWorker ),
		  m_local{ SIRWorkStealingDeque<uint64_t>( pAllocator ), SIRWorkStealingDeque<uint64_t>( pAllocator ), SIRWorkStealingDeque<uint64_t>( pAllocator ) },
		  m_compiled( pAllocator )
	{
	}
	SIRTaskScheduler *pScheduler;
	uint32_t nWorker;
	uint16_t m_locality = 0;
	uint32_t m_criticalStreak = 0;
	uint32_t m_normalStreak = 0;
	uint32_t m_victimCursor = 0;
	std::atomic<uint64_t> m_nStealAttempts{ 0 };
	std::atomic<uint64_t> m_nStealSucceeded{ 0 };
	std::atomic<uint64_t> m_nSleeps{ 0 };
	std::atomic<uint64_t> m_nProfileStart{ 0 };
	std::atomic<uint64_t> m_nProfileEnd{ 0 };
	std::atomic<uint64_t> m_nBusyNs{ 0 };
	std::atomic<uint64_t> m_nSleepNs{ 0 };
	std::atomic<uint64_t> m_nWakeToWorkNs{ 0 };
	std::atomic<uint64_t> m_nWakeSamples{ 0 };
	uint64_t m_nLastWake = 0;
	SIRWorkStealingDeque<uint64_t> m_local[3];
	SIRWorkStealingDeque<uint64_t> m_compiled;
};

static_assert( sizeof( SIRTaskSlot ) <= 64, "Scheduler task metadata exceeds one cache line" );
static_assert( sizeof( SIRTaskQueue ) <= 64, "Scheduler queue metadata exceeds one cache line" );

SIRTaskScheduler::SIRTaskScheduler( void ) noexcept
	: m_pMemory( nullptr ), m_pSlots( nullptr ), m_pEdges( nullptr ), m_pLocalQueues( nullptr ), m_pWorkerContexts( nullptr ), m_pWorkers( nullptr ), m_OwnerThread(),
	  m_ProviderOwners{}, m_bProviderBound{}, m_GlobalQueues{}, m_nFreeHead( SIR_TASK_NONE ), m_nFreeEdgeHead( SIR_TASK_NONE ), m_nDependencyCapacity( 0 ), m_nTaskCapacity( 0 ),
	  m_nWorkerCount( 0 ), m_nReadyCpu( 0 ), m_nActive( 0 ), m_nPendingProviders( 0 ), m_nExecutingProviders( 0 ), m_nSubmitted( 0 ), m_nExecuted( 0 ), m_nStealAttempts( 0 ),
	  m_nStealSucceeded( 0 ), m_bInitialized( false ), m_bClosing( false ), m_bEverInitialized( false )
{
	for ( uint32_t iQueue = 0; iQueue < static_cast<uint32_t>( SIRTaskExecutor::TaskExecCount ); ++iQueue ) {
		for ( uint32_t iPriority = 0; iPriority < 3; ++iPriority ) {
			m_GlobalQueues[iQueue].nHead[iPriority] = SIR_TASK_NONE;
			m_GlobalQueues[iQueue].nTail[iPriority] = SIR_TASK_NONE;
		}
	}
}

SIRTaskScheduler::~SIRTaskScheduler()
{
	if ( m_bInitialized && !shutdown() ) {
		SIR_CHECK( false );
	}
}

void *SIRTaskScheduler::allocateCompiledMetadata( void *pContext, size_t nBytes, size_t nAlignment ) noexcept
{
	SIRTaskScheduler& rScheduler = *static_cast<SIRTaskScheduler *>( pContext );
	void *pData = rScheduler.m_pMemory->allocateMetadata( nBytes, nAlignment, SIRMemoryDomain::MemoryDomainCore );
	if ( pData ) {
		rScheduler.m_nCompiledMetadataBytes += nBytes;
	}
	return pData;
}

void SIRTaskScheduler::releaseCompiledMetadata( void *, void *, size_t, size_t ) noexcept
{
	// Memory-manager metadata is monotonic and belongs to its initialization epoch.
}

bool SIRTaskScheduler::initializeCompiled( uint32_t nCapacity ) noexcept
{
	if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
		return false;
	}
	m_compiledAllocator = { this, allocateCompiledMetadata, releaseCompiledMetadata, 0, 0 };
	using Queue = SIRMPMCQueue<SIRCompiledCPUWork *>;
	void *pStorage = allocateCompiledMetadata( this, sizeof( Queue ), alignof( Queue ) );
	if ( !pStorage ) {
		return false;
	}
	m_pCompiledQueue = new ( pStorage ) Queue( &m_compiledAllocator );
	if ( !m_pCompiledQueue->initialize( nCapacity ) ) {
		m_pCompiledQueue->~Queue();
		m_pCompiledQueue = nullptr;
		return false;
	}
	return true;
}

bool SIRTaskScheduler::initializeCpuQueues( uint32_t nIngressCapacity, uint32_t nLocalCapacity ) noexcept
{
	if ( !SIRConcurrentRingOps::valid_capacity( nIngressCapacity ) || !SIRConcurrentRingOps::valid_capacity( nLocalCapacity ) ) {
		return false;
	}
	using Queue = SIRMPMCQueue<uint64_t>;
	for ( uint32_t iPriority = 0; iPriority < 3; ++iPriority ) {
		void *pStorage = allocateCompiledMetadata( this, sizeof( Queue ), alignof( Queue ) );
		if ( !pStorage ) {
			return false;
		}
		m_pCpuIngress[iPriority] = new ( pStorage ) Queue( &m_compiledAllocator );
		if ( !m_pCpuIngress[iPriority]->initialize( nIngressCapacity ) ) {
			return false;
		}
	}
	for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
		SIRTaskWorkerContext& rWorker = m_pWorkerContexts[iWorker];
		for ( uint32_t iPriority = 0; iPriority < 3; ++iPriority ) {
			if ( !rWorker.m_local[iPriority].initialize( nLocalCapacity ) ) {
				return false;
			}
		}
		if ( !rWorker.m_compiled.initialize( nLocalCapacity ) ) {
			return false;
		}
	}
	return true;
}

void SIRTaskScheduler::destroyCpuQueues( void ) noexcept
{
	using Queue = SIRMPMCQueue<uint64_t>;
	for ( Queue *& rpQueue : m_pCpuIngress ) {
		if ( rpQueue ) {
			rpQueue->~Queue();
			rpQueue = nullptr;
		}
	}
}

bool SIRTaskScheduler::init( SIRMemoryManager *pMemory, const SIRTaskSchedulerConfig& config ) noexcept
{
	if ( m_bEverInitialized || pMemory == nullptr || !pMemory->isInitialized() ) {
		return false;
	}
	if ( config.nTaskCapacity == 0 || config.nTaskCapacity == UINT32_MAX || ( static_cast<uint64_t>( config.nTaskCapacity ) * sizeof( SIRTaskSlot ) ) > SIZE_MAX ) {
		return false;
	}
	if ( ( static_cast<uint64_t>( config.nWorkerCount ) * sizeof( SIRThread ) ) > SIZE_MAX ||
		 ( static_cast<uint64_t>( config.nWorkerCount ) * sizeof( SIRTaskQueue ) ) > SIZE_MAX ||
		 ( static_cast<uint64_t>( config.nWorkerCount ) * sizeof( SIRTaskWorkerContext ) ) > SIZE_MAX ) {
		return false;
	}

	const uint64_t nEdgeCapacity = config.nDependencyCapacity != 0 ? config.nDependencyCapacity : static_cast<uint64_t>( config.nTaskCapacity ) * 4;
	if ( nEdgeCapacity == 0 || nEdgeCapacity >= UINT32_MAX || nEdgeCapacity > SIZE_MAX / sizeof( SIRTaskEdge ) ) {
		return false;
	}

	if ( !m_ownerEvent.isOpen() && m_ownerEvent.create() != SIRSemaphoreResult::SemaphoreOk ) {
		return false;
	}
	for ( SIRSemaphore& rEvent : m_providerEvents ) {
		if ( !rEvent.isOpen() && rEvent.create() != SIRSemaphoreResult::SemaphoreOk ) {
			return false;
		}
	}
	// The backing allocator provides stable, SIR-attributed scheduler metadata.
	// No allocations are performed from worker or dependency hot paths.
	void *pSlotMemory =
		pMemory->allocateMetadata( static_cast<uint64_t>( config.nTaskCapacity ) * sizeof( SIRTaskSlot ), alignof( SIRTaskSlot ), SIRMemoryDomain::MemoryDomainCore );
	void *pThreadMemory = config.nWorkerCount == 0 ? nullptr
												   : pMemory->allocateMetadata( static_cast<uint64_t>( config.nWorkerCount ) * sizeof( SIRThread ), alignof( SIRThread ),
																				SIRMemoryDomain::MemoryDomainCore );
	void *pQueueMemory = config.nWorkerCount == 0 ? nullptr
												  : pMemory->allocateMetadata( static_cast<uint64_t>( config.nWorkerCount ) * sizeof( SIRTaskQueue ), alignof( SIRTaskQueue ),
																			   SIRMemoryDomain::MemoryDomainCore );
	void *pContextMemory = config.nWorkerCount == 0 ? nullptr
													: pMemory->allocateMetadata( static_cast<uint64_t>( config.nWorkerCount ) * sizeof( SIRTaskWorkerContext ),
																				 alignof( SIRTaskWorkerContext ), SIRMemoryDomain::MemoryDomainCore );
	void *pEdgeMemory = pMemory->allocateMetadata( nEdgeCapacity * sizeof( SIRTaskEdge ), alignof( SIRTaskEdge ), SIRMemoryDomain::MemoryDomainCore );
	void *pNotifications = pMemory->allocateMetadata( uint64_t( config.nTaskCapacity ) * sizeof( SIRTaskTerminalNotification * ), alignof( SIRTaskTerminalNotification * ),
													  SIRMemoryDomain::MemoryDomainCore );
	if ( pSlotMemory == nullptr ) {
		return false;
	}
	if ( config.nWorkerCount != 0 ) {
		if ( pThreadMemory == nullptr || pQueueMemory == nullptr || pContextMemory == nullptr ) {
			return false;
		}
	}
	if ( pEdgeMemory == nullptr || pNotifications == nullptr ) {
		return false;
	}

	m_pMemory = pMemory;
	m_pSlots = static_cast<SIRTaskSlot *>( pSlotMemory );
	m_terminalNotifications = static_cast<SIRTaskTerminalNotification **>( pNotifications );
	m_pEdges = static_cast<SIRTaskEdge *>( pEdgeMemory );
	m_nDependencyCapacity = static_cast<uint32_t>( nEdgeCapacity );
	for ( uint32_t iEdge = 0; iEdge < m_nDependencyCapacity; ++iEdge ) {
		m_pEdges[iEdge].nParentNext = iEdge + 1 == m_nDependencyCapacity ? SIR_TASK_NONE : iEdge + 1;
	}
	m_nFreeEdgeHead = 0;
	m_pWorkers = static_cast<SIRThread *>( pThreadMemory );
	m_pLocalQueues = static_cast<SIRTaskQueue *>( pQueueMemory );
	m_pWorkerContexts = static_cast<SIRTaskWorkerContext *>( pContextMemory );
	for ( uint32_t iWorker = 0; iWorker < config.nWorkerCount; ++iWorker ) {
		new ( m_pLocalQueues + iWorker ) SIRTaskQueue{};
		new ( m_pWorkerContexts + iWorker ) SIRTaskWorkerContext( this, iWorker, &m_compiledAllocator );
		m_pWorkerContexts[iWorker].m_locality = config.pWorkerLocalityGroups ? config.pWorkerLocalityGroups[iWorker] : 0;
		m_pWorkerContexts[iWorker].m_victimCursor = iWorker;
		m_pLocalQueues[iWorker].nCriticalStreak = 0;
		m_pLocalQueues[iWorker].nNormalStreak = 0;
		for ( uint32_t iPriority = 0; iPriority < 3; ++iPriority ) {
			m_pLocalQueues[iWorker].nHead[iPriority] = SIR_TASK_NONE;
			m_pLocalQueues[iWorker].nTail[iPriority] = SIR_TASK_NONE;
		}
	}
	m_nTaskCapacity = config.nTaskCapacity;
	m_nWorkerCount = config.nWorkerCount;
	m_nMetadataBytes = uint64_t( m_nTaskCapacity ) * sizeof( SIRTaskSlot ) + nEdgeCapacity * sizeof( SIRTaskEdge ) +
					   uint64_t( m_nWorkerCount ) * ( sizeof( SIRThread ) + sizeof( SIRTaskQueue ) + sizeof( SIRTaskWorkerContext ) ) +
					   uint64_t( m_nTaskCapacity ) * sizeof( SIRTaskTerminalNotification * );
	uint32_t nCompiledCapacity = config.nCompiledCapacity;
	if ( !nCompiledCapacity ) {
		nCompiledCapacity = 2;
		const uint32_t nTarget = std::min( config.nTaskCapacity, 256u );
		while ( nCompiledCapacity < nTarget ) {
			nCompiledCapacity *= 2;
		}
	}
	if ( !initializeCompiled( nCompiledCapacity ) ) {
		for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
			m_pWorkerContexts[iWorker].~SIRTaskWorkerContext();
			m_pLocalQueues[iWorker].~SIRTaskQueue();
		}
		return false;
	}
	const uint32_t nIngressCapacity = config.nCpuIngressCapacity ? config.nCpuIngressCapacity : std::min( nCompiledCapacity, 64u );
	const uint32_t nLocalCapacity = config.nWorkerQueueCapacity ? config.nWorkerQueueCapacity : 16u;
	if ( !initializeCpuQueues( nIngressCapacity, nLocalCapacity ) ) {
		for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
			m_pWorkerContexts[iWorker].~SIRTaskWorkerContext();
			m_pLocalQueues[iWorker].~SIRTaskQueue();
		}
		destroyCpuQueues();
		using Queue = SIRMPMCQueue<SIRCompiledCPUWork *>;
		m_pCompiledQueue->~Queue();
		m_pCompiledQueue = nullptr;
		return false;
	}
	m_profileWorkers = config.m_profileWorkers;
	m_nStealBatch = std::min( config.nStealBatch, nLocalCapacity );
	m_nIdleSpinMinimum = config.nIdleSpinMinimum;
	m_nIdleSpinMaximum = std::max( config.nIdleSpinMinimum, config.nIdleSpinMaximum );
	m_nMetadataBytes += m_nCompiledMetadataBytes;
	m_nRequestedStackBytes = uint64_t( config.nWorkerCount ) * config.nWorkerStackBytes;
	m_OwnerThread = SIRThread::currentThreadId();
	for ( uint32_t iSlot = 0; iSlot < m_nTaskCapacity; ++iSlot ) {
		SIRTaskSlot& slot = *new ( m_pSlots + iSlot ) SIRTaskSlot{};
		m_terminalNotifications[iSlot] = nullptr;
		slot.pFunction = nullptr;
		slot.pContext = nullptr;
		slot.nGeneration = 1;
		slot.nNext = iSlot + 1 == m_nTaskCapacity ? SIR_TASK_NONE : iSlot + 1;
		slot.nPrev = SIR_TASK_NONE;
		slot.nQueueWorker = SIR_TASK_NONE;
		slot.nIncomingHead = SIR_TASK_NONE;
		slot.nOutgoingHead = SIR_TASK_NONE;
		slot.nRemaining = 0;
		slot.nCascadeNext = SIR_TASK_NONE;
		slot.bCascadeQueued = false;
		slot.eState = SIRTaskState::TaskInvalid;
		slot.ePriority = SIRTaskPriority::TaskPriorityNormal;
		slot.eExecutor = SIRTaskExecutor::TaskExecCpu;
		slot.bCancellationRequested = false;
		slot.bMaySuspend = false;
	}
	m_nFreeHead = 0;
	m_bInitialized = true;
	m_bEverInitialized = true;
	for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
		new ( m_pWorkers + iWorker ) SIRThread();
	}
	for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
		if ( !m_pWorkers[iWorker].start( &SIRTaskScheduler::workerEntry, &m_pWorkerContexts[iWorker], config.nWorkerStackBytes ) ) {
			shutdown();
			return false;
		}
	}
	return true;
}

bool SIRTaskScheduler::shutdown( void ) noexcept
{
	if ( !m_bInitialized || s_pRunningScheduler == this || !SIRThread::isCurrentThread( m_OwnerThread ) ) {
		return false;
	}
	m_Mutex.lock();
	// A provider may have queued GPU/physics/audio commands which still refer
	// to task context and SIR-owned memory. Never invalidate those resources.
	const bool bProviderActive = m_nPendingProviders != 0 || m_nExecutingProviders != 0 || m_nManagedTasks != 0;
	// External provider owners must stop and join before scheduler destruction.
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( m_bProviderWaiting[i] ) {
			wakeProviderLocked( i );
			m_Mutex.unlock();
			return false;
		}
	}
	if ( bProviderActive || m_nCompiledOutstanding.load() != 0 || m_nTerminalNotifications != 0 ) {
		m_Mutex.unlock();
		return false;
	}
	m_bClosing = true;
	for ( uint32_t iSlot = 0; iSlot < m_nTaskCapacity; ++iSlot ) {
		SIRTaskSlot& slot = m_pSlots[iSlot];
		const SIRTaskState eState = slot.eState.load();
		if ( eState == SIRTaskState::TaskQueued || eState == SIRTaskState::TaskBlocked ) {
			cancelTreeLocked( iSlot );
		} else if ( eState == SIRTaskState::TaskRunning ) {
			slot.bCancellationRequested = true;
		}
	}
	m_Ready.notifyAll();
	m_Finished.notifyAll();
	m_Mutex.unlock();

	bool bJoined = true;
	for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
		if ( !m_pWorkers[iWorker].join() ) {
			bJoined = false;
		}
	}
	if ( !bJoined ) {
		return false;
	}
	m_Mutex.lock();
	for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
		m_pWorkers[iWorker].~SIRThread();
		m_pLocalQueues[iWorker].~SIRTaskQueue();
		m_nStealAttempts.fetch_add( m_pWorkerContexts[iWorker].m_nStealAttempts.load( std::memory_order_relaxed ), std::memory_order_relaxed );
		m_nStealSucceeded.fetch_add( m_pWorkerContexts[iWorker].m_nStealSucceeded.load( std::memory_order_relaxed ), std::memory_order_relaxed );
		m_nRetiredWorkerSleeps += m_pWorkerContexts[iWorker].m_nSleeps.load( std::memory_order_relaxed );
		const SIRTaskWorkerContext& rProfile = m_pWorkerContexts[iWorker];
		m_nRetiredBusyNs += rProfile.m_nBusyNs.load( std::memory_order_relaxed );
		m_nRetiredSleepNs += rProfile.m_nSleepNs.load( std::memory_order_relaxed );
		m_nRetiredLifetimeNs += rProfile.m_nProfileEnd.load( std::memory_order_relaxed ) - rProfile.m_nProfileStart.load( std::memory_order_relaxed );
		m_nRetiredWakeNs += rProfile.m_nWakeToWorkNs.load( std::memory_order_relaxed );
		m_nRetiredWakeSamples += rProfile.m_nWakeSamples.load( std::memory_order_relaxed );
		m_pWorkerContexts[iWorker].~SIRTaskWorkerContext();
	}
	destroyCpuQueues();
	using Queue = SIRMPMCQueue<SIRCompiledCPUWork *>;
	m_pCompiledQueue->~Queue();
	m_pCompiledQueue = nullptr;
	m_bInitialized = false;
	m_Finished.notifyAll();
	m_Mutex.unlock();
	return true;
}

bool SIRTaskScheduler::isCurrentHandleLocked( SIRTaskHandle task ) const noexcept
{
	return m_bInitialized && task.nSlot < m_nTaskCapacity && task.nGeneration != 0 && m_pSlots[task.nSlot].nGeneration == task.nGeneration &&
		   m_pSlots[task.nSlot].eState != SIRTaskState::TaskInvalid;
}

// A queue ticket contains both the slot index and its generation. Publish the
// claim before exposing the ticket, so a consumer never observes uninitialized
// slot contents. Only the owning worker may push onto its local deque; other
// submitters use ingress. Roll back the claim and ready count on queue overflow.
bool SIRTaskScheduler::enqueueAtomicCPU( uint32_t iSlot, uint32_t iPriority ) noexcept
{
	SIRTaskSlot& rSlot = m_pSlots[iSlot];
	const uint64_t nTicket = ( uint64_t( rSlot.nGeneration ) << 32 ) | iSlot;
	rSlot.nQueueWorker = SIR_TASK_ATOMIC_QUEUE;
	rSlot.m_queueClaim.store( rSlot.nGeneration, std::memory_order_release );
	m_nReadyCpu.fetch_add( 1, std::memory_order_relaxed );
	bool bQueued = false;
	if ( s_pRunningScheduler == this && s_nRunningWorker < m_nWorkerCount ) {
		bQueued = m_pWorkerContexts[s_nRunningWorker].m_local[iPriority].try_push_owner( nTicket );
	}
	if ( !bQueued ) {
		bQueued = m_pCpuIngress[iPriority]->push( nTicket );
	}
	if ( bQueued ) {
		++m_nAtomicCpuEnqueues;
		return true;
	}
	// Cancellation can leave bounded tombstones in a concurrent queue. The
	// existing intrusive overflow path preserves admission even under saturation.
	rSlot.m_queueClaim.store( 0, std::memory_order_relaxed );
	m_nReadyCpu.fetch_sub( 1, std::memory_order_relaxed );
	++m_nCpuQueueFallbacks;
	return false;
}

// The atomic claim arbitrates between cancellation and execution. A stale ticket
// cannot claim a newer generation, even if its physical slot has been recycled.
// After a successful claim the worker owns the callback until terminal completion;
// no slot can be released merely because its queue entry has been removed.
uint32_t SIRTaskScheduler::claimCpuTicket( uint64_t nTicket ) noexcept
{
	const uint32_t iSlot = static_cast<uint32_t>( nTicket );
	uint32_t nGeneration = static_cast<uint32_t>( nTicket >> 32 );
	SIRTaskSlot& rSlot = m_pSlots[iSlot];
	if ( !rSlot.m_queueClaim.compare_exchange_strong( nGeneration, 0, std::memory_order_acq_rel ) ) {
		return SIR_TASK_NONE;
	}
	// Only the winner (worker or canceller) may transition this queued slot.
	rSlot.eState.store( SIRTaskState::TaskRunning, std::memory_order_release );
	m_nReadyCpu.fetch_sub( 1, std::memory_order_relaxed );
	return iSlot;
}

// The caller is the sole owner of an already-drained destination deque.
// Concurrent thieves can only increase its free capacity. Do not use the
// producer-phase batch-steal operation: the victim may still pop its own work.
static void stealAdditionalTickets( SIRWorkStealingDeque<uint64_t>& rSource, SIRWorkStealingDeque<uint64_t>& rDestination, uint32_t nLimit,
									std::atomic<uint64_t>& rSuccesses ) noexcept
{
	for ( uint32_t i = 0; i < nLimit; ++i ) {
		uint64_t nTicket = 0;
		if ( !rSource.try_steal( nTicket ) ) {
			break;
		}
		if ( !rDestination.try_push_owner( nTicket ) ) {
			SIR_CHECK( false );
			std::abort();
		}
		rSuccesses.fetch_add( 1, std::memory_order_relaxed );
	}
}

// Search local work first, then shared ingress, then steal. Canceled tickets are
// consumed without dereferencing their callbacks. An external assistant may
// steal but cannot act as the owner of any worker's deque. Locality groups are
// hints for victim selection, not CPU affinity or an execution requirement.
uint32_t SIRTaskScheduler::popCpuPriority( uint32_t iWorker, uint32_t iPriority ) noexcept
{
	uint64_t nTicket = 0;
	if ( iWorker < m_nWorkerCount ) {
		SIRWorkStealingDeque<uint64_t>& rLocal = m_pWorkerContexts[iWorker].m_local[iPriority];
		while ( rLocal.try_pop_owner( nTicket ) ) {
			const uint32_t iSlot = claimCpuTicket( nTicket );
			if ( iSlot != SIR_TASK_NONE ) {
				return iSlot;
			}
		}
	}
	while ( m_pCpuIngress[iPriority]->pop( nTicket ) ) {
		const uint32_t iSlot = claimCpuTicket( nTicket );
		if ( iSlot != SIR_TASK_NONE ) {
			return iSlot;
		}
	}
	const bool bWorker = iWorker < m_nWorkerCount;
	const uint32_t iStart = bWorker ? m_pWorkerContexts[iWorker].m_victimCursor : 0;
	// Prefer workers in the same caller-configured locality group, then other groups.
	for ( uint32_t iPhase = 0; iPhase < ( bWorker ? 2u : 1u ); ++iPhase ) {
		for ( uint32_t iOffset = 0; iOffset < m_nWorkerCount; ++iOffset ) {
			const uint32_t iVictim = ( iStart + iOffset ) % m_nWorkerCount;
			if ( iVictim == iWorker ) {
				continue;
			}
			SIRTaskWorkerContext& rVictim = m_pWorkerContexts[iVictim];
			if ( bWorker && ( rVictim.m_locality == m_pWorkerContexts[iWorker].m_locality ) != ( iPhase == 0 ) ) {
				continue;
			}
			SIRWorkStealingDeque<uint64_t>& rQueue = rVictim.m_local[iPriority];
			if ( !rQueue.may_have_work() ) {
				continue;
			}
			std::atomic<uint64_t>& rAttempts = bWorker ? m_pWorkerContexts[iWorker].m_nStealAttempts : m_nStealAttempts;
			std::atomic<uint64_t>& rSuccesses = bWorker ? m_pWorkerContexts[iWorker].m_nStealSucceeded : m_nStealSucceeded;
			rAttempts.fetch_add( 1, std::memory_order_relaxed );
			while ( rQueue.try_steal( nTicket ) ) {
				const uint32_t iSlot = claimCpuTicket( nTicket );
				if ( iSlot == SIR_TASK_NONE ) {
					continue;
				}
				rSuccesses.fetch_add( 1, std::memory_order_relaxed );
				if ( bWorker ) {
					m_pWorkerContexts[iWorker].m_victimCursor = ( iVictim + 1 ) % m_nWorkerCount;
					stealAdditionalTickets( rQueue, m_pWorkerContexts[iWorker].m_local[iPriority], m_nStealBatch, rSuccesses );
				}
				return iSlot;
			}
		}
	}
	return SIR_TASK_NONE;
}

// Keep priority streaks local to the consumer to avoid a shared hot counter.
// After sustained critical or normal work, probe the lower priorities first.
// This is a fairness policy for this consumer, not a global latency guarantee.
uint32_t SIRTaskScheduler::dequeueAtomicCPU( uint32_t iWorker ) noexcept
{
	uint32_t& rCritical = iWorker < m_nWorkerCount ? m_pWorkerContexts[iWorker].m_criticalStreak : m_nOwnerCriticalStreak;
	uint32_t& rNormal = iWorker < m_nWorkerCount ? m_pWorkerContexts[iWorker].m_normalStreak : m_nOwnerNormalStreak;
	uint32_t priorities[3] = { 0, 1, 2 };
	if ( rNormal >= 4 ) {
		priorities[0] = 2;
		priorities[1] = 0;
		priorities[2] = 1;
	} else if ( rCritical >= 8 ) {
		priorities[0] = 1;
		priorities[1] = 2;
		priorities[2] = 0;
	}
	for ( uint32_t iPriority : priorities ) {
		const uint32_t iSlot = popCpuPriority( iWorker, iPriority );
		if ( iSlot == SIR_TASK_NONE ) {
			continue;
		}
		if ( iPriority == 0 ) {
			rCritical = std::min( rCritical + 1, 8u );
		} else if ( iPriority == 1 ) {
			rCritical = 0;
			rNormal = std::min( rNormal + 1, 4u );
		} else {
			rCritical = 0;
			rNormal = 0;
		}
		return iSlot;
	}
	return SIR_TASK_NONE;
}

void SIRTaskScheduler::enqueueLocked( uint32_t nSlot ) noexcept
{
	SIRTaskSlot& slot = m_pSlots[nSlot];
	const uint32_t nExecutor = static_cast<uint32_t>( slot.eExecutor );
	const uint32_t nPriority = static_cast<uint32_t>( slot.ePriority );
	if ( slot.eExecutor == SIRTaskExecutor::TaskExecCpu && enqueueAtomicCPU( nSlot, nPriority ) ) {
		if ( !m_nWorkerCount ) {
			notifyOwnerLocked();
		}
		return;
	}
	// External CPU producers distribute ready work across the worker queues.
	// Worker-generated work stays local; owner-affine tasks retain FIFO ingress.
	uint32_t nWorker = SIR_TASK_NONE;
	if ( slot.eExecutor == SIRTaskExecutor::TaskExecCpu && m_nWorkerCount ) {
		if ( s_pRunningScheduler == this && s_nRunningWorker < m_nWorkerCount ) {
			nWorker = s_nRunningWorker;
		} else {
			nWorker = m_nNextIngress;
			m_nNextIngress = ( m_nNextIngress + 1 ) % m_nWorkerCount;
		}
	}
	SIRTaskQueue& queue = nWorker == SIR_TASK_NONE ? m_GlobalQueues[nExecutor] : m_pLocalQueues[nWorker];
	SIRScopedLock<SIRSpinLock> lock( queue.m_lock );
	slot.nQueueWorker = nWorker;
	slot.nPrev = queue.nTail[nPriority];
	slot.nNext = SIR_TASK_NONE;
	if ( slot.nPrev == SIR_TASK_NONE ) {
		queue.nHead[nPriority] = nSlot;
	} else {
		m_pSlots[slot.nPrev].nNext = nSlot;
	}
	queue.nTail[nPriority] = nSlot;
	queue.m_nCount.fetch_add( 1, std::memory_order_release );
	if ( slot.eExecutor == SIRTaskExecutor::TaskExecCpu ) {
		++m_nReadyCpu;
		if ( !m_nWorkerCount ) {
			notifyOwnerLocked();
		}
	} else if ( slot.eExecutor == SIRTaskExecutor::TaskExecMain ) {
		notifyOwnerLocked();
	} else {
		wakeProviderLocked( nExecutor - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender ) );
	}
}

void SIRTaskScheduler::unlinkQueueSlot( SIRTaskQueue& queue, uint32_t nSlot ) noexcept
{
	SIRTaskSlot& slot = m_pSlots[nSlot];
	const uint32_t nPriority = static_cast<uint32_t>( slot.ePriority );
	if ( slot.nPrev == SIR_TASK_NONE ) {
		queue.nHead[nPriority] = slot.nNext;
	} else {
		m_pSlots[slot.nPrev].nNext = slot.nNext;
	}
	if ( slot.nNext == SIR_TASK_NONE ) {
		queue.nTail[nPriority] = slot.nPrev;
	} else {
		m_pSlots[slot.nNext].nPrev = slot.nPrev;
	}
	slot.nPrev = SIR_TASK_NONE;
	slot.nNext = SIR_TASK_NONE;
	queue.m_nCount.fetch_sub( 1, std::memory_order_release );
	if ( slot.eExecutor == SIRTaskExecutor::TaskExecCpu ) {
		--m_nReadyCpu;
	}
}

// Concurrent CPU tickets are removed lazily: a successful claim cancellation
// makes the queued ticket inert. If execution already won the CAS, request
// cooperative cancellation instead of releasing the running slot. Intrusive
// queues use their own lock for the equivalent unlink operation.
bool SIRTaskScheduler::cancelQueuedLocked( uint32_t nSlot ) noexcept
{
	SIRTaskSlot& slot = m_pSlots[nSlot];
	if ( slot.nQueueWorker == SIR_TASK_ATOMIC_QUEUE ) {
		uint32_t nGeneration = slot.nGeneration;
		if ( !slot.m_queueClaim.compare_exchange_strong( nGeneration, 0, std::memory_order_acq_rel ) ) {
			slot.bCancellationRequested = true;
			return false;
		}
		m_nReadyCpu.fetch_sub( 1, std::memory_order_relaxed );
		slot.eState.store( SIRTaskState::TaskCancelled, std::memory_order_release );
		return true;
	}
	SIRTaskQueue& queue = slot.nQueueWorker == SIR_TASK_NONE ? m_GlobalQueues[static_cast<uint32_t>( slot.eExecutor )] : m_pLocalQueues[slot.nQueueWorker];
	SIRScopedLock<SIRSpinLock> lock( queue.m_lock );
	if ( slot.eState != SIRTaskState::TaskQueued ) {
		// A worker acquired the task before cancellation could remove it.
		slot.bCancellationRequested = true;
		return false;
	}
	unlinkQueueSlot( queue, nSlot );
	slot.eState = SIRTaskState::TaskCancelled;
	return true;
}

uint32_t SIRTaskScheduler::selectPriorityLocked( SIRTaskQueue& queue ) noexcept
{
	const bool bCritical = queue.nHead[static_cast<uint32_t>( SIRTaskPriority::TaskPriorityCritical )] != SIR_TASK_NONE;
	const bool bNormal = queue.nHead[static_cast<uint32_t>( SIRTaskPriority::TaskPriorityNormal )] != SIR_TASK_NONE;
	const bool bBackground = queue.nHead[static_cast<uint32_t>( SIRTaskPriority::TaskPriorityBackground )] != SIR_TASK_NONE;
	const bool bOnlyCritical = !bNormal && !bBackground;
	if ( bCritical && ( queue.nCriticalStreak < 8 || bOnlyCritical ) ) {
		++queue.nCriticalStreak;
		return static_cast<uint32_t>( SIRTaskPriority::TaskPriorityCritical );
	}
	if ( bNormal && ( queue.nNormalStreak < 4 || !bBackground ) ) {
		queue.nCriticalStreak = 0;
		++queue.nNormalStreak;
		return static_cast<uint32_t>( SIRTaskPriority::TaskPriorityNormal );
	}
	if ( bBackground ) {
		queue.nCriticalStreak = 0;
		queue.nNormalStreak = 0;
		return static_cast<uint32_t>( SIRTaskPriority::TaskPriorityBackground );
	}
	return SIR_TASK_NONE;
}

uint32_t SIRTaskScheduler::dequeueQueueLocked( SIRTaskQueue& queue, bool bFromTail ) noexcept
{
	if ( !queue.m_nCount.load( std::memory_order_acquire ) ) {
		return SIR_TASK_NONE;
	}
	SIRScopedLock<SIRSpinLock> lock( queue.m_lock );
	const uint32_t nPriority = selectPriorityLocked( queue );
	if ( nPriority == SIR_TASK_NONE ) {
		return SIR_TASK_NONE;
	}
	const uint32_t nSlot = bFromTail ? queue.nTail[nPriority] : queue.nHead[nPriority];
	unlinkQueueSlot( queue, nSlot );
	m_pSlots[nSlot].eState = SIRTaskState::TaskRunning;
	return nSlot;
}

uint32_t SIRTaskScheduler::dequeueLocked( SIRTaskExecutor eExecutor, uint32_t nWorker ) noexcept
{
	if ( eExecutor != SIRTaskExecutor::TaskExecCpu ) {
		return dequeueQueueLocked( m_GlobalQueues[static_cast<uint32_t>( eExecutor )], false );
	}
	if ( !m_nReadyCpu.load( std::memory_order_acquire ) ) {
		return SIR_TASK_NONE;
	}
	// Drain bounded overflow before concurrent ingress, preventing saturation
	// from starving the tasks that could not enter the atomic queues.
	if ( nWorker < m_nWorkerCount ) {
		const uint32_t iSlot = dequeueQueueLocked( m_pLocalQueues[nWorker], true );
		if ( iSlot != SIR_TASK_NONE ) {
			return iSlot;
		}
	}
	uint32_t iSlot = dequeueQueueLocked( m_GlobalQueues[static_cast<uint32_t>( SIRTaskExecutor::TaskExecCpu )], false );
	if ( iSlot != SIR_TASK_NONE ) {
		return iSlot;
	}
	for ( uint32_t i = 0; i < m_nWorkerCount; ++i ) {
		if ( i == nWorker || !m_pLocalQueues[i].m_nCount.load( std::memory_order_relaxed ) ) {
			continue;
		}
		iSlot = dequeueQueueLocked( m_pLocalQueues[i], false );
		if ( iSlot != SIR_TASK_NONE ) {
			return iSlot;
		}
	}
	return dequeueAtomicCPU( nWorker );
}

// Compiled records are caller-owned, stable objects, not generation-tagged task
// slots. Idle-to-Queued arbitration prevents duplicate submissions. Reserve the
// ready/outstanding counts before publication; if both queues reject the record,
// restore Idle and both counts so the caller may retry.
bool SIRTaskScheduler::publishCompiled( SIRCompiledCPUWork& rWork ) noexcept
{
	SIRCompiledWorkState eIdle = SIRCompiledWorkState::Idle;
	if ( !rWork.m_eState.compare_exchange_strong( eIdle, SIRCompiledWorkState::Queued ) ) {
		return false;
	}
	m_nCompiledOutstanding.fetch_add( 1, std::memory_order_relaxed );
	m_nCompiledReady.fetch_add( 1, std::memory_order_seq_cst );
	bool bQueued = false;
	if ( s_pRunningScheduler == this && s_nRunningWorker < m_nWorkerCount ) {
		const uint64_t nTicket = static_cast<uint64_t>( reinterpret_cast<uintptr_t>( &rWork ) );
		bQueued = m_pWorkerContexts[s_nRunningWorker].m_compiled.try_push_owner( nTicket );
		if ( bQueued ) {
			m_nCompiledLocalEnqueues.fetch_add( 1, std::memory_order_relaxed );
		}
	}
	if ( !bQueued ) {
		bQueued = m_pCompiledQueue->push( &rWork );
	}
	if ( !bQueued ) {
		m_nCompiledReady.fetch_sub( 1, std::memory_order_seq_cst );
		m_nCompiledOutstanding.fetch_sub( 1, std::memory_order_relaxed );
		rWork.m_eState.store( SIRCompiledWorkState::Idle, std::memory_order_release );
		return false;
	}
	m_nCompiledSubmitted.fetch_add( 1, std::memory_order_relaxed );
	return true;
}

bool SIRTaskScheduler::submitCompiled( SIRCompiledCPUWork& rWork ) noexcept
{
	if ( !rWork.m_pFunction ) {
		return false;
	}
	// An active compiled callback keeps the scheduler alive; it may publish
	// another record without taking the dynamic graph/slot mutex.
	if ( s_pRunningScheduler == this && s_bRunningCompiled ) {
		if ( m_bClosing || !publishCompiled( rWork ) ) {
			return false;
		}
		if ( m_nSleepingWorkers.load( std::memory_order_seq_cst ) ) {
			SIRScopedLock<SIRMutex> lock( m_Mutex );
			m_Ready.notifyOne();
		}
		return true;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !m_bInitialized || m_bClosing || !publishCompiled( rWork ) ) {
		return false;
	}
	if ( !m_nWorkerCount ) {
		notifyOwnerLocked();
	}
	if ( m_nSleepingWorkers.load( std::memory_order_seq_cst ) ) {
		m_Ready.notifyOne();
	}
	return true;
}

bool SIRTaskScheduler::popCompiled( SIRCompiledCPUWork *& rpWork ) noexcept
{
	const uint32_t iWorker = s_nRunningWorker;
	uint64_t nTicket = 0;
	if ( iWorker < m_nWorkerCount && m_pWorkerContexts[iWorker].m_compiled.try_pop_owner( nTicket ) ) {
		rpWork = reinterpret_cast<SIRCompiledCPUWork *>( static_cast<uintptr_t>( nTicket ) );
		return true;
	}
	if ( m_pCompiledQueue->pop( rpWork ) ) {
		return true;
	}
	const bool bWorker = iWorker < m_nWorkerCount;
	const uint32_t iStart = bWorker ? m_pWorkerContexts[iWorker].m_victimCursor : 0;
	for ( uint32_t iPhase = 0; iPhase < ( bWorker ? 2u : 1u ); ++iPhase ) {
		for ( uint32_t iOffset = 0; iOffset < m_nWorkerCount; ++iOffset ) {
			const uint32_t iVictim = ( iStart + iOffset ) % m_nWorkerCount;
			if ( iVictim == iWorker ) {
				continue;
			}
			SIRTaskWorkerContext& rVictim = m_pWorkerContexts[iVictim];
			if ( bWorker && ( rVictim.m_locality == m_pWorkerContexts[iWorker].m_locality ) != ( iPhase == 0 ) ) {
				continue;
			}
			if ( !rVictim.m_compiled.may_have_work() ) {
				continue;
			}
			std::atomic<uint64_t>& rAttempts = bWorker ? m_pWorkerContexts[iWorker].m_nStealAttempts : m_nStealAttempts;
			std::atomic<uint64_t>& rSuccesses = bWorker ? m_pWorkerContexts[iWorker].m_nStealSucceeded : m_nStealSucceeded;
			rAttempts.fetch_add( 1, std::memory_order_relaxed );
			if ( rVictim.m_compiled.try_steal( nTicket ) ) {
				rSuccesses.fetch_add( 1, std::memory_order_relaxed );
				rpWork = reinterpret_cast<SIRCompiledCPUWork *>( static_cast<uintptr_t>( nTicket ) );
				if ( bWorker ) {
					m_pWorkerContexts[iWorker].m_victimCursor = ( iVictim + 1 ) % m_nWorkerCount;
					stealAdditionalTickets( rVictim.m_compiled, m_pWorkerContexts[iWorker].m_compiled, m_nStealBatch, rSuccesses );
				}
				return true;
			}
		}
	}
	return false;
}

// ReservedInline is an exclusive claim made by the frame owner before dispatch.
// It prevents a queued worker from executing the same record while the owner
// runs its callback. The final Complete store hands the record back to its owner.
bool SIRTaskScheduler::runCompiledInline( SIRCompiledCPUWork& rWork ) noexcept
{
	if ( !m_bInitialized || m_bClosing || s_pRunningScheduler == this ) {
		return false;
	}
	if ( !SIRThread::isCurrentThread( m_OwnerThread ) || !rWork.m_pFunction ) {
		return false;
	}
	SIRCompiledWorkState eReserved = SIRCompiledWorkState::ReservedInline;
	if ( !rWork.m_eState.compare_exchange_strong( eReserved, SIRCompiledWorkState::Running ) ) {
		return false;
	}
	m_nCompiledOutstanding.fetch_add( 1, std::memory_order_relaxed );
	m_nCompiledSubmitted.fetch_add( 1, std::memory_order_relaxed );
	SIRTaskScheduler *pPrevious = s_pRunningScheduler;
	s_pRunningScheduler = this;
	s_bRunningCompiled = true;
	rWork.m_pFunction( rWork.m_pContext );
	s_bRunningCompiled = false;
	s_pRunningScheduler = pPrevious;
	m_nCompiledExecuted.fetch_add( 1, std::memory_order_relaxed );
	m_nCompiledOutstanding.fetch_sub( 1, std::memory_order_release );
	rWork.m_eState.store( SIRCompiledWorkState::Complete, std::memory_order_seq_cst );
	if ( m_nCompiledWaiters.load( std::memory_order_seq_cst ) ) {
		SIRScopedLock<SIRMutex> lock( m_Mutex );
		m_Finished.notifyAll();
	}
	return true;
}

bool SIRTaskScheduler::tryRunCompiled( void ) noexcept
{
	if ( !m_nCompiledReady.load( std::memory_order_relaxed ) ) {
		return false;
	}
	SIRCompiledCPUWork *pWork = nullptr;
	if ( !popCompiled( pWork ) ) {
		return false;
	}
	m_nCompiledReady.fetch_sub( 1, std::memory_order_relaxed );
	pWork->m_eState.store( SIRCompiledWorkState::Running, std::memory_order_release );
	s_bRunningCompiled = true;
	const uint64_t nProfileStart = beginWorkerProfile( s_nRunningWorker );
	pWork->m_pFunction( pWork->m_pContext );
	endWorkerProfile( s_nRunningWorker, nProfileStart );
	s_bRunningCompiled = false;
	m_nCompiledExecuted.fetch_add( 1, std::memory_order_relaxed );
	// Last access to the caller-owned record. The waiter handshake uses the
	// sequentially consistent order to avoid a missed notification.
	m_nCompiledOutstanding.fetch_sub( 1, std::memory_order_release );
	pWork->m_eState.store( SIRCompiledWorkState::Complete, std::memory_order_seq_cst );
	if ( m_nCompiledWaiters.load( std::memory_order_seq_cst ) ) {
		SIRScopedLock<SIRMutex> lock( m_Mutex );
		m_Finished.notifyAll();
	}
	return true;
}

// Register the waiter before inspecting completion. Together with the producer's
// sequentially consistent Complete store and waiter check, this closes the gap
// between checking a predicate and sleeping on the condition variable. Never
// block recursively from a callback belonging to this scheduler.
bool SIRTaskScheduler::waitCompiled( const SIRCompiledCPUWork *pWork, uint32_t nCount ) noexcept
{
	if ( !pWork || !nCount || s_pRunningScheduler == this ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !m_nWorkerCount ) {
		return false;
	}
	m_nCompiledWaiters.fetch_add( 1, std::memory_order_seq_cst );
	bool bCompleted = false;
	while ( m_bInitialized && !m_bClosing ) {
		bool bPending = false;
		for ( uint32_t iWork = 0; iWork < nCount; ++iWork ) {
			const SIRCompiledWorkState eState = pWork[iWork].m_eState.load( std::memory_order_seq_cst );
			bCompleted |= eState == SIRCompiledWorkState::Complete;
			bPending |= eState == SIRCompiledWorkState::Queued || eState == SIRCompiledWorkState::Running || eState == SIRCompiledWorkState::ReservedInline;
		}
		if ( bCompleted || !bPending ) {
			break;
		}
		m_Finished.wait( m_Mutex );
	}
	m_nCompiledWaiters.fetch_sub( 1, std::memory_order_seq_cst );
	return bCompleted;
}

bool SIRTaskScheduler::submit( const SIRTaskBatchTask& task, SIRTaskHandle *pHandle ) noexcept
{
	return submitAfter( task, nullptr, 0, pHandle );
}

// Validate existing handles and count unresolved edges while structural mutation
// is excluded. A failed prerequisite yields a cancelled task without installing
// edges; a completed prerequisite needs no edge. Capacity rejection occurs before
// consuming the free slot or edge list.
bool SIRTaskScheduler::submitAfter( const SIRTaskBatchTask& task, const SIRTaskHandle *pPrerequisites, uint32_t nPrerequisites, SIRTaskHandle *pHandle ) noexcept
{
	const sirTaskFunction_t pFunction = task.pFunction;
	void *pContext = task.pContext;
	const SIRTaskPriority ePriority = task.ePriority;
	const SIRTaskExecutor eExecutor = task.eExecutor;
	SIRTaskTerminalNotification *pNotification = task.m_terminal;
	if ( pNotification && ( !pNotification->m_function || nPrerequisites ) ) {
		return false;
	}
	if ( pHandle == nullptr ) {
		return false;
	}
	*pHandle = { SIR_TASK_NONE, 0 };
	if ( pFunction == nullptr || ePriority > SIRTaskPriority::TaskPriorityBackground || eExecutor >= SIRTaskExecutor::TaskExecCount ) {
		return false;
	}
	if ( nPrerequisites != 0 && pPrerequisites == nullptr ) {
		return false;
	}
	m_Mutex.lock();
	if ( !m_bInitialized || m_bClosing ) {
		m_Mutex.unlock();
		return false;
	}
	if ( m_nFreeHead == SIR_TASK_NONE || nPrerequisites > m_nDependencyCapacity ) {
		m_Mutex.unlock();
		return false;
	}
	uint32_t nUnresolved = 0;
	bool bFailedPrerequisite = false;
	for ( uint32_t i = 0; i < nPrerequisites; ++i ) {
		if ( !isCurrentHandleLocked( pPrerequisites[i] ) || m_terminalNotifications[pPrerequisites[i].nSlot] ) {
			m_Mutex.unlock();
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( pPrerequisites[i].nSlot == pPrerequisites[j].nSlot ) {
				m_Mutex.unlock();
				return false;
			}
		}
		const SIRTaskState eParent = m_pSlots[pPrerequisites[i].nSlot].eState;
		const bool bQueuedOrBlocked = eParent == SIRTaskState::TaskBlocked || eParent == SIRTaskState::TaskQueued;
		if ( eParent == SIRTaskState::TaskFailed || eParent == SIRTaskState::TaskCancelled ) {
			bFailedPrerequisite = true;
		} else if ( bQueuedOrBlocked || eParent == SIRTaskState::TaskRunning || eParent == SIRTaskState::TaskAwaitingProvider || eParent == SIRTaskState::TaskSuspended ) {
			++nUnresolved;
		}
	}
	uint32_t nAvailable = 0;
	for ( uint32_t nEdge = m_nFreeEdgeHead; nEdge != SIR_TASK_NONE && nAvailable < nUnresolved; nEdge = m_pEdges[nEdge].nParentNext ) {
		++nAvailable;
	}
	if ( !bFailedPrerequisite && nAvailable != nUnresolved ) {
		m_Mutex.unlock();
		return false;
	}
	if ( pNotification ) {
		SIRTaskTerminalState eExpected = SIRTaskTerminalState::Idle;
		if ( !pNotification->m_state.compare_exchange_strong( eExpected, SIRTaskTerminalState::Armed, std::memory_order_acq_rel ) ) {
			m_Mutex.unlock();
			return false;
		}
		++m_nTerminalNotifications;
	}
	const uint32_t nSlot = m_nFreeHead;
	m_terminalNotifications[nSlot] = pNotification;
	SIRTaskSlot& slot = m_pSlots[nSlot];
	m_nFreeHead = slot.nNext;
	slot.pFunction = pFunction;
	slot.pContext = pContext;
	slot.ePriority = ePriority;
	slot.eExecutor = eExecutor;
	slot.bCancellationRequested = bFailedPrerequisite;
	slot.bMaySuspend = task.m_bMaySuspend;
	m_nManagedTasks += slot.bMaySuspend;
	slot.nIncomingHead = SIR_TASK_NONE;
	slot.nOutgoingHead = SIR_TASK_NONE;
	slot.nRemaining = bFailedPrerequisite ? 0 : nUnresolved;
	slot.nCascadeNext = SIR_TASK_NONE;
	slot.bCascadeQueued = false;
	slot.eState = bFailedPrerequisite ? SIRTaskState::TaskCancelled : ( nUnresolved == 0 ? SIRTaskState::TaskQueued : SIRTaskState::TaskBlocked );
	*pHandle = { nSlot, slot.nGeneration };
	++m_nActive;
	++m_nSubmitted;
	if ( !bFailedPrerequisite ) {
		for ( uint32_t i = 0; i < nPrerequisites; ++i ) {
			const uint32_t nParent = pPrerequisites[i].nSlot;
			const SIRTaskState eParent = m_pSlots[nParent].eState;
			if ( eParent == SIRTaskState::TaskCompleted ) {
				continue;
			}
			const uint32_t nEdge = m_nFreeEdgeHead;
			SIRTaskEdge& edge = m_pEdges[nEdge];
			m_nFreeEdgeHead = edge.nParentNext;
			edge.nParent = nParent;
			edge.nChild = nSlot;
			edge.nParentPrev = SIR_TASK_NONE;
			edge.nParentNext = m_pSlots[nParent].nOutgoingHead;
			if ( edge.nParentNext != SIR_TASK_NONE ) {
				m_pEdges[edge.nParentNext].nParentPrev = nEdge;
			}
			m_pSlots[nParent].nOutgoingHead = nEdge;
			edge.nChildPrev = SIR_TASK_NONE;
			edge.nChildNext = slot.nIncomingHead;
			if ( edge.nChildNext != SIR_TASK_NONE ) {
				m_pEdges[edge.nChildNext].nChildPrev = nEdge;
			}
			slot.nIncomingHead = nEdge;
		}
		if ( slot.eState == SIRTaskState::TaskQueued ) {
			enqueueLocked( nSlot );
			if ( eExecutor == SIRTaskExecutor::TaskExecCpu && m_nSleepingWorkers ) {
				m_Ready.notifyOne();
			}
		}
	} else {
		if ( m_nDynamicWaiters ) {
			m_Finished.notifyAll();
		}
	}
	m_Mutex.unlock();
	return true;
}

bool SIRTaskScheduler::submitBatch( const SIRTaskBatchDesc& batch, SIRTaskHandle *pOutHandles ) noexcept
{
	const SIRTaskBatchTask *pTasks = batch.pTasks;
	const uint32_t nTasks = batch.nTasks;
	const SIRTaskBatchEdge *pEdges = batch.pEdges;
	const uint32_t nEdges = batch.nEdges;
	if ( pTasks == nullptr || pOutHandles == nullptr || nTasks == 0 ) {
		return false;
	}
	if ( nEdges != 0 && pEdges == nullptr ) {
		return false;
	}
	// Reject malformed batches before acquiring the lock or modifying any slot.
	for ( uint32_t iTask = 0; iTask < nTasks; ++iTask ) {
		const SIRTaskBatchTask& task = pTasks[iTask];
		if ( task.m_terminal || task.pFunction == nullptr ) {
			return false;
		}
		if ( task.ePriority > SIRTaskPriority::TaskPriorityBackground || task.eExecutor >= SIRTaskExecutor::TaskExecCount ) {
			return false;
		}
	}
	for ( uint32_t iEdge = 0; iEdge < nEdges; ++iEdge ) {
		if ( pEdges[iEdge].nBefore >= pEdges[iEdge].nAfter || pEdges[iEdge].nAfter >= nTasks ) {
			return false;
		}
	}

	m_Mutex.lock();
	if ( !m_bInitialized || m_bClosing ) {
		m_Mutex.unlock();
		return false;
	}
	if ( nTasks > m_nTaskCapacity - m_nActive || nEdges > m_nDependencyCapacity ) {
		m_Mutex.unlock();
		return false;
	}
	uint32_t nAvailableSlots = 0;
	for ( uint32_t nSlot = m_nFreeHead; nSlot != SIR_TASK_NONE && nAvailableSlots < nTasks; nSlot = m_pSlots[nSlot].nNext ) {
		++nAvailableSlots;
	}
	uint32_t nAvailableEdges = 0;
	for ( uint32_t nEdge = m_nFreeEdgeHead; nEdge != SIR_TASK_NONE && nAvailableEdges < nEdges; nEdge = m_pEdges[nEdge].nParentNext ) {
		++nAvailableEdges;
	}
	if ( nAvailableSlots != nTasks || nAvailableEdges != nEdges ) {
		m_Mutex.unlock();
		return false;
	}

	// pOutHandles is also the temporary slot mapping. The caller must provide
	// distinct, writable storage that does not alias pTasks or pEdges.
	for ( uint32_t iTask = 0; iTask < nTasks; ++iTask ) {
		const uint32_t nSlot = m_nFreeHead;
		SIRTaskSlot& slot = m_pSlots[nSlot];
		m_nFreeHead = slot.nNext;
		slot.pFunction = pTasks[iTask].pFunction;
		slot.pContext = pTasks[iTask].pContext;
		slot.ePriority = pTasks[iTask].ePriority;
		slot.eExecutor = pTasks[iTask].eExecutor;
		slot.nIncomingHead = SIR_TASK_NONE;
		slot.nOutgoingHead = SIR_TASK_NONE;
		slot.nRemaining = 0;
		slot.nCascadeNext = SIR_TASK_NONE;
		slot.bCascadeQueued = false;
		slot.bCancellationRequested = false;
		slot.bMaySuspend = pTasks[iTask].m_bMaySuspend;
		m_nManagedTasks += slot.bMaySuspend;
		slot.nQueueWorker = SIR_TASK_NONE;
		slot.nPrev = SIR_TASK_NONE;
		slot.nNext = SIR_TASK_NONE;
		slot.eState = SIRTaskState::TaskBlocked;
		pOutHandles[iTask] = { nSlot, slot.nGeneration };
	}
	for ( uint32_t iEdge = 0; iEdge < nEdges; ++iEdge ) {
		const uint32_t nParent = pOutHandles[pEdges[iEdge].nBefore].nSlot;
		const uint32_t nChild = pOutHandles[pEdges[iEdge].nAfter].nSlot;
		const uint32_t nEdge = m_nFreeEdgeHead;
		SIRTaskEdge& edge = m_pEdges[nEdge];
		m_nFreeEdgeHead = edge.nParentNext;
		edge.nParent = nParent;
		edge.nChild = nChild;
		edge.nParentPrev = SIR_TASK_NONE;
		edge.nParentNext = m_pSlots[nParent].nOutgoingHead;
		if ( edge.nParentNext != SIR_TASK_NONE ) {
			m_pEdges[edge.nParentNext].nParentPrev = nEdge;
		}
		m_pSlots[nParent].nOutgoingHead = nEdge;
		edge.nChildPrev = SIR_TASK_NONE;
		edge.nChildNext = m_pSlots[nChild].nIncomingHead;
		if ( edge.nChildNext != SIR_TASK_NONE ) {
			m_pEdges[edge.nChildNext].nChildPrev = nEdge;
		}
		m_pSlots[nChild].nIncomingHead = nEdge;
		++m_pSlots[nChild].nRemaining;
	}
	uint32_t nReadyCpu = 0;
	for ( uint32_t iTask = 0; iTask < nTasks; ++iTask ) {
		const uint32_t nSlot = pOutHandles[iTask].nSlot;
		if ( m_pSlots[nSlot].nRemaining == 0 ) {
			m_pSlots[nSlot].eState = SIRTaskState::TaskQueued;
			enqueueLocked( nSlot );
			nReadyCpu += m_pSlots[nSlot].eExecutor == SIRTaskExecutor::TaskExecCpu;
		}
	}
	m_nActive += nTasks;
	m_nSubmitted += nTasks;
	const uint32_t nWake = std::min( nReadyCpu, m_nSleepingWorkers.load( std::memory_order_relaxed ) );
	for ( uint32_t iWake = 0; iWake < nWake; ++iWake ) {
		m_Ready.notifyOne();
	}
	m_Mutex.unlock();
	return true;
}

void SIRTaskScheduler::unlinkEdgeLocked( uint32_t nEdge ) noexcept
{
	SIRTaskEdge& edge = m_pEdges[nEdge];
	SIRTaskSlot& parent = m_pSlots[edge.nParent];
	SIRTaskSlot& child = m_pSlots[edge.nChild];
	if ( edge.nParentPrev == SIR_TASK_NONE ) {
		parent.nOutgoingHead = edge.nParentNext;
	} else {
		m_pEdges[edge.nParentPrev].nParentNext = edge.nParentNext;
	}
	if ( edge.nParentNext != SIR_TASK_NONE ) {
		m_pEdges[edge.nParentNext].nParentPrev = edge.nParentPrev;
	}
	if ( edge.nChildPrev == SIR_TASK_NONE ) {
		child.nIncomingHead = edge.nChildNext;
	} else {
		m_pEdges[edge.nChildPrev].nChildNext = edge.nChildNext;
	}
	if ( edge.nChildNext != SIR_TASK_NONE ) {
		m_pEdges[edge.nChildNext].nChildPrev = edge.nChildPrev;
	}
	--child.nRemaining;
	edge.nParentNext = m_nFreeEdgeHead;
	m_nFreeEdgeHead = nEdge;
}

// Cancellation detaches both incoming and outgoing edges before propagating to
// blocked or queued descendants. The intrusive cascade list uses existing slots,
// so long chains require no stack recursion or temporary heap storage. A running
// task retains ownership and receives a cancellation request instead.
void SIRTaskScheduler::cancelTreeLocked( uint32_t nSlot ) noexcept
{
	// Iterative queue avoids recursion on long dependency chains.
	uint32_t nHead = nSlot;
	uint32_t nTail = nSlot;
	m_pSlots[nSlot].bCascadeQueued = true;
	m_pSlots[nSlot].nCascadeNext = SIR_TASK_NONE;
	while ( nHead != SIR_TASK_NONE ) {
		const uint32_t nCurrent = nHead;
		SIRTaskSlot& slot = m_pSlots[nCurrent];
		nHead = slot.nCascadeNext;
		slot.nCascadeNext = SIR_TASK_NONE;
		slot.bCascadeQueued = false;
		const SIRTaskState eState = slot.eState.load();
		if ( eState == SIRTaskState::TaskRunning ) {
			slot.bCancellationRequested = true;
			continue;
		}
		if ( eState != SIRTaskState::TaskBlocked && eState != SIRTaskState::TaskQueued ) {
			continue;
		}
		if ( eState == SIRTaskState::TaskQueued && !cancelQueuedLocked( nCurrent ) ) {
			continue;
		}
		slot.eState = SIRTaskState::TaskCancelled;
		notifyOwnerLocked();
		slot.bCancellationRequested = true;
		while ( slot.nIncomingHead != SIR_TASK_NONE ) {
			unlinkEdgeLocked( slot.nIncomingHead );
		}
		while ( slot.nOutgoingHead != SIR_TASK_NONE ) {
			const uint32_t nEdge = slot.nOutgoingHead;
			const uint32_t nChild = m_pEdges[nEdge].nChild;
			unlinkEdgeLocked( nEdge );
			SIRTaskSlot& child = m_pSlots[nChild];
			if ( !child.bCascadeQueued && ( child.eState == SIRTaskState::TaskBlocked || child.eState == SIRTaskState::TaskQueued ) ) {
				child.bCascadeQueued = true;
				child.nCascadeNext = SIR_TASK_NONE;
				if ( nHead == SIR_TASK_NONE ) {
					nHead = nChild;
				} else {
					m_pSlots[nTail].nCascadeNext = nChild;
				}
				nTail = nChild;
			}
		}
	}
	if ( m_nDynamicWaiters ) {
		m_Finished.notifyAll();
	}
}

void SIRTaskScheduler::resolveDependentsLocked( uint32_t nSlot, bool bSucceeded, uint32_t *direct ) noexcept
{
	while ( m_pSlots[nSlot].nOutgoingHead != SIR_TASK_NONE ) {
		const uint32_t nEdge = m_pSlots[nSlot].nOutgoingHead;
		const uint32_t nChild = m_pEdges[nEdge].nChild;
		// Bypass queues only for a sole CPU successor and when no queued CPU work
		// is waiting. Preserve priority and cancellation semantics otherwise.
		const bool bypass = direct && bSucceeded && m_nReadyCpu == 0 && m_nCompiledReady.load( std::memory_order_relaxed ) == 0 && m_pEdges[nEdge].nParentNext == SIR_TASK_NONE &&
							m_pSlots[nChild].nRemaining == 1 && m_pSlots[nChild].eExecutor == SIRTaskExecutor::TaskExecCpu;
		unlinkEdgeLocked( nEdge );
		if ( !bSucceeded ) {
			cancelTreeLocked( nChild );
		} else if ( m_pSlots[nChild].nRemaining == 0 && m_pSlots[nChild].eState == SIRTaskState::TaskBlocked ) {
			if ( bypass ) {
				m_pSlots[nChild].eState = SIRTaskState::TaskRunning;
				*direct = nChild;
				++m_nDirectSuccessors;
				continue;
			}
			m_pSlots[nChild].eState = SIRTaskState::TaskQueued;
			enqueueLocked( nChild );
			if ( m_pSlots[nChild].eExecutor == SIRTaskExecutor::TaskExecCpu && m_nSleepingWorkers ) {
				m_Ready.notifyOne();
			}
		}
	}
}

bool SIRTaskScheduler::resumeTask( SIRTaskHandle task ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !isCurrentHandleLocked( task ) || m_bClosing ) {
		return false;
	}
	SIRTaskSlot& rSlot = m_pSlots[task.nSlot];
	if ( rSlot.eState != SIRTaskState::TaskSuspended ) {
		return false;
	}
	rSlot.eState = SIRTaskState::TaskQueued;
	enqueueLocked( task.nSlot );
	if ( rSlot.eExecutor == SIRTaskExecutor::TaskExecCpu && m_nSleepingWorkers ) {
		m_Ready.notifyOne();
	}
	return true;
}

bool SIRTaskScheduler::completeSuspended( SIRTaskHandle task, SIRTaskResult eResult ) noexcept
{
	if ( eResult != SIRTaskResult::TaskResultSuccess && eResult != SIRTaskResult::TaskResultFailure ) {
		return false;
	}
	m_Mutex.lock();
	if ( !isCurrentHandleLocked( task ) || m_pSlots[task.nSlot].eState != SIRTaskState::TaskSuspended ) {
		m_Mutex.unlock();
		return false;
	}
	SIRTaskTerminalNotification *pNotification = finishTaskLocked( task.nSlot, eResult );
	m_Mutex.unlock();
	deliverTerminal( pNotification );
	return true;
}

bool SIRTaskScheduler::cancel( SIRTaskHandle task ) noexcept
{
	m_Mutex.lock();
	if ( !isCurrentHandleLocked( task ) ) {
		m_Mutex.unlock();
		return false;
	}
	SIRTaskSlot& slot = m_pSlots[task.nSlot];
	SIRTaskTerminalNotification *pNotification = nullptr;
	const SIRTaskState eState = slot.eState.load();
	if ( eState == SIRTaskState::TaskQueued || eState == SIRTaskState::TaskBlocked ) {
		cancelTreeLocked( task.nSlot );
		if ( slot.eState == SIRTaskState::TaskCancelled ) {
			pNotification = m_terminalNotifications[task.nSlot];
			if ( pNotification ) {
				pNotification->m_result = SIRTaskState::TaskCancelled;
			}
		}
	} else if ( eState == SIRTaskState::TaskRunning || eState == SIRTaskState::TaskAwaitingProvider || eState == SIRTaskState::TaskSuspended ) {
		slot.bCancellationRequested = true;
		// A suspended owner must clean up readiness/retained backing before
		// completing the task; cancellation is progress, not terminal state.
		notifyOwnerLocked();
	} else {
		m_Mutex.unlock();
		return false;
	}
	m_Mutex.unlock();
	deliverTerminal( pNotification );
	return true;
}

bool SIRTaskScheduler::isCancellationRequested( SIRTaskHandle task ) noexcept
{
	m_Mutex.lock();
	const bool bCanceled = isCurrentHandleLocked( task ) && m_pSlots[task.nSlot].bCancellationRequested;
	m_Mutex.unlock();
	return bCanceled;
}

SIRTaskState SIRTaskScheduler::getState( SIRTaskHandle task ) noexcept
{
	m_Mutex.lock();
	const SIRTaskState eState = isCurrentHandleLocked( task ) ? m_pSlots[task.nSlot].eState.load() : SIRTaskState::TaskInvalid;
	m_Mutex.unlock();
	return eState;
}

bool SIRTaskScheduler::queryTask( SIRTaskHandle task, SIRTaskState *pState, SIRTaskExecutor *pExecutor ) noexcept
{
	if ( pState == nullptr || pExecutor == nullptr ) {
		return false;
	}
	m_Mutex.lock();
	if ( !isCurrentHandleLocked( task ) ) {
		m_Mutex.unlock();
		return false;
	}
	const SIRTaskSlot& slot = m_pSlots[task.nSlot];
	*pState = slot.eState;
	*pExecutor = slot.eExecutor;
	m_Mutex.unlock();
	return true;
}

bool SIRTaskScheduler::waitTask( SIRTaskHandle task ) noexcept
{
	if ( s_pRunningScheduler == this || m_nWorkerCount == 0 ) {
		return false;
	}
	m_Mutex.lock();
	if ( !isCurrentHandleLocked( task ) || m_pSlots[task.nSlot].eExecutor != SIRTaskExecutor::TaskExecCpu ) {
		m_Mutex.unlock();
		return false;
	}
	while ( isCurrentHandleLocked( task ) ) {
		if ( m_pSlots[task.nSlot].eState != SIRTaskState::TaskQueued && m_pSlots[task.nSlot].eState != SIRTaskState::TaskBlocked &&
			 m_pSlots[task.nSlot].eState != SIRTaskState::TaskRunning ) {
			break;
		}
		++m_nDynamicWaiters;
		m_Finished.wait( m_Mutex );
		--m_nDynamicWaiters;
	}
	const bool bTerminal = isCurrentHandleLocked( task ) && m_pSlots[task.nSlot].eState != SIRTaskState::TaskSuspended;
	m_Mutex.unlock();
	return bTerminal;
}

bool SIRTaskScheduler::waitAnyCPU( const SIRTaskHandle *pTasks, uint32_t nTasks ) noexcept
{
	if ( !pTasks || !nTasks || s_pRunningScheduler == this ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !m_nWorkerCount ) {
		return false;
	}
	while ( m_bInitialized && !m_bClosing ) {
		bool bPending = false;
		for ( uint32_t i = 0; i < nTasks; ++i ) {
			if ( !isCurrentHandleLocked( pTasks[i] ) ) {
				continue;
			}
			const SIRTaskSlot& rSlot = m_pSlots[pTasks[i].nSlot];
			const SIRTaskState eState = rSlot.eState.load();
			if ( eState == SIRTaskState::TaskCompleted || eState == SIRTaskState::TaskFailed || eState == SIRTaskState::TaskCancelled ) {
				return true;
			}
			// Blocked CPU tasks may depend on an externally pumped provider.
			if ( rSlot.eExecutor == SIRTaskExecutor::TaskExecCpu && ( eState == SIRTaskState::TaskQueued || eState == SIRTaskState::TaskRunning ) ) {
				bPending = true;
			}
		}
		if ( !bPending ) {
			return false;
		}
		++m_nDynamicWaiters;
		m_Finished.wait( m_Mutex );
		--m_nDynamicWaiters;
	}
	return false;
}

bool SIRTaskScheduler::releaseTask( SIRTaskHandle task ) noexcept
{
	return consumeTerminal( task, nullptr );
}

bool SIRTaskScheduler::consumeTerminal( SIRTaskHandle task, SIRTaskState *state ) noexcept
{
	m_Mutex.lock();
	const bool result = releaseTaskLocked( task, state );
	m_Mutex.unlock();
	return result;
}

uint32_t SIRTaskScheduler::consumeTerminals( const SIRTaskHandle *tasks, uint32_t count, SIRTaskState *states, bool bObserveSuspended ) noexcept
{
	if ( !tasks || !states || !count ) {
		return 0;
	}
	m_Mutex.lock();
	uint32_t consumed = 0;
	for ( uint32_t i = 0; i < count; ++i ) {
		states[i] = SIRTaskState::TaskInvalid;
		if ( releaseTaskLocked( tasks[i], &states[i] ) ) {
			++consumed;
		} else if ( bObserveSuspended && isCurrentHandleLocked( tasks[i] ) && m_pSlots[tasks[i].nSlot].eState == SIRTaskState::TaskSuspended ) {
			states[i] = SIRTaskState::TaskSuspended;
		}
	}
	m_Mutex.unlock();
	return consumed;
}

bool SIRTaskScheduler::releaseTaskLocked( SIRTaskHandle task, SIRTaskState *state ) noexcept
{
	if ( !isCurrentHandleLocked( task ) ) {
		return false;
	}
	SIRTaskSlot& slot = m_pSlots[task.nSlot];
	const SIRTaskState eState = slot.eState.load();
	if ( eState != SIRTaskState::TaskCompleted && eState != SIRTaskState::TaskFailed && eState != SIRTaskState::TaskCancelled ) {
		return false;
	}
	if ( slot.nIncomingHead != SIR_TASK_NONE || slot.nOutgoingHead != SIR_TASK_NONE ) {
		return false;
	}
	SIRTaskTerminalNotification *pNotification = m_terminalNotifications[task.nSlot];
	if ( pNotification ) {
		if ( pNotification->m_state.load( std::memory_order_acquire ) != SIRTaskTerminalState::Delivered ) {
			return false;
		}
		m_terminalNotifications[task.nSlot] = nullptr;
		--m_nTerminalNotifications;
		pNotification->m_state.store( SIRTaskTerminalState::Idle, std::memory_order_release );
	}
	if ( state ) {
		*state = eState;
	}
	slot.eState = SIRTaskState::TaskInvalid;
	slot.pFunction = nullptr;
	slot.pContext = nullptr;
	if ( slot.nGeneration != UINT32_MAX ) {
		++slot.nGeneration;
		slot.nNext = m_nFreeHead;
		m_nFreeHead = task.nSlot;
	} else {
		// Never reuse a generation: lazy-cancelled queue tickets may still exist.
		slot.nNext = SIR_TASK_NONE;
	}
	slot.nPrev = SIR_TASK_NONE;
	--m_nActive;
	m_nManagedTasks -= slot.bMaySuspend;
	slot.bMaySuspend = false;
	if ( m_nDynamicWaiters ) {
		m_Finished.notifyAll();
	}
	return true;
}

SIRTaskTerminalNotification *SIRTaskScheduler::finishTaskLocked( uint32_t nSlot, SIRTaskResult eResult, uint32_t *direct ) noexcept
{
	SIRTaskSlot& slot = m_pSlots[nSlot];
	if ( eResult == SIRTaskResult::TaskResultSuspended && slot.bMaySuspend ) {
		slot.eState = SIRTaskState::TaskSuspended;
		notifyOwnerLocked();
		if ( m_nDynamicWaiters ) {
			m_Finished.notifyAll();
		}
		return nullptr;
	}
	slot.eState =
		slot.bCancellationRequested ? SIRTaskState::TaskCancelled : ( eResult == SIRTaskResult::TaskResultSuccess ? SIRTaskState::TaskCompleted : SIRTaskState::TaskFailed );
	++m_nExecuted;
	notifyOwnerLocked();
	resolveDependentsLocked( nSlot, slot.eState == SIRTaskState::TaskCompleted && !m_bClosing, direct );
	if ( m_nDynamicWaiters ) {
		m_Finished.notifyAll();
	}
	SIRTaskTerminalNotification *pNotification = m_terminalNotifications[nSlot];
	if ( pNotification ) {
		pNotification->m_result = slot.eState.load( std::memory_order_relaxed );
	}
	return pNotification;
}

// The scheduler mutex is never held while external dependency/publication code
// runs. The notification remains Armed until delivery has completely returned,
// preventing terminal-handle recycling from invalidating its caller-owned data.
void SIRTaskScheduler::deliverTerminal( SIRTaskTerminalNotification *pNotification ) noexcept
{
	if ( !pNotification ) {
		return;
	}
	pNotification->m_function( pNotification->m_context, pNotification->m_result );
	pNotification->m_state.store( SIRTaskTerminalState::Delivered, std::memory_order_release );
}

void SIRTaskScheduler::finishTask( uint32_t nSlot, SIRTaskResult eResult ) noexcept
{
	m_Mutex.lock();
	SIRTaskTerminalNotification *pNotification = finishTaskLocked( nSlot, eResult );
	m_Mutex.unlock();
	deliverTerminal( pNotification );
}

uint32_t SIRTaskScheduler::pumpMain( uint32_t nMaximumTasks ) noexcept
{
	return pumpExecutor( SIRTaskExecutor::TaskExecMain, nMaximumTasks );
}

uint32_t SIRTaskScheduler::pumpCPU( uint32_t nMaximumTasks ) noexcept
{
	if ( m_nWorkerCount != 0 ) {
		return 0;
	}
	return pumpExecutor( SIRTaskExecutor::TaskExecCpu, nMaximumTasks );
}

uint32_t SIRTaskScheduler::assistCPU( uint32_t nMaximumTasks ) noexcept
{
	return pumpExecutor( SIRTaskExecutor::TaskExecCpu, nMaximumTasks );
}

uint64_t SIRTaskScheduler::pumpOwner( uint32_t nMaximumPerExecutor, bool bAssistCPU ) noexcept
{
	if ( !nMaximumPerExecutor || s_pRunningScheduler == this ) {
		return 0;
	}
	{
		SIRScopedLock<SIRMutex> lock( m_Mutex );
		if ( !m_bInitialized || m_bClosing || !SIRThread::isCurrentThread( m_OwnerThread ) ) {
			return 0;
		}
	}
	uint64_t nExecuted = 0;
	// Readiness probes are advisory; ingress retains the existing owner wakeup.
	if ( m_GlobalQueues[static_cast<uint32_t>( SIRTaskExecutor::TaskExecMain )].m_nCount.load( std::memory_order_acquire ) ) {
		nExecuted += pumpMain( nMaximumPerExecutor );
	}
	if ( m_nReadyCpu.load( std::memory_order_acquire ) || m_nCompiledReady.load( std::memory_order_acquire ) ) {
		nExecuted += bAssistCPU ? assistCPU( nMaximumPerExecutor ) : pumpCPU( nMaximumPerExecutor );
	}
	for ( uint32_t i = static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender ); i < static_cast<uint32_t>( SIRTaskExecutor::TaskExecCount ); ++i ) {
		if ( m_GlobalQueues[i].m_nCount.load( std::memory_order_acquire ) ) {
			// pumpProvider already enforces the registered thread affinity.
			nExecuted += pumpProvider( static_cast<SIRTaskExecutor>( i ), nMaximumPerExecutor );
		}
	}
	return nExecuted;
}

bool SIRTaskScheduler::bindProviderOwner( SIRTaskExecutor eExecutor ) noexcept
{
	if ( eExecutor < SIRTaskExecutor::TaskExecRender || eExecutor >= SIRTaskExecutor::TaskExecCount || s_pRunningScheduler == this ) {
		return false;
	}
	m_Mutex.lock();
	const uint32_t nProvider = static_cast<uint32_t>( eExecutor ) - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender );
	const bool bAllowed = m_bInitialized && !m_bClosing && ( !m_bProviderBound[nProvider] || SIRThread::isCurrentThread( m_ProviderOwners[nProvider] ) );
	if ( bAllowed ) {
		m_bProviderBound[nProvider] = true;
		m_ProviderOwners[nProvider] = SIRThread::currentThreadId();
		if ( m_ProviderOwners[nProvider].nValue == m_OwnerThread.nValue ) {
			notifyOwnerLocked();
		}
	}
	m_Mutex.unlock();
	return bAllowed;
}

uint32_t SIRTaskScheduler::pumpProvider( SIRTaskExecutor eExecutor, uint32_t nMaximumTasks ) noexcept
{
	if ( eExecutor < SIRTaskExecutor::TaskExecRender || eExecutor >= SIRTaskExecutor::TaskExecCount ) {
		return 0;
	}
	return pumpExecutor( eExecutor, nMaximumTasks );
}

// Pending provider callbacks retain their task slot and outgoing dependencies.
// Only the registered provider thread can acknowledge completion; cancellation
// is resolved at that point rather than prematurely recycling provider state.
bool SIRTaskScheduler::completeProvider( SIRTaskHandle task, SIRTaskResult eResult ) noexcept
{
	if ( eResult != SIRTaskResult::TaskResultSuccess && eResult != SIRTaskResult::TaskResultFailure ) {
		return false;
	}
	m_Mutex.lock();
	if ( !isCurrentHandleLocked( task ) ) {
		m_Mutex.unlock();
		return false;
	}
	SIRTaskSlot& slot = m_pSlots[task.nSlot];
	const uint32_t nExecutor = static_cast<uint32_t>( slot.eExecutor );
	if ( nExecutor < static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender ) || nExecutor >= static_cast<uint32_t>( SIRTaskExecutor::TaskExecCount ) ||
		 slot.eState != SIRTaskState::TaskAwaitingProvider ) {
		m_Mutex.unlock();
		return false;
	}
	const uint32_t iProvider = nExecutor - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender );
	if ( !m_bProviderBound[iProvider] || !SIRThread::isCurrentThread( m_ProviderOwners[iProvider] ) ) {
		m_Mutex.unlock();
		return false;
	}
	--m_nPendingProviders;
	SIRTaskTerminalNotification *pNotification = finishTaskLocked( task.nSlot, eResult );
	m_Mutex.unlock();
	deliverTerminal( pNotification );
	return true;
}

uint32_t SIRTaskScheduler::pumpExecutor( SIRTaskExecutor eExecutor, uint32_t nMaximumTasks ) noexcept
{
	if ( s_pRunningScheduler == this ) {
		return 0;
	}
	m_Mutex.lock();
	const bool bOwner = eExecutor < SIRTaskExecutor::TaskExecRender
							? SIRThread::isCurrentThread( m_OwnerThread )
							: eExecutor < SIRTaskExecutor::TaskExecCount &&
								  m_bProviderBound[static_cast<uint32_t>( eExecutor ) - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender )] &&
								  SIRThread::isCurrentThread( m_ProviderOwners[static_cast<uint32_t>( eExecutor ) - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender )] );
	m_Mutex.unlock();
	if ( !bOwner ) {
		return 0;
	}
	uint32_t nExecuted = 0;
	for ( ; nExecuted < nMaximumTasks; ++nExecuted ) {
		if ( eExecutor == SIRTaskExecutor::TaskExecCpu && m_nCompiledReady.load( std::memory_order_relaxed ) ) {
			SIRTaskScheduler *pPrevious = s_pRunningScheduler;
			s_pRunningScheduler = this;
			const bool bRan = tryRunCompiled();
			s_pRunningScheduler = pPrevious;
			if ( bRan ) {
				continue;
			}
		}
		m_Mutex.lock();
		if ( !m_bInitialized || m_bClosing ) {
			m_Mutex.unlock();
			break;
		}
		const uint32_t nSlot = dequeueLocked( eExecutor );
		if ( nSlot == SIR_TASK_NONE ) {
			m_Mutex.unlock();
			break;
		}
		SIRTaskSlot& slot = m_pSlots[nSlot];
		slot.eState = SIRTaskState::TaskRunning;
		const sirTaskFunction_t pFunction = slot.pFunction;
		void *pContext = slot.pContext;
		const SIRTaskHandle task = { nSlot, slot.nGeneration };
		const bool bProvider = eExecutor >= SIRTaskExecutor::TaskExecRender;
		if ( bProvider ) {
			++m_nExecutingProviders;
		}
		m_Mutex.unlock();
		SIRTaskScheduler *pPrevious = s_pRunningScheduler;
		s_pRunningScheduler = this;
		const SIRTaskResult eResult = pFunction( pContext, task );
		s_pRunningScheduler = pPrevious;
		if ( bProvider ) {
			SIRTaskTerminalNotification *pNotification = nullptr;
			m_Mutex.lock();
			if ( eResult == SIRTaskResult::TaskResultPending ) {
				slot.eState = SIRTaskState::TaskAwaitingProvider;
				++m_nPendingProviders;
			} else {
				pNotification = finishTaskLocked( nSlot, eResult );
			}
			--m_nExecutingProviders;
			m_Mutex.unlock();
			deliverTerminal( pNotification );
		} else {
			finishTask( nSlot, eResult );
		}
	}
	return nExecuted;
}

void SIRTaskScheduler::workerEntry( void *pUserData ) noexcept
{
	SIRTaskWorkerContext *pContext = static_cast<SIRTaskWorkerContext *>( pUserData );
	pContext->pScheduler->workerLoop( pContext->nWorker );
}

// CPU callbacks run outside the structural scheduler mutex. Dynamic completion
// must still serialize edge removal and slot state changes. Compiled work uses
// its separate atomic completion protocol. Idle workers increase their bounded
// spin interval when work arrives quickly, then register as sleepers under the
// mutex and recheck readiness before blocking to avoid a lost wakeup.
void SIRTaskScheduler::workerLoop( uint32_t nWorker ) noexcept
{
	s_pRunningScheduler = this;
	s_nRunningWorker = nWorker;
	uint32_t nDirect = SIR_TASK_NONE;
	bool bPreferCompiled = true;
	uint32_t nSpin = m_nIdleSpinMinimum;
	if ( m_profileWorkers ) {
		m_pWorkerContexts[nWorker].m_nProfileStart.store( SIRPlatformTime::getMonotonicNanoseconds(), std::memory_order_relaxed );
	}
	for ( ;; ) {
		uint32_t nSlot = nDirect;
		nDirect = SIR_TASK_NONE;
		if ( nSlot == SIR_TASK_NONE ) {
			// Local pop and stealing never acquire the dependency/slot allocator mutex.
			if ( m_bClosing.load() ) {
				break;
			}
			if ( bPreferCompiled && tryRunCompiled() ) {
				bPreferCompiled = false;
				continue;
			}
			nSlot = dequeueLocked( SIRTaskExecutor::TaskExecCpu, nWorker );
			if ( nSlot == SIR_TASK_NONE ) {
				if ( tryRunCompiled() ) {
					bPreferCompiled = false;
					continue;
				}
				bool bReady = false;
				for ( uint32_t iSpin = 0; iSpin < nSpin; ++iSpin ) {
					if ( m_nReadyCpu.load( std::memory_order_relaxed ) || m_nCompiledReady.load( std::memory_order_relaxed ) ) {
						bReady = true;
						break;
					}
					SIRThread::cpuRelax();
				}
				if ( bReady ) {
					nSpin += std::min( 8u, m_nIdleSpinMaximum - nSpin );
					continue;
				}
				nSpin = std::max( m_nIdleSpinMinimum, nSpin / 2 );
				SIRScopedLock<SIRMutex> lock( m_Mutex );
				m_nSleepingWorkers.fetch_add( 1, std::memory_order_seq_cst );
				while ( !m_bClosing && m_nReadyCpu == 0 && m_nCompiledReady.load( std::memory_order_seq_cst ) == 0 ) {
					SIRTaskWorkerContext& rWorker = m_pWorkerContexts[nWorker];
					rWorker.m_nSleeps.fetch_add( 1, std::memory_order_relaxed );
					const uint64_t nSleep = m_profileWorkers ? SIRPlatformTime::getMonotonicNanoseconds() : 0;
					m_Ready.wait( m_Mutex );
					if ( nSleep ) {
						rWorker.m_nLastWake = SIRPlatformTime::getMonotonicNanoseconds();
						rWorker.m_nSleepNs.fetch_add( rWorker.m_nLastWake - nSleep, std::memory_order_relaxed );
					}
				}
				m_nSleepingWorkers.fetch_sub( 1, std::memory_order_seq_cst );
				continue;
			}
		}
		bPreferCompiled = true;
		SIRTaskSlot& rSlot = m_pSlots[nSlot];
		const sirTaskFunction_t pFunction = rSlot.pFunction;
		const SIRTaskHandle task = { nSlot, rSlot.nGeneration };
		const uint64_t nProfileStart = beginWorkerProfile( nWorker );
		const SIRTaskResult eResult = pFunction( rSlot.pContext, task );
		SIRTaskTerminalNotification *pNotification = nullptr;
		{
			SIRScopedLock<SIRMutex> lock( m_Mutex );
			pNotification = finishTaskLocked( nSlot, eResult, &nDirect );
		}
		deliverTerminal( pNotification );
		endWorkerProfile( nWorker, nProfileStart );
	}
	if ( m_profileWorkers ) {
		m_pWorkerContexts[nWorker].m_nProfileEnd.store( SIRPlatformTime::getMonotonicNanoseconds(), std::memory_order_relaxed );
	}
	s_nRunningWorker = SIR_TASK_NONE;
	s_pRunningScheduler = nullptr;
}

uint32_t SIRTaskScheduler::getActiveCount( void ) noexcept
{
	m_Mutex.lock();
	const uint32_t nCount = m_nActive + m_nCompiledOutstanding.load( std::memory_order_relaxed );
	m_Mutex.unlock();
	return nCount;
}

SIRTaskSchedulerStats SIRTaskScheduler::getStats( void ) noexcept
{
	m_Mutex.lock();
	const uint64_t nCompiledSubmitted = m_nCompiledSubmitted.load( std::memory_order_relaxed );
	const uint64_t nCompiledExecuted = m_nCompiledExecuted.load( std::memory_order_relaxed );
	uint64_t nStealAttempts = m_nStealAttempts.load( std::memory_order_relaxed );
	uint64_t nStealSucceeded = m_nStealSucceeded.load( std::memory_order_relaxed );
	uint64_t nWorkerSleeps = m_nRetiredWorkerSleeps;
	uint64_t nBusyNs = m_nRetiredBusyNs;
	uint64_t nSleepNs = m_nRetiredSleepNs;
	uint64_t nLifetimeNs = m_nRetiredLifetimeNs;
	uint64_t nWakeNs = m_nRetiredWakeNs;
	uint64_t nWakeSamples = m_nRetiredWakeSamples;
	if ( m_bInitialized ) {
		for ( uint32_t iWorker = 0; iWorker < m_nWorkerCount; ++iWorker ) {
			nStealAttempts += m_pWorkerContexts[iWorker].m_nStealAttempts.load( std::memory_order_relaxed );
			nStealSucceeded += m_pWorkerContexts[iWorker].m_nStealSucceeded.load( std::memory_order_relaxed );
			nWorkerSleeps += m_pWorkerContexts[iWorker].m_nSleeps.load( std::memory_order_relaxed );
			if ( m_profileWorkers ) {
				const SIRTaskWorkerContext& rProfile = m_pWorkerContexts[iWorker];
				const uint64_t nStart = rProfile.m_nProfileStart.load( std::memory_order_relaxed );
				if ( nStart ) {
					const uint64_t nEnd = rProfile.m_nProfileEnd.load( std::memory_order_relaxed );
					nLifetimeNs += ( nEnd ? nEnd : SIRPlatformTime::getMonotonicNanoseconds() ) - nStart;
				}
				nBusyNs += rProfile.m_nBusyNs.load( std::memory_order_relaxed );
				nSleepNs += rProfile.m_nSleepNs.load( std::memory_order_relaxed );
				nWakeNs += rProfile.m_nWakeToWorkNs.load( std::memory_order_relaxed );
				nWakeSamples += rProfile.m_nWakeSamples.load( std::memory_order_relaxed );
			}
		}
	}
	const SIRTaskSchedulerStats stats = { m_nSubmitted + nCompiledSubmitted,
										  m_nExecuted + nCompiledExecuted,
										  nStealAttempts,
										  nStealSucceeded,
										  m_nReadyCpu + m_nCompiledReady.load( std::memory_order_relaxed ),
										  m_nActive + m_nCompiledOutstanding.load( std::memory_order_relaxed ),
										  m_nPendingProviders,
										  m_nDirectSuccessors,
										  m_nMetadataBytes,
										  sizeof( *this ),
										  m_nRequestedStackBytes,
										  nCompiledSubmitted,
										  nCompiledExecuted,
										  m_nAtomicCpuEnqueues,
										  m_nCpuQueueFallbacks,
										  m_nCompiledLocalEnqueues.load( std::memory_order_relaxed ),
										  nWorkerSleeps,
										  nBusyNs,
										  nSleepNs,
										  nLifetimeNs,
										  nWakeNs,
										  nWakeSamples };
	m_Mutex.unlock();
	return stats;
}

// Profiling fields belong to the worker. Only their accumulated totals cross
// threads; disabled profiling never reads the clock in an execution hot path.
uint64_t SIRTaskScheduler::beginWorkerProfile( uint32_t nWorker ) noexcept
{
	if ( !m_profileWorkers || nWorker >= m_nWorkerCount ) {
		return 0;
	}
	SIRTaskWorkerContext& rWorker = m_pWorkerContexts[nWorker];
	const uint64_t nNow = SIRPlatformTime::getMonotonicNanoseconds();
	if ( rWorker.m_nLastWake ) {
		rWorker.m_nWakeToWorkNs.fetch_add( nNow - rWorker.m_nLastWake, std::memory_order_relaxed );
		rWorker.m_nWakeSamples.fetch_add( 1, std::memory_order_relaxed );
		rWorker.m_nLastWake = 0;
	}
	return nNow;
}

void SIRTaskScheduler::endWorkerProfile( uint32_t nWorker, uint64_t nStart ) noexcept
{
	if ( nStart ) {
		m_pWorkerContexts[nWorker].m_nBusyNs.fetch_add( SIRPlatformTime::getMonotonicNanoseconds() - nStart, std::memory_order_relaxed );
	}
}

void SIRTaskScheduler::wakeProviderLocked( uint32_t iProvider ) noexcept
{
	if ( m_bProviderBound[iProvider] && m_ProviderOwners[iProvider].nValue == m_OwnerThread.nValue ) {
		notifyOwnerLocked();
	}
	if ( m_bProviderWaiting[iProvider] && !m_bProviderNotified[iProvider] ) {
		m_bProviderNotified[iProvider] = m_providerEvents[iProvider].post() == SIRSemaphoreResult::SemaphoreOk;
	}
}

bool SIRTaskScheduler::wakeProvider( SIRTaskExecutor eExecutor ) noexcept
{
	if ( eExecutor < SIRTaskExecutor::TaskExecRender || eExecutor >= SIRTaskExecutor::TaskExecCount ) {
		return false;
	}
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( !m_bInitialized || m_bClosing ) {
		return false;
	}
	const uint32_t iProvider = static_cast<uint32_t>( eExecutor ) - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender );
	const bool bSharedOwner = m_bProviderBound[iProvider] && m_ProviderOwners[iProvider].nValue == m_OwnerThread.nValue;
	if ( bSharedOwner ) {
		notifyOwnerLocked();
	}
	if ( !m_bProviderNotified[iProvider] ) {
		m_bProviderNotified[iProvider] = m_providerEvents[iProvider].post() == SIRSemaphoreResult::SemaphoreOk;
	}
	return bSharedOwner || m_bProviderNotified[iProvider];
}

bool SIRTaskScheduler::waitProviderReady( SIRTaskExecutor eExecutor, uint64_t nTimeoutNs ) noexcept
{
	if ( eExecutor < SIRTaskExecutor::TaskExecRender || eExecutor >= SIRTaskExecutor::TaskExecCount || s_pRunningScheduler == this ) {
		return false;
	}
	const uint32_t iExecutor = static_cast<uint32_t>( eExecutor );
	const uint32_t iProvider = iExecutor - static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender );
	m_Mutex.lock();
	if ( !m_bInitialized || m_bClosing || !m_bProviderBound[iProvider] ) {
		m_Mutex.unlock();
		return false;
	}
	if ( !SIRThread::isCurrentThread( m_ProviderOwners[iProvider] ) || m_bProviderWaiting[iProvider] ) {
		m_Mutex.unlock();
		return false;
	}
	const bool bReady = m_GlobalQueues[iExecutor].m_nCount.load( std::memory_order_acquire ) != 0;
	if ( bReady || m_bProviderNotified[iProvider] ) {
		if ( m_bProviderNotified[iProvider] ) {
			static_cast<void>( m_providerEvents[iProvider].tryWait() );
			m_bProviderNotified[iProvider] = false;
		}
		m_Mutex.unlock();
		return bReady;
	}
	m_bProviderWaiting[iProvider] = true;
	m_Mutex.unlock();
	static_cast<void>( m_providerEvents[iProvider].waitForNanoseconds( nTimeoutNs ) );
	m_Mutex.lock();
	// A producer may have signaled just after timeout. Consume any late permit
	// while the predicate lock excludes producers, before the next wait.
	static_cast<void>( m_providerEvents[iProvider].tryWait() );
	m_bProviderWaiting[iProvider] = false;
	m_bProviderNotified[iProvider] = false;
	const bool bStillReady = m_bInitialized && !m_bClosing && m_GlobalQueues[iExecutor].m_nCount.load( std::memory_order_acquire ) != 0;
	m_Mutex.unlock();
	return bStillReady;
}

void SIRTaskScheduler::notifyOwnerLocked( void ) noexcept
{
	m_nProgress.fetch_add( 1, std::memory_order_release );
	if ( m_bOwnerWaiting && !m_bOwnerNotified ) {
		m_bOwnerNotified = m_ownerEvent.post() == SIRSemaphoreResult::SemaphoreOk;
	}
}

void SIRTaskScheduler::notifyOwner( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	if ( m_bInitialized && !m_bClosing ) {
		notifyOwnerLocked();
	}
}

uint64_t SIRTaskScheduler::progressRevision( void ) const noexcept
{
	return m_nProgress.load( std::memory_order_acquire );
}

bool SIRTaskScheduler::hasOwnerWorkLocked( void ) const noexcept
{
	if ( m_GlobalQueues[static_cast<uint32_t>( SIRTaskExecutor::TaskExecMain )].m_nCount.load( std::memory_order_acquire ) ) {
		return true;
	}
	if ( !m_nWorkerCount && ( m_nReadyCpu.load( std::memory_order_acquire ) || m_nCompiledReady.load( std::memory_order_acquire ) ) ) {
		return true;
	}
	const uint32_t iFirst = static_cast<uint32_t>( SIRTaskExecutor::TaskExecRender );
	for ( uint32_t i = iFirst; i < static_cast<uint32_t>( SIRTaskExecutor::TaskExecCount ); ++i ) {
		const uint32_t iProvider = i - iFirst;
		if ( m_bProviderBound[iProvider] && m_ProviderOwners[iProvider].nValue == m_OwnerThread.nValue &&
			 m_GlobalQueues[i].m_nCount.load( std::memory_order_acquire ) ) {
			return true;
		}
	}
	return false;
}

bool SIRTaskScheduler::waitOwnerProgress( uint64_t nObserved, uint64_t nTimeoutNs ) noexcept
{
	if ( s_pRunningScheduler == this ) {
		return false;
	}
	m_Mutex.lock();
	if ( !m_bInitialized || m_bClosing || !SIRThread::isCurrentThread( m_OwnerThread ) ) {
		m_Mutex.unlock();
		return false;
	}
	if ( progressRevision() != nObserved || hasOwnerWorkLocked() ) {
		m_Mutex.unlock();
		return true;
	}
	m_bOwnerWaiting = true;
	m_Mutex.unlock();
	static_cast<void>( m_ownerEvent.waitForNanoseconds( nTimeoutNs ) );
	m_Mutex.lock();
	static_cast<void>( m_ownerEvent.tryWait() );
	m_bOwnerWaiting = false;
	m_bOwnerNotified = false;
	const bool bChanged = progressRevision() != nObserved || hasOwnerWorkLocked();
	m_Mutex.unlock();
	return bChanged;
}

bool SIRTaskScheduler::isQuiescent( void ) noexcept
{
	SIRScopedLock<SIRMutex> lock( m_Mutex );
	return m_bInitialized && !m_bClosing && !m_nActive && !m_nExecutingProviders && !m_nPendingProviders &&
		!m_nCompiledOutstanding.load( std::memory_order_acquire ) && !m_nTerminalNotifications;
}

uint32_t SIRTaskScheduler::taskCapacity( void ) const noexcept
{
	return m_nTaskCapacity;
}

uint32_t SIRTaskScheduler::dependencyCapacity( void ) const noexcept
{
	return m_nDependencyCapacity;
}
