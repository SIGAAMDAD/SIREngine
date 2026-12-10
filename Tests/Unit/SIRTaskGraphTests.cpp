/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Jobs/SIRTaskGraph.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>

#define SIR_GRAPH_CHECK( condition )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "Task graph test failed %s:%d: %s\n", __FILE__, __LINE__, #condition );                                       \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

static sirTaskResult_t graphCount( void *pContext, SIRTaskHandle ) noexcept
{
	( ( std::atomic<uint32_t> * )pContext )->fetch_add( 1 );
	return TaskResultSuccess;
}

static sirTaskResult_t graphFail( void *, SIRTaskHandle ) noexcept
{
	return TaskResultFailure;
}

static SIRMemoryManager *sirGraphMakeMemory( SIRMemoryManager *pMemory )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 32ULL * 1024 * 1024, 8ULL * 1024 * 1024, 32 };
	SIR_GRAPH_CHECK( pMemory->init( memoryConfig ) );
	return pMemory;
}

static bool graphHasEdge( const SIRTaskGraph& graph, uint32_t nBefore, uint32_t nAfter )
{
	for ( uint32_t iEdge = 0; iEdge < graph.getEdgeCount(); ++iEdge ) {

		SIRTaskGraphEdge edge = {};
		SIR_GRAPH_CHECK( graph.getEdge( iEdge, &edge ) );
		if ( edge.nBefore == nBefore && edge.nAfter == nAfter ) {
			return true;
		}
	}
	return false;
}

static void testAccessHazards( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 16, 32, 64 } ) );
	std::atomic<uint32_t> nCounter( 0 );
	const SIRTaskGraphPass pass = { graphCount, &nCounter, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphAccess accesses[] = { { { 1, 0 }, 0, 10, TaskGraphRead },   { { 1, 0 }, 0, 10, TaskGraphRead },
	                                          { { 1, 0 }, 0, 10, TaskGraphWrite },  { { 1, 0 }, 0, 10, TaskGraphRead },
	                                          { { 1, 0 }, 20, 10, TaskGraphWrite }, { { 1, 0 }, 0, 10, TaskGraphWrite },
	                                          { { 2, 0 }, 0, 10, TaskGraphWrite },  { { 1, 17 }, 0, 10, TaskGraphWrite } };
	for ( uint32_t i = 0; i < 8; ++i ) {
		uint32_t nPass = UINT32_MAX;
		SIR_GRAPH_CHECK( graph.addPass( pass, &accesses[i], 1, &nPass ) );
		SIR_GRAPH_CHECK( nPass == i );
	}
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( !graphHasEdge( graph, 0, 1 ) );
	SIR_GRAPH_CHECK( graphHasEdge( graph, 0, 2 ) );
	SIR_GRAPH_CHECK( graphHasEdge( graph, 1, 2 ) );
	SIR_GRAPH_CHECK( graphHasEdge( graph, 2, 3 ) );
	SIR_GRAPH_CHECK( graphHasEdge( graph, 3, 5 ) );
	SIR_GRAPH_CHECK( !graphHasEdge( graph, 4, 5 ) );
	SIR_GRAPH_CHECK( !graphHasEdge( graph, 6, 5 ) );
	SIR_GRAPH_CHECK( !graphHasEdge( graph, 7, 5 ) );
	SIR_GRAPH_CHECK( !graphHasEdge( graph, 0, 7 ) );
	// Recompilation must produce the same dependency count.
	const uint32_t nEdges = graph.getEdgeCount();
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.getEdgeCount() == nEdges );
	SIR_GRAPH_CHECK( graph.reset() );
	SIR_GRAPH_CHECK( graph.getPassCount() == 0 );
	memory.shutdown();
}

