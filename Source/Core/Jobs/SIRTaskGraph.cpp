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

#include <Core/Base/SIRHashOps.h>
#include <Core/Jobs/SIRTaskGraph.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/Storage/SIRRawStorage.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t SIR_GRAPH_NONE = std::numeric_limits<uint32_t>::max();

// Contiguous ranges of access records, independent of executable tasks.
struct SIRTaskGraphPassRecord
{
	uint32_t nFirstAccess;
	uint32_t nAccessCount;
};

struct SIRTaskGraphAccessRecord
{
	SIRTaskGraphResourceKey keyResource;
	uint64_t nOffset;
	uint64_t nEnd;
	uint32_t nPass;
	uint32_t nNext;
	uint32_t nPrev;
	SIRTaskGraphAccessMode eMode;
};

struct SIRTaskGraphResourceBucket
{
	SIRTaskGraphResourceKey keyResource;
	uint32_t nHead;
	bool bUsed;
};

static uint64_t sirGraphHashResource( SIRTaskGraphResourceKey keyResource ) noexcept
{
	return SIRHashOps::combineResource( keyResource.nLow, keyResource.nHigh );
}

template <typename T>
static void sirGraphAppendFootprint( uint64_t *pnBytes, uint32_t nCount ) noexcept
{
	// Fourteen arrays with 32-bit element counts, 16-bit-sized elements,
	// and 16-bit alignments cannot overflow a uint64_t footprint.
	static_assert( sizeof( T ) <= std::numeric_limits<uint16_t>::max(), "Task graph element grew beyond the footprint bound" );
	static_assert( alignof( T ) <= UINT16_MAX, "Task graph alignment grew beyond the footprint bound" );
	const uint64_t nAlignment = alignof( T );
	const uint64_t nAligned = ( *pnBytes + nAlignment - 1 ) & ~( nAlignment - 1 );
	*pnBytes = nAligned + static_cast<uint64_t>( nCount * sizeof( T ) );
}

template <typename T>
static T *sirGraphCarveArray( uint8_t **ppMemory, uint32_t nCount ) noexcept
{
	const uintptr_t nAlignment = alignof( T );
	const uintptr_t nAddress = ( reinterpret_cast<uintptr_t>( *ppMemory ) + nAlignment - 1 ) & ~( nAlignment - 1 );
	*ppMemory = ( uint8_t * )( nAddress + static_cast<uintptr_t>( nCount * sizeof( T ) ) );
	return reinterpret_cast<T *>( nAddress );
}

SIRTaskGraph::SIRTaskGraph( void ) noexcept
	: m_pMemory( nullptr ), m_pScheduler( nullptr ), m_pPasses( nullptr ), m_pAccesses( nullptr ), m_pBuckets( nullptr ), m_pExplicitEdges( nullptr ), m_pEdges( nullptr ),
	  m_pFirstOut( nullptr ), m_pEdgeNext( nullptr ), m_pIndegrees( nullptr ), m_pQueue( nullptr ), m_pTopological( nullptr ), m_pBatchTasks( nullptr ),
	  m_pBatchEdges( nullptr ), m_pBatchHandles( nullptr ), m_nPassCapacity( 0 ), m_nAccessCapacity( 0 ), m_nEdgeCapacity( 0 ), m_nBucketCapacity( 0 ), m_nPassCount( 0 ),
	  m_nAccessCount( 0 ), m_nExplicitEdgeCount( 0 ), m_nEdgeCount( 0 ), m_bInitialized( false ), m_bCompiled( false ), m_bSubmitted( false )
{
}

SIRTaskGraph::~SIRTaskGraph()
{
	// The resource arena owns graph metadata. No destruction while jobs
	// still refer to caller-owned pass contexts or retained task handles.
	if ( m_bSubmitted ) {
		SIR_CHECK( false );
	}
	SIRRawStorage::deallocate( m_allocator, m_storage, m_storageBytes, alignof( max_align_t ) );
}

bool SIRTaskGraph::init( SIRMemoryManager *pMemory, const SIRTaskGraphConfig& config ) noexcept
{
	return pMemory && pMemory->isInitialized() && initializeStorage( pMemory, nullptr, config );
}