static void testWriteFrontierAndCapacity( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskGraph graph;
	constexpr uint32_t N_WRITES = 256;
	SIR_GRAPH_CHECK( graph.init( &memory, { N_WRITES, N_WRITES, N_WRITES } ) );
	const SIRTaskGraphPass pass = { graphCount, nullptr, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphAccess access = { { 3, 0 }, 0, 2048, TaskGraphWrite };
	for ( uint32_t i = 0; i < N_WRITES; ++i ) {
		uint32_t nIndex = UINT32_MAX;
		SIR_GRAPH_CHECK( graph.addPass( pass, &access, 1, &nIndex ) );
	}
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.getEdgeCount() == N_WRITES - 1 );
	SIR_GRAPH_CHECK( !graph.addPass( pass, &access, 1, nullptr ) );
	SIR_GRAPH_CHECK( graph.reset() );
	const SIRTaskGraphAccess bad = { { 3, 0 }, UINT64_MAX, 2, TaskGraphWrite };
	uint32_t nIndex = 0;
	SIR_GRAPH_CHECK( !graph.addPass( pass, &bad, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.getPassCount() == 0 );
	memory.shutdown();
}

static void testCyclesAndEdgeLimit( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 3, 3, 1 } ) );
	const SIRTaskGraphPass pass = { graphCount, nullptr, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphAccess read = { { 2, 0 }, 0, 8, TaskGraphRead };
	const SIRTaskGraphAccess write = { { 2, 0 }, 0, 8, TaskGraphWrite };
	uint32_t nIndex = 0;
	SIR_GRAPH_CHECK( graph.addPass( pass, &read, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.addPass( pass, &read, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.addPass( pass, &write, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphCapacity );
	SIR_GRAPH_CHECK( graph.reset() );
	SIR_GRAPH_CHECK( graph.addPass( pass, &write, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.addPass( pass, &read, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.addDependency( 1, 0 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphCapacity );
	memory.shutdown();

	// A second graph with room for both opposite edges rejects the cycle.
	SIRMemoryManager second;
	sirGraphMakeMemory( &second );
	SIRTaskGraph cyclic;
	SIR_GRAPH_CHECK( cyclic.init( &second, { 3, 3, 8 } ) );
	SIR_GRAPH_CHECK( cyclic.addPass( pass, &write, 1, &nIndex ) );
	SIR_GRAPH_CHECK( cyclic.addPass( pass, &read, 1, &nIndex ) );
	SIR_GRAPH_CHECK( cyclic.addDependency( 1, 0 ) );
	SIR_GRAPH_CHECK( cyclic.compile() == TaskGraphCycle );
	SIR_GRAPH_CHECK( cyclic.reset() );
	SIR_GRAPH_CHECK( cyclic.addPass( pass, &write, 1, &nIndex ) );
	SIR_GRAPH_CHECK( cyclic.addPass( pass, &read, 1, &nIndex ) );
	SIR_GRAPH_CHECK( cyclic.compile() == TaskGraphOk );
	second.shutdown();
}

static void testAtomicAdmissionAndExecution( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	std::atomic<uint32_t> nCounter( 0 );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 8, 8, 16 } ) );
	const SIRTaskGraphPass cpu = { graphCount, &nCounter, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphPass main = { graphCount, &nCounter, TaskPriorityNormal, TaskExecMain };
	const SIRTaskGraphAccess read = { { 7, 0 }, 0, 32, TaskGraphRead };
	const SIRTaskGraphAccess write = { { 7, 0 }, 0, 32, TaskGraphWrite };
	uint32_t nIndex = 0;
	SIR_GRAPH_CHECK( graph.addPass( cpu, &write, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.addPass( main, &read, 1, &nIndex ) );
	SIR_GRAPH_CHECK( graph.addPass( cpu, nullptr, 0, &nIndex ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );

	SIRTaskScheduler tiny;
	SIR_GRAPH_CHECK( tiny.init( &memory, { 2, 0, 4 } ) );
	SIR_GRAPH_CHECK( !graph.submit( &tiny ) );
	SIR_GRAPH_CHECK( tiny.getActiveCount() == 0 );
	SIR_GRAPH_CHECK( nCounter.load() == 0 );
	SIR_GRAPH_CHECK( tiny.shutdown() );

	SIRTaskScheduler scheduler;
	SIR_GRAPH_CHECK( scheduler.init( &memory, { 8, 0, 8 } ) );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphInvalid );
	SIR_GRAPH_CHECK( !graph.reset() );
	SIR_GRAPH_CHECK( !graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( scheduler.pumpMain( 8 ) == 0 );
	SIR_GRAPH_CHECK( scheduler.pumpCPU( 8 ) == 2 );
	SIR_GRAPH_CHECK( scheduler.pumpMain( 8 ) == 1 );
	SIR_GRAPH_CHECK( nCounter.load() == 3 );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( scheduler.getActiveCount() == 0 );
	SIR_GRAPH_CHECK( graph.reset() );
	SIR_GRAPH_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testFailurePropagationAndBatchValidation( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskScheduler scheduler;
	SIR_GRAPH_CHECK( scheduler.init( &memory, { 8, 0, 8 } ) );
	const SIRTaskBatchTask tasks[] = { { graphCount, nullptr, TaskPriorityNormal, TaskExecCpu },
	                                     { graphCount, nullptr, TaskPriorityNormal, TaskExecCpu } };
	const SIRTaskBatchEdge invalid = { 1, 0 };
	SIRTaskHandle handles[2] = { { 42, 77 }, { 43, 78 } };
	SIR_GRAPH_CHECK( !scheduler.submitBatch( { tasks, 2, &invalid, 1 }, handles ) );
	SIR_GRAPH_CHECK( handles[0].nSlot == 42 && handles[1].nSlot == 43 );
	SIR_GRAPH_CHECK( scheduler.getActiveCount() == 0 );

	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 4, 4, 8 } ) );
	const SIRTaskGraphPass first = { graphFail, nullptr, TaskPriorityNormal, TaskExecCpu };
	std::atomic<uint32_t> nCount( 0 );
	const SIRTaskGraphPass dependent = { graphCount, &nCount, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphAccess write = { { 5, 0 }, 0, 128, TaskGraphWrite };
	const SIRTaskGraphAccess read = { { 5, 0 }, 0, 128, TaskGraphRead };
	uint32_t nPass = UINT32_MAX;
	SIR_GRAPH_CHECK( graph.addPass( first, &write, 1, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( dependent, &read, 1, &nPass ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( scheduler.pumpCPU( 5 ) == 1 );
	SIR_GRAPH_CHECK( nCount.load() == 0 );
	SIRTaskHandle h = {};
	SIR_GRAPH_CHECK( graph.getSubmittedHandle( 1, &h ) );
	SIR_GRAPH_CHECK( scheduler.getState( h ) == TaskCancelled );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static uint32_t graphNextRandom( uint32_t *pnSeed ) noexcept
{
	*pnSeed = ( *pnSeed * UINT32_C( 1664525 ) ) + UINT32_C( 1013904223 );
	return *pnSeed;
}

// Compare graph reachability against the conservative O(N^2) hazard oracle.
// Frontier pruning may remove direct edges but must preserve every ordering.
static void testRandomizedRangeHazards( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskGraph graph;
	constexpr uint32_t N_PASSES = 40;
	SIR_GRAPH_CHECK( graph.init( &memory, { N_PASSES, N_PASSES, N_PASSES * N_PASSES } ) );
	const SIRTaskGraphPass pass = { graphCount, nullptr, TaskPriorityNormal, TaskExecCpu };
	uint32_t nSeed = 0x38B4DA69;
	for ( uint32_t iCase = 0; iCase < 60; ++iCase ) {
		SIR_GRAPH_CHECK( graph.reset() );
		SIRTaskGraphAccess accesses[N_PASSES] = {};
		bool bReachable[N_PASSES][N_PASSES] = {};
		for ( uint32_t i = 0; i < N_PASSES; ++i ) {
			accesses[i] = { { 1 + graphNextRandom( &nSeed ) % 6, 0 },
			                ( graphNextRandom( &nSeed ) % 12 ) * 8,
			                8 * ( 1 + graphNextRandom( &nSeed ) % 6 ),
			                ( graphNextRandom( &nSeed ) & 1 ) != 0 ? TaskGraphWrite : TaskGraphRead };
			uint32_t nPass = UINT32_MAX;
			SIR_GRAPH_CHECK( graph.addPass( pass, accesses + i, 1, &nPass ) );
		}
		SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
		for ( uint32_t iEdge = 0; iEdge < graph.getEdgeCount(); ++iEdge ) {
			SIRTaskGraphEdge edge = {};
			SIR_GRAPH_CHECK( graph.getEdge( iEdge, &edge ) );
			bReachable[edge.nBefore][edge.nAfter] = true;
		}
		for ( uint32_t iMid = 0; iMid < N_PASSES; ++iMid ) {
			for ( uint32_t iBefore = 0; iBefore < N_PASSES; ++iBefore ) {
				for ( uint32_t iAfter = 0; iAfter < N_PASSES; ++iAfter ) {
					bReachable[iBefore][iAfter] |= bReachable[iBefore][iMid] && bReachable[iMid][iAfter];
				}
			}
		}
		for ( uint32_t iBefore = 0; iBefore < N_PASSES; ++iBefore ) {
			for ( uint32_t iAfter = iBefore + 1; iAfter < N_PASSES; ++iAfter ) {
				const SIRTaskGraphAccess& before = accesses[iBefore];
				const SIRTaskGraphAccess& after = accesses[iAfter];
				const bool bOverlap = before.nOffset < after.nOffset + after.nBytes && after.nOffset < before.nOffset + before.nBytes;
				if ( before.keyResource.nLow == after.keyResource.nLow && before.keyResource.nHigh == after.keyResource.nHigh && bOverlap &&
				     ( before.eMode == TaskGraphWrite || after.eMode == TaskGraphWrite ) ) {
					SIR_GRAPH_CHECK( bReachable[iBefore][iAfter] );
				}
			}
		}
	}
	memory.shutdown();
}

static void testParallelGraphDispatch( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskScheduler scheduler;
	SIR_GRAPH_CHECK( scheduler.init( &memory, { 128, 4, 256 } ) );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 96, 96, 256 } ) );
	std::atomic<uint32_t> nCounter( 0 );
	const SIRTaskGraphPass pass = { graphCount, &nCounter, TaskPriorityNormal, TaskExecCpu };
	for ( uint32_t i = 0; i < 96; ++i ) {
		const SIRTaskGraphAccess access = { { 100 + i % 8, 0 }, 0, 256, TaskGraphWrite };
		uint32_t nPass = UINT32_MAX;
		SIR_GRAPH_CHECK( graph.addPass( pass, &access, 1, &nPass ) );
	}
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.getEdgeCount() == 88 );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	for ( uint32_t i = 88; i < 96; ++i ) {
		SIRTaskHandle handle = {};
		SIR_GRAPH_CHECK( graph.getSubmittedHandle( i, &handle ) );
		SIR_GRAPH_CHECK( scheduler.waitTask( handle ) );
		SIR_GRAPH_CHECK( scheduler.getState( handle ) == TaskCompleted );
	}
	SIR_GRAPH_CHECK( nCounter.load() == 96 );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( scheduler.getActiveCount() == 0 );
	SIR_GRAPH_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static sirTaskResult_t graphPending( void *pContext, SIRTaskHandle ) noexcept
{
	( ( std::atomic<uint32_t> * )pContext )->fetch_add( 1 );
	return TaskResultPending;
}

static void testGraphExecutionSummaryAndProviderLifetime( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskScheduler scheduler;
	SIR_GRAPH_CHECK( scheduler.init( &memory, { 12, 0, 24 } ) );
	SIR_GRAPH_CHECK( scheduler.bindProviderOwner( TaskExecRender ) );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 4, 4, 8 } ) );
	std::atomic<uint32_t> nCalls( 0 );
	uint32_t nPass = UINT32_MAX;
	const SIRTaskGraphPass cpu = { graphCount, &nCalls, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphPass render = { graphPending, &nCalls, TaskPriorityNormal, TaskExecRender };
	const SIRTaskGraphPass main = { graphCount, &nCalls, TaskPriorityNormal, TaskExecMain };
	const SIRTaskGraphAccess write = { { 8, 12 }, 0, 32, TaskGraphWrite };
	const SIRTaskGraphAccess read = { { 8, 12 }, 0, 32, TaskGraphRead };
	SIR_GRAPH_CHECK( graph.addPass( cpu, &write, 1, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( render, &read, 1, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( main, &read, 1, &nPass ) );
	SIR_GRAPH_CHECK( graph.addDependency( 1, 2 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIRTaskGraphExecutionSummary summary = {};
	SIR_GRAPH_CHECK( !graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( !graph.cancelExecution() );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( !graph.queryExecution( nullptr ) );
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.nPending == 3 && summary.nSucceeded == 0 );
	SIR_GRAPH_CHECK( summary.eState == TaskGraphExecPending );
	SIR_GRAPH_CHECK( scheduler.pumpCPU( 1 ) == 1 );
	SIR_GRAPH_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 1 );
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.nPending == 2 && summary.nSucceeded == 1 );
	SIR_GRAPH_CHECK( !graph.releaseSubmitted() );
	SIRTaskHandle renderHandle = {};
	SIR_GRAPH_CHECK( graph.getSubmittedHandle( 1, &renderHandle ) );
	SIR_GRAPH_CHECK( scheduler.completeProvider( renderHandle, TaskResultSuccess ) );
	SIR_GRAPH_CHECK( scheduler.pumpMain( 1 ) == 1 );
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.eState == TaskGraphExecSucceeded );
	SIR_GRAPH_CHECK( summary.nPending == 0 && summary.nSucceeded == 3 );
	SIR_GRAPH_CHECK( nCalls.load() == 3 );
	// Cancellation of a wholly terminal graph is a successful no-op.
	SIR_GRAPH_CHECK( graph.cancelExecution() );
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) && summary.nSucceeded == 3 );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( !graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( graph.reset() );
	SIR_GRAPH_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testGraphExecutionCancellationAndFailures( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskScheduler scheduler;
	SIR_GRAPH_CHECK( scheduler.init( &memory, { 12, 0, 24 } ) );
	SIR_GRAPH_CHECK( scheduler.bindProviderOwner( TaskExecPhysics ) );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 4, 4, 8 } ) );
	std::atomic<uint32_t> nCalls( 0 );
	uint32_t nPass = UINT32_MAX;
	const SIRTaskGraphPass physics = { graphPending, &nCalls, TaskPriorityNormal, TaskExecPhysics };
	const SIRTaskGraphPass child = { graphCount, &nCalls, TaskPriorityNormal, TaskExecCpu };
	SIR_GRAPH_CHECK( graph.addPass( physics, nullptr, 0, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( child, nullptr, 0, &nPass ) );
	SIR_GRAPH_CHECK( graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( scheduler.pumpProvider( TaskExecPhysics, 1 ) == 1 );
	SIR_GRAPH_CHECK( graph.cancelExecution() );
	SIRTaskGraphExecutionSummary summary = {};
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.eState == TaskGraphExecPending && summary.nPending == 1 );
	SIR_GRAPH_CHECK( summary.nCancelled == 1 );
	SIR_GRAPH_CHECK( !graph.releaseSubmitted() );
	SIRTaskHandle task = {};
	SIR_GRAPH_CHECK( graph.getSubmittedHandle( 0, &task ) );
	SIR_GRAPH_CHECK( scheduler.completeProvider( task, TaskResultSuccess ) );
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.eState == TaskGraphExecCancelled && summary.nCancelled == 2 );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( graph.reset() );
	const SIRTaskGraphPass failed = { graphFail, nullptr, TaskPriorityNormal, TaskExecCpu };
	SIR_GRAPH_CHECK( graph.addPass( failed, nullptr, 0, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( child, nullptr, 0, &nPass ) );
	SIR_GRAPH_CHECK( graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( scheduler.pumpCPU( 1 ) == 1 );
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.eState == TaskGraphExecFailed );
	SIR_GRAPH_CHECK( summary.nFailed == 1 && summary.nCancelled == 1 );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testGraphInputValidationAndInspection( void )
{
	SIRMemoryManager memory;
	SIRTaskGraph graph;
	const SIRTaskGraphPass pass = { graphFail, nullptr, TaskPriorityNormal, TaskExecCpu };
	const SIRTaskGraphAccess access = { { 1, 0 }, 0, 16, TaskGraphRead };
	uint32_t nPass = UINT32_MAX;
	SIRTaskGraphEdge edge = {};
	uint32_t nTopological = UINT32_MAX;
	SIR_GRAPH_CHECK( !graph.reset() );
	SIR_GRAPH_CHECK( !graph.addPass( pass, &access, 1, &nPass ) );
	SIR_GRAPH_CHECK( !graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphInvalid );
	SIR_GRAPH_CHECK( !graph.getEdge( 0, &edge ) );
	SIR_GRAPH_CHECK( !graph.getTopologicalPass( 0, &nTopological ) );
	SIR_GRAPH_CHECK( !graph.submit( nullptr ) );
	SIR_GRAPH_CHECK( !graph.getSubmittedHandle( 0, nullptr ) );
	SIR_GRAPH_CHECK( !graph.queryExecution( nullptr ) );
	SIR_GRAPH_CHECK( !graph.cancelExecution() );
	SIR_GRAPH_CHECK( !graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( !graph.init( nullptr, { 2, 2, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, 2, 4 } ) );
	sirGraphMakeMemory( &memory );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 0, 2, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, 0, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, 2, 0 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { UINT32_MAX, 2, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, UINT32_MAX, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, 2, UINT32_MAX } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, UINT32_MAX / 2 + 1, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, UINT32_MAX / 2, 4 } ) );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 100000, 100000, 100000 } ) );
	SIR_GRAPH_CHECK( graph.init( &memory, { 2, 2, 1 } ) );
	SIR_GRAPH_CHECK( graph.getEdgeCount() == 0 );
	SIR_GRAPH_CHECK( !graph.init( &memory, { 2, 2, 1 } ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphInvalid );
	SIR_GRAPH_CHECK( !graph.addPass( pass, nullptr, 1, &nPass ) );
	SIR_GRAPH_CHECK( !graph.addPass( pass, &access, 1, nullptr ) );
	SIRTaskGraphPass invalidPass = pass;
	invalidPass.pFunction = nullptr;
	SIR_GRAPH_CHECK( !graph.addPass( invalidPass, &access, 1, &nPass ) );
	invalidPass = pass;
	invalidPass.eExecutor = TaskExecCount;
	SIR_GRAPH_CHECK( !graph.addPass( invalidPass, &access, 1, &nPass ) );
	invalidPass = pass;
	invalidPass.ePriority = ( sirTaskPriority_t )255;
	SIR_GRAPH_CHECK( !graph.addPass( invalidPass, &access, 1, &nPass ) );
	SIR_GRAPH_CHECK( !graph.addPass( pass, &access, 3, &nPass ) );
	SIRTaskGraphAccess invalidAccess = access;
	invalidAccess.keyResource = { 0, 0 };
	SIR_GRAPH_CHECK( !graph.addPass( pass, &invalidAccess, 1, &nPass ) );
	invalidAccess = access;
	invalidAccess.nBytes = 0;
	SIR_GRAPH_CHECK( !graph.addPass( pass, &invalidAccess, 1, &nPass ) );
	invalidAccess = access;
	invalidAccess.nOffset = UINT64_MAX - 1;
	invalidAccess.nBytes = 3;
	SIR_GRAPH_CHECK( !graph.addPass( pass, &invalidAccess, 1, &nPass ) );
	invalidAccess = access;
	invalidAccess.eMode = ( sirTaskGraphAccessMode_t )255;
	SIR_GRAPH_CHECK( !graph.addPass( pass, &invalidAccess, 1, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( pass, &access, 1, &nPass ) && nPass == 0 );
	SIR_GRAPH_CHECK( graph.addPass( pass, &access, 1, &nPass ) && nPass == 1 );
	SIR_GRAPH_CHECK( !graph.addPass( pass, &access, 1, &nPass ) );
	SIR_GRAPH_CHECK( !graph.addDependency( 0, 0 ) );
	SIR_GRAPH_CHECK( !graph.addDependency( 2, 1 ) );
	SIR_GRAPH_CHECK( !graph.addDependency( 0, 2 ) );
	SIR_GRAPH_CHECK( graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( !graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.getEdgeCount() == 1 );
	SIR_GRAPH_CHECK( !graph.getEdge( 1, &edge ) );
	SIR_GRAPH_CHECK( !graph.getEdge( 0, nullptr ) );
	SIR_GRAPH_CHECK( graph.getEdge( 0, &edge ) );
	SIR_GRAPH_CHECK( !graph.getTopologicalPass( 2, &nTopological ) );
	SIR_GRAPH_CHECK( !graph.getTopologicalPass( 0, nullptr ) );
	SIR_GRAPH_CHECK( graph.getTopologicalPass( 0, &nTopological ) );
	SIR_GRAPH_CHECK( !graph.submit( nullptr ) );
	SIRTaskScheduler scheduler;
	SIR_GRAPH_CHECK( scheduler.init( &memory, { 4, 0, 4 } ) );
	SIRTaskHandle submitted = {};
	SIR_GRAPH_CHECK( !graph.getSubmittedHandle( 0, &submitted ) );
	SIR_GRAPH_CHECK( graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( !graph.submit( &scheduler ) );
	SIR_GRAPH_CHECK( !graph.getSubmittedHandle( 2, &submitted ) );
	SIR_GRAPH_CHECK( !graph.getSubmittedHandle( 0, nullptr ) );
	SIR_GRAPH_CHECK( graph.getSubmittedHandle( 0, &submitted ) );
	SIR_GRAPH_CHECK( graph.cancelExecution() );
	SIRTaskGraphExecutionSummary summary = {};
	SIR_GRAPH_CHECK( graph.queryExecution( &summary ) );
	SIR_GRAPH_CHECK( summary.nCancelled == 2 );
	SIR_GRAPH_CHECK( graph.releaseSubmitted() );
	SIR_GRAPH_CHECK( !graph.getSubmittedHandle( 0, &submitted ) );
	SIR_GRAPH_CHECK( graph.reset() );
	SIR_GRAPH_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testBucketCollisionAndInteriorFrontierPruning( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	const SIRTaskGraphPass pass = { graphFail, nullptr, TaskPriorityNormal, TaskExecCpu };
	uint32_t nIndex = 0;
	{
		SIRTaskGraph collision;
		SIR_GRAPH_CHECK( collision.init( &memory, { 3, 3, 3 } ) );
		const SIRTaskGraphAccess first = { { 4, 0 }, 0, 8, TaskGraphRead };
		const SIRTaskGraphAccess second = { { 5, 0 }, 0, 8, TaskGraphRead };
		const SIRTaskGraphAccess third = { { 4, 13 }, 0, 8, TaskGraphRead };
		SIR_GRAPH_CHECK( collision.addPass( pass, &first, 1, &nIndex ) );
		SIR_GRAPH_CHECK( collision.addPass( pass, &second, 1, &nIndex ) );
		SIR_GRAPH_CHECK( collision.addPass( pass, &third, 1, &nIndex ) );
		SIR_GRAPH_CHECK( collision.compile() == TaskGraphOk );
		SIR_GRAPH_CHECK( collision.getEdgeCount() == 0 );
	}
	{
		SIRTaskGraph frontier;
		SIR_GRAPH_CHECK( frontier.init( &memory, { 4, 4, 8 } ) );
		const SIRTaskGraphAccess ranges[4] = { { { 8, 0 }, 0, 8, TaskGraphRead },
		                                         { { 8, 0 }, 8, 8, TaskGraphRead },
		                                         { { 8, 0 }, 16, 8, TaskGraphRead },
		                                         { { 8, 0 }, 8, 8, TaskGraphWrite } };
		for ( uint32_t i = 0; i < 4; ++i ) {
			SIR_GRAPH_CHECK( frontier.addPass( pass, ranges + i, 1, &nIndex ) );
		}
		SIR_GRAPH_CHECK( frontier.compile() == TaskGraphOk );
		SIR_GRAPH_CHECK( graphHasEdge( frontier, 1, 3 ) );
		SIR_GRAPH_CHECK( !graphHasEdge( frontier, 0, 3 ) );
		SIR_GRAPH_CHECK( !graphHasEdge( frontier, 2, 3 ) );
	}
	memory.shutdown();
}

static void testExplicitDuplicateEdges( void )
{
	SIRMemoryManager memory;
	sirGraphMakeMemory( &memory );
	SIRTaskGraph graph;
	SIR_GRAPH_CHECK( graph.init( &memory, { 2, 1, 4 } ) );
	const SIRTaskGraphPass pass = { graphFail, nullptr, TaskPriorityNormal, TaskExecCpu };
	uint32_t nPass = 0;
	SIR_GRAPH_CHECK( graph.addPass( pass, nullptr, 0, &nPass ) );
	SIR_GRAPH_CHECK( graph.addPass( pass, nullptr, 0, &nPass ) );
	SIR_GRAPH_CHECK( graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( graph.addDependency( 0, 1 ) );
	SIR_GRAPH_CHECK( graph.compile() == TaskGraphOk );
	SIR_GRAPH_CHECK( graph.getEdgeCount() == 1 );
	SIR_GRAPH_CHECK( graph.reset() );
	memory.shutdown();
}

int main( void )
{
	testAccessHazards();
	testWriteFrontierAndCapacity();
	testCyclesAndEdgeLimit();
	testAtomicAdmissionAndExecution();
	testFailurePropagationAndBatchValidation();
	testRandomizedRangeHazards();
	testParallelGraphDispatch();
	testGraphExecutionSummaryAndProviderLifetime();
	testGraphExecutionCancellationAndFailures();
	testGraphInputValidationAndInspection();
	testBucketCollisionAndInteriorFrontierPruning();
	testExplicitDuplicateEdges();
	return 0;
}