bool SIRTaskGraph::init( const SIRContainerAllocator& allocator, const SIRTaskGraphConfig& config ) noexcept
{
	return initializeStorage( nullptr, &allocator, config );
}

bool SIRTaskGraph::initializeStorage( SIRMemoryManager *pMemory, const SIRContainerAllocator *allocator, const SIRTaskGraphConfig& config ) noexcept
{
	if ( m_bInitialized || config.nPassCapacity == 0 || config.nAccessCapacity == 0 ) {
		return false;
	}
	if ( config.nEdgeCapacity == 0 || config.nPassCapacity >= UINT32_MAX || config.nAccessCapacity >= UINT32_MAX ) {
		return false;
	}
	if ( config.nEdgeCapacity >= UINT32_MAX || config.nAccessCapacity > UINT32_MAX / 2 ) {
		return false;
	}
	uint32_t nBuckets = 1;
	while ( nBuckets <= config.nAccessCapacity * 2 ) {
		if ( nBuckets > UINT32_MAX / 2 ) {
			return false;
		}
		nBuckets *= 2;
	}
	// One page-accounted metadata reservation; failed admission does not
	// leave a partially initialized graph or consume multiple arena spans.
	uint64_t nStorageBytes = 0;
	sirGraphAppendFootprint<SIRTaskGraphPassRecord>( &nStorageBytes, config.nPassCapacity );
	sirGraphAppendFootprint<SIRTaskGraphAccessRecord>( &nStorageBytes, config.nAccessCapacity );
	sirGraphAppendFootprint<SIRTaskGraphResourceBucket>( &nStorageBytes, nBuckets );
	sirGraphAppendFootprint<SIRTaskGraphEdge>( &nStorageBytes, config.nEdgeCapacity );
	sirGraphAppendFootprint<SIRTaskGraphEdge>( &nStorageBytes, config.nEdgeCapacity );
	sirGraphAppendFootprint<uint32_t>( &nStorageBytes, config.nPassCapacity );
	sirGraphAppendFootprint<uint32_t>( &nStorageBytes, config.nEdgeCapacity );
	sirGraphAppendFootprint<uint32_t>( &nStorageBytes, config.nPassCapacity );
	sirGraphAppendFootprint<uint32_t>( &nStorageBytes, config.nPassCapacity );
	sirGraphAppendFootprint<uint32_t>( &nStorageBytes, config.nPassCapacity );
	sirGraphAppendFootprint<SIRTaskBatchEdge>( &nStorageBytes, config.nEdgeCapacity );
	if ( !config.bTopologyOnly ) {
		sirGraphAppendFootprint<SIRTaskGraphPass>( &nStorageBytes, config.nPassCapacity );
		sirGraphAppendFootprint<SIRTaskBatchTask>( &nStorageBytes, config.nPassCapacity );
		sirGraphAppendFootprint<SIRTaskHandle>( &nStorageBytes, config.nPassCapacity );
	}
	if ( nStorageBytes > SIZE_MAX ) {
		return false;
	}
	void *pStorage = nullptr;
	if ( allocator ) {
		if ( !SIRRawStorage::tryAllocate( allocator, static_cast<size_t>( nStorageBytes ), alignof( max_align_t ), &pStorage ) ) {
			return false;
		}
	} else {
		pStorage = pMemory->allocateMetadata( nStorageBytes, alignof( max_align_t ), SIRMemoryDomain::MemoryDomainCore );
	}
	if ( pStorage == nullptr ) {
		return false;
	}
	uint8_t *pCursor = static_cast<uint8_t *>( pStorage );
	m_pPasses = sirGraphCarveArray<SIRTaskGraphPassRecord>( &pCursor, config.nPassCapacity );
	m_pAccesses = sirGraphCarveArray<SIRTaskGraphAccessRecord>( &pCursor, config.nAccessCapacity );
	m_pBuckets = sirGraphCarveArray<SIRTaskGraphResourceBucket>( &pCursor, nBuckets );
	m_pExplicitEdges = sirGraphCarveArray<SIRTaskGraphEdge>( &pCursor, config.nEdgeCapacity );
	m_pEdges = sirGraphCarveArray<SIRTaskGraphEdge>( &pCursor, config.nEdgeCapacity );
	m_pFirstOut = sirGraphCarveArray<uint32_t>( &pCursor, config.nPassCapacity );
	m_pEdgeNext = sirGraphCarveArray<uint32_t>( &pCursor, config.nEdgeCapacity );
	m_pIndegrees = sirGraphCarveArray<uint32_t>( &pCursor, config.nPassCapacity );
	m_pQueue = sirGraphCarveArray<uint32_t>( &pCursor, config.nPassCapacity );
	m_pTopological = sirGraphCarveArray<uint32_t>( &pCursor, config.nPassCapacity );
	m_pBatchEdges = sirGraphCarveArray<SIRTaskBatchEdge>( &pCursor, config.nEdgeCapacity );
	if ( !config.bTopologyOnly ) {
		m_pTaskDescriptors = sirGraphCarveArray<SIRTaskGraphPass>( &pCursor, config.nPassCapacity );
		m_pBatchTasks = sirGraphCarveArray<SIRTaskBatchTask>( &pCursor, config.nPassCapacity );
		m_pBatchHandles = sirGraphCarveArray<SIRTaskHandle>( &pCursor, config.nPassCapacity );
	}
	m_pMemory = pMemory;
	m_allocator = allocator;
	m_storage = allocator ? pStorage : nullptr;
	m_storageBytes = allocator ? static_cast<size_t>( nStorageBytes ) : 0;
	m_nPassCapacity = config.nPassCapacity;
	m_nAccessCapacity = config.nAccessCapacity;
	m_nEdgeCapacity = config.nEdgeCapacity;
	m_nBucketCapacity = nBuckets;
	m_bInitialized = true;
	return true;
}

bool SIRTaskGraph::reset( void ) noexcept
{
	if ( !m_bInitialized || m_bSubmitted ) {
		return false;
	}
	m_nPassCount = 0;
	m_nAccessCount = 0;
	m_nExplicitEdgeCount = 0;
	m_nEdgeCount = 0;
	m_bCompiled = false;
	return true;
}

bool SIRTaskGraph::addPass( const SIRTaskGraphPass& pass, const SIRTaskGraphAccess *pAccesses, uint32_t nAccesses, uint32_t *pnPassIndex ) noexcept
{
	if ( !m_bInitialized || m_bSubmitted || pnPassIndex == nullptr ) {
		return false;
	}
	if ( m_pTaskDescriptors && !pass.pFunction ) {
		return false;
	}
	if ( pass.eExecutor >= SIRTaskExecutor::TaskExecCount || pass.ePriority > SIRTaskPriority::TaskPriorityBackground ) {
		return false;
	}
	if ( m_nPassCount == m_nPassCapacity || nAccesses > m_nAccessCapacity - m_nAccessCount ) {
		return false;
	}
	if ( nAccesses != 0 && pAccesses == nullptr ) {
		return false;
	}
	for ( uint32_t iAccess = 0; iAccess < nAccesses; ++iAccess ) {
		const SIRTaskGraphAccess& access = pAccesses[iAccess];
		if ( ( access.keyResource.nLow == 0 && access.keyResource.nHigh == 0 ) || access.nBytes == 0 ) {
			return false;
		}
		if ( access.nBytes > UINT64_MAX - access.nOffset || access.eMode > SIRTaskGraphAccessMode::TaskGraphWrite ) {
			return false;
		}
	}
	const uint32_t nPass = m_nPassCount;
	m_pPasses[nPass] = { m_nAccessCount, nAccesses };
	if ( m_pTaskDescriptors ) {
		m_pTaskDescriptors[nPass] = pass;
	}
	for ( uint32_t iAccess = 0; iAccess < nAccesses; ++iAccess ) {
		const SIRTaskGraphAccess& access = pAccesses[iAccess];
		m_pAccesses[m_nAccessCount + iAccess] = { access.keyResource, access.nOffset, access.nOffset + access.nBytes, nPass, SIR_GRAPH_NONE, SIR_GRAPH_NONE, access.eMode };
	}
	m_nAccessCount += nAccesses;
	++m_nPassCount;
	m_bCompiled = false;
	*pnPassIndex = nPass;
	return true;
}

bool SIRTaskGraph::addDependency( uint32_t nBefore, uint32_t nAfter ) noexcept
{
	if ( !m_bInitialized || m_bSubmitted ) {
		return false;
	}
	if ( nBefore >= m_nPassCount || nAfter >= m_nPassCount || nBefore == nAfter ) {
		return false;
	}
	if ( m_nExplicitEdgeCount == m_nEdgeCapacity ) {
		return false;
	}
	m_pExplicitEdges[m_nExplicitEdgeCount++] = { nBefore, nAfter };
	m_bCompiled = false;
	return true;
}

uint32_t SIRTaskGraph::findResourceBucket( SIRTaskGraphResourceKey keyResource ) noexcept
{
	const uint32_t nMask = m_nBucketCapacity - 1;
	uint32_t nIndex = static_cast<uint32_t>( sirGraphHashResource( keyResource ) ) & nMask;
	for ( ;; ) {
		SIRTaskGraphResourceBucket& bucket = m_pBuckets[nIndex];
		if ( !bucket.bUsed ) {
			bucket.bUsed = true;
			bucket.keyResource = keyResource;
			bucket.nHead = SIR_GRAPH_NONE;
			return nIndex;
		}
		if ( ( bucket.keyResource.nLow == keyResource.nLow && bucket.keyResource.nHigh == keyResource.nHigh ) ) {
			return nIndex;
		}
		nIndex = ( nIndex + 1 ) & nMask;
	}
}

bool SIRTaskGraph::overlaps( const SIRTaskGraphAccessRecord& prior, const SIRTaskGraphAccessRecord& current ) const noexcept
{
	return prior.nOffset < current.nEnd && current.nOffset < prior.nEnd;
}

bool SIRTaskGraph::appendEdge( uint32_t nBefore, uint32_t nAfter ) noexcept
{
	// All callers provide distinct passes: explicit edges reject self-dependencies
	// at admission, and hazard analysis compares accesses from different passes.
	for ( uint32_t nEdge = m_pFirstOut[nBefore]; nEdge != SIR_GRAPH_NONE; nEdge = m_pEdgeNext[nEdge] ) {
		if ( m_pEdges[nEdge].nAfter == nAfter ) {
			return true;
		}
	}
	if ( m_nEdgeCount == m_nEdgeCapacity ) {
		return false;
	}
	const uint32_t nEdge = m_nEdgeCount++;
	m_pEdges[nEdge] = { nBefore, nAfter };
	m_pEdgeNext[nEdge] = m_pFirstOut[nBefore];
	m_pFirstOut[nBefore] = nEdge;
	++m_pIndegrees[nAfter];
	return true;
}

// Build the access frontier in declaration order. Resource keys partition the
// hazard search; overlapping intervals require an edge when either access writes.
// Fully covered intervals can be removed after a writer orders against them,
// while partially covered intervals stay in the frontier. Explicit edges share
// the same graph, so a contradictory explicit order can still produce a cycle.
// The topological traversal consumes the temporary indegree array.
SIRTaskGraphStatus SIRTaskGraph::compile( void ) noexcept
{
	if ( !m_bInitialized || m_bSubmitted || m_nPassCount == 0 ) {
		return SIRTaskGraphStatus::TaskGraphInvalid;
	}
	m_bCompiled = false;
	m_nEdgeCount = 0;
	for ( uint32_t iPass = 0; iPass < m_nPassCount; ++iPass ) {
		m_pFirstOut[iPass] = SIR_GRAPH_NONE;
		m_pIndegrees[iPass] = 0;
	}
	memset( m_pBuckets, 0, static_cast<size_t>( m_nBucketCapacity * sizeof( SIRTaskGraphResourceBucket ) ) );
	for ( uint32_t i = 0; i < m_nExplicitEdgeCount; ++i ) {
		if ( !appendEdge( m_pExplicitEdges[i].nBefore, m_pExplicitEdges[i].nAfter ) ) {
			return SIRTaskGraphStatus::TaskGraphCapacity;
		}
	}
	for ( uint32_t iPass = 0; iPass < m_nPassCount; ++iPass ) {
		const SIRTaskGraphPassRecord& pass = m_pPasses[iPass];
		for ( uint32_t iAccess = pass.nFirstAccess; iAccess < pass.nFirstAccess + pass.nAccessCount; ++iAccess ) {
			SIRTaskGraphAccessRecord& access = m_pAccesses[iAccess];
			const uint32_t nBucket = findResourceBucket( access.keyResource );
			SIRTaskGraphResourceBucket& bucket = m_pBuckets[nBucket];
			uint32_t nEarlier = bucket.nHead;
			while ( nEarlier != SIR_GRAPH_NONE ) {
				SIRTaskGraphAccessRecord& earlier = m_pAccesses[nEarlier];
				const uint32_t nNext = earlier.nNext;
				const bool bOverlap = overlaps( earlier, access );
				if ( earlier.nPass != access.nPass && bOverlap ) {
					const bool bWriteHazard = earlier.eMode == SIRTaskGraphAccessMode::TaskGraphWrite || access.eMode == SIRTaskGraphAccessMode::TaskGraphWrite;
					if ( bWriteHazard && !appendEdge( earlier.nPass, access.nPass ) ) {
						return SIRTaskGraphStatus::TaskGraphCapacity;
					}
				}
				// Once a later writer covers the full old interval, future
				// accesses need only order against this writer. Partial writes
				// retain the uncovered prior interval conservatively.
				if ( access.eMode == SIRTaskGraphAccessMode::TaskGraphWrite && earlier.nOffset >= access.nOffset && earlier.nEnd <= access.nEnd ) {
					if ( earlier.nPrev == SIR_GRAPH_NONE ) {
						bucket.nHead = earlier.nNext;
					} else {
						m_pAccesses[earlier.nPrev].nNext = earlier.nNext;
					}
					if ( earlier.nNext != SIR_GRAPH_NONE ) {
						m_pAccesses[earlier.nNext].nPrev = earlier.nPrev;
					}
				}
				nEarlier = nNext;
			}
			access.nPrev = SIR_GRAPH_NONE;
			access.nNext = bucket.nHead;
			if ( access.nNext != SIR_GRAPH_NONE ) {
				m_pAccesses[access.nNext].nPrev = iAccess;
			}
			bucket.nHead = iAccess;
		}
	}
	// Kahn's traversal produces a deterministic topological index, rejecting
	// cycles introduced by explicit dependencies against resource hazards.
	uint32_t nHead = 0;
	uint32_t nTail = 0;
	for ( uint32_t iPass = 0; iPass < m_nPassCount; ++iPass ) {
		if ( m_pIndegrees[iPass] == 0 ) {
			m_pQueue[nTail++] = iPass;
		}
	}
	uint32_t nProcessed = 0;
	while ( nHead < nTail ) {
		const uint32_t nPass = m_pQueue[nHead++];
		m_pTopological[nProcessed++] = nPass;
		for ( uint32_t nEdge = m_pFirstOut[nPass]; nEdge != SIR_GRAPH_NONE; nEdge = m_pEdgeNext[nEdge] ) {
			const uint32_t nNext = m_pEdges[nEdge].nAfter;
			if ( --m_pIndegrees[nNext] == 0 ) {
				m_pQueue[nTail++] = nNext;
			}
		}
	}
	if ( nProcessed != m_nPassCount ) {
		return SIRTaskGraphStatus::TaskGraphCycle;
	}
	// The queue is no longer needed after Kahn's traversal. Retain its storage
	// as the inverse permutation and compile scheduler edges once for every client.
	for ( uint32_t iPass = 0; iPass < m_nPassCount; ++iPass ) {
		m_pQueue[m_pTopological[iPass]] = iPass;
	}
	for ( uint32_t iEdge = 0; iEdge < m_nEdgeCount; ++iEdge ) {
		m_pBatchEdges[iEdge] = { m_pQueue[m_pEdges[iEdge].nBefore], m_pQueue[m_pEdges[iEdge].nAfter] };
	}
	m_bCompiled = true;
	return SIRTaskGraphStatus::TaskGraphOk;
}

uint32_t SIRTaskGraph::getPassCount( void ) const noexcept
{
	return m_nPassCount;
}

uint32_t SIRTaskGraph::getEdgeCount( void ) const noexcept
{
	return m_bCompiled ? m_nEdgeCount : 0;
}

bool SIRTaskGraph::getEdge( uint32_t nIndex, SIRTaskGraphEdge *pEdge ) const noexcept
{
	if ( !m_bCompiled || nIndex >= m_nEdgeCount || pEdge == nullptr ) {
		return false;
	}
	*pEdge = m_pEdges[nIndex];
	return true;
}

bool SIRTaskGraph::getTopologicalPass( uint32_t nIndex, uint32_t *pnPass ) const noexcept
{
	if ( !m_bCompiled || nIndex >= m_nPassCount || pnPass == nullptr ) {
		return false;
	}
	*pnPass = m_pTopological[nIndex];
	return true;
}

SIRSpan<const uint32_t> SIRTaskGraph::topologicalPasses( void ) const noexcept
{
	return m_bCompiled ? SIRSpan<const uint32_t>( m_pTopological, m_nPassCount ) : SIRSpan<const uint32_t>{};
}

SIRSpan<const SIRTaskBatchEdge> SIRTaskGraph::batchEdges( void ) const noexcept
{
	return m_bCompiled ? SIRSpan<const SIRTaskBatchEdge>( m_pBatchEdges, m_nEdgeCount ) : SIRSpan<const SIRTaskBatchEdge>{};
}

// The compiler already owns the topological permutation and batch edges.
bool SIRTaskGraph::submit( SIRTaskScheduler *pScheduler ) noexcept
{
	if ( !m_bCompiled || m_bSubmitted || !pScheduler ) {
		return false;
	}
	if ( !m_pTaskDescriptors ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nPassCount; ++i ) {
		const uint32_t nPass = m_pTopological[i];
		const SIRTaskGraphPass& pass = m_pTaskDescriptors[nPass];
		if ( pass.pRequiredScheduler && pass.pRequiredScheduler != pScheduler ) {
			return false;
		}
		m_pBatchTasks[i] = { pass.pFunction, pass.pContext, pass.ePriority, pass.eExecutor, nullptr, pass.bMaySuspend };
	}
	if ( !pScheduler->submitBatch( { m_pBatchTasks, m_nPassCount, m_pBatchEdges, m_nEdgeCount }, m_pBatchHandles ) ) {
		return false;
	}
	m_pScheduler = pScheduler;
	m_bSubmitted = true;
	return true;
}

bool SIRTaskGraph::getSubmittedHandle( uint32_t nPass, SIRTaskHandle *pHandle ) const noexcept
{
	if ( !m_bSubmitted || pHandle == nullptr || nPass >= m_nPassCount ) {
		return false;
	}
	*pHandle = m_pBatchHandles[m_pQueue[nPass]];
	return true;
}

bool SIRTaskGraph::queryExecution( SIRTaskGraphExecutionSummary *pSummary ) const noexcept
{
	if ( !m_bSubmitted || m_pScheduler == nullptr || pSummary == nullptr ) {
		return false;
	}
	SIRTaskGraphExecutionSummary summary{};
	summary.nTotal = m_nPassCount;
	for ( uint32_t iPass = 0; iPass < m_nPassCount; ++iPass ) {
		const SIRTaskHandle task = m_pBatchHandles[iPass];
		switch ( m_pScheduler->getState( task ) ) {
		case SIRTaskState::TaskCompleted:
			++summary.nSucceeded;
			break;
		case SIRTaskState::TaskFailed:
			++summary.nFailed;
			break;
		case SIRTaskState::TaskCancelled:
			++summary.nCancelled;
			break;
		case SIRTaskState::TaskBlocked:
		case SIRTaskState::TaskQueued:
		case SIRTaskState::TaskRunning:
		case SIRTaskState::TaskAwaitingProvider:
		case SIRTaskState::TaskSuspended:
			++summary.nPending;
			break;
		default:
			return false;
		}
	}
	if ( summary.nPending != 0 ) {
		summary.eState = SIRTaskGraphExecutionState::TaskGraphExecPending;
	} else if ( summary.nFailed != 0 ) {
		summary.eState = SIRTaskGraphExecutionState::TaskGraphExecFailed;
	} else if ( summary.nCancelled != 0 ) {
		summary.eState = SIRTaskGraphExecutionState::TaskGraphExecCancelled;
	} else {
		summary.eState = SIRTaskGraphExecutionState::TaskGraphExecSucceeded;
	}
	*pSummary = summary;
	return true;
}

bool SIRTaskGraph::cancelExecution( void ) noexcept
{
	if ( !m_bSubmitted || m_pScheduler == nullptr ) {
		return false;
	}
	for ( uint32_t iPass = 0; iPass < m_nPassCount; ++iPass ) {
		const SIRTaskHandle task = m_pBatchHandles[iPass];
		const SIRTaskState eState = m_pScheduler->getState( task );
		if ( eState == SIRTaskState::TaskCompleted || eState == SIRTaskState::TaskFailed || eState == SIRTaskState::TaskCancelled ) {
			continue;
		}
		if ( eState == SIRTaskState::TaskInvalid ) {
			return false;
		}
		if ( !m_pScheduler->cancel( task ) ) {
			// An already-finished task may race with the cancellation request.
			const SIRTaskState eNow = m_pScheduler->getState( task );
			if ( eNow != SIRTaskState::TaskCompleted && eNow != SIRTaskState::TaskFailed && eNow != SIRTaskState::TaskCancelled ) {
				return false;
			}
		}
	}
	return true;
}

// Validate terminal state for all handles before releasing any of them. Resetting
// or reusing this graph before the callbacks finish would invalidate the execution
// mapping and potentially leave scheduler-owned handles unreleased.
bool SIRTaskGraph::releaseSubmitted( void ) noexcept
{
	if ( !m_bSubmitted || m_pScheduler == nullptr ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nPassCount; ++i ) {
		const SIRTaskHandle task = m_pBatchHandles[i];
		if ( task.nGeneration == 0 ) {
			continue;
		}
		const SIRTaskState eState = m_pScheduler->getState( task );
		if ( eState != SIRTaskState::TaskCompleted && eState != SIRTaskState::TaskFailed && eState != SIRTaskState::TaskCancelled ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < m_nPassCount; ++i ) {
		SIRTaskHandle& task = m_pBatchHandles[i];
		if ( task.nGeneration != 0 ) {
			if ( !m_pScheduler->releaseTask( task ) ) {
				return false;
			}
			task = { SIR_GRAPH_NONE, 0 };
		}
	}
	m_pScheduler = nullptr;
	m_bSubmitted = false;
	return true;
}

uint32_t SIRTaskGraph::firstOutgoing( uint32_t pass ) const noexcept
{
	return m_bCompiled && pass < m_nPassCount ? m_pFirstOut[pass] : UINT32_MAX;
}

uint32_t SIRTaskGraph::nextOutgoing( uint32_t edge ) const noexcept
{
	return m_bCompiled && edge < m_nEdgeCount ? m_pEdgeNext[edge] : UINT32_MAX;
}

// Cold compilation only. The reserved high bit separates raw CPU hazards
// from GRDG object handles, which may be remapped to frame-local owners.
bool SIRTaskGraph::externalConflict( uint32_t iBefore, uint32_t iAfter ) const noexcept
{
	if ( iBefore >= m_nPassCount || iAfter >= m_nPassCount ) {
		return false;
	}
	const SIRTaskGraphPassRecord& rBefore = m_pPasses[iBefore];
	const SIRTaskGraphPassRecord& rAfter = m_pPasses[iAfter];
	for ( uint32_t i = rBefore.nFirstAccess; i < rBefore.nFirstAccess + rBefore.nAccessCount; ++i ) {
		const SIRTaskGraphAccessRecord& a = m_pAccesses[i];
		if ( !( a.keyResource.nHigh >> 63 ) ) {
			continue;
		}
		for ( uint32_t j = rAfter.nFirstAccess; j < rAfter.nFirstAccess + rAfter.nAccessCount; ++j ) {
			const SIRTaskGraphAccessRecord& b = m_pAccesses[j];
			if ( a.keyResource.nLow != b.keyResource.nLow || a.keyResource.nHigh != b.keyResource.nHigh || !overlaps( a, b ) ) {
				continue;
			}
			if ( a.eMode == SIRTaskGraphAccessMode::TaskGraphWrite || b.eMode == SIRTaskGraphAccessMode::TaskGraphWrite ) {
				return true;
			}
		}
	}
	return false;
}
