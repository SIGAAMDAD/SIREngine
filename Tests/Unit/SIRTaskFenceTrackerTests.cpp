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

#include <Core/Jobs/SIRTaskFenceTracker.h>
#include <Core/Jobs/SIRTaskGraph.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>

#define SIR_FENCE_CHECK( condition )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "SIRFence test failed %s:%d: %s\n", __FILE__, __LINE__, #condition );                                            \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRFenceFinalizerContext
{
	uint32_t nCalls;
	uint32_t nReleased;
	bool bAllow;
};
static bool releaseFenceResource( void *pContext ) noexcept
{
	SIRFenceFinalizerContext *pInfo = ( SIRFenceFinalizerContext * )pContext;
	++pInfo->nCalls;
	if ( !pInfo->bAllow ) {
		return false;
	}
	++pInfo->nReleased;
	return true;
}

struct SIRFenceReentryContext
{
	SIRTaskFenceTracker *pTracker;
	uint32_t nDenied;
};
static bool rejectNestedAcknowledgement( void *pContext ) noexcept
{
	SIRFenceReentryContext *pReentry = ( SIRFenceReentryContext * )pContext;
	uint32_t nAcknowledged = UINT32_MAX;
	if ( !pReentry->pTracker->advanceCompleted( 99, TaskResultSuccess, &nAcknowledged ) && nAcknowledged == 0 &&
	     !pReentry->pTracker->hasCapacity() && !pReentry->pTracker->untrackLast( {} ) && !pReentry->pTracker->shutdown() &&
	     !pReentry->pTracker->track( {}, 999 ) ) {
		++pReentry->nDenied;
		return true;
	}
	return false;
}

static sirTaskResult_t deferredProvider( void *, SIRTaskHandle ) noexcept
{
	return TaskResultPending;
}

static sirTaskResult_t incrementCounter( void *pContext, SIRTaskHandle ) noexcept
{
	( ( std::atomic<uint32_t> * )pContext )->fetch_add( 1 );
	return TaskResultSuccess;
}

struct SIRFenceTrackedContext
{
	SIRTaskFenceTracker *pTracker;
	SIRFenceFinalizerContext *pFinalizer;
	uint64_t nFence;
	bool bUndo;
};
static sirTaskResult_t registerFenceInsideCallback( void *pContext, SIRTaskHandle task ) noexcept
{
	SIRFenceTrackedContext *pTask = ( SIRFenceTrackedContext * )pContext;
	if ( !pTask->pTracker->track( task, pTask->nFence, releaseFenceResource, pTask->pFinalizer ) ) {
		return TaskResultFailure;
	}
	if ( pTask->bUndo ) {
		SIR_FENCE_CHECK( pTask->pTracker->untrackLast( task ) );
		return TaskResultFailure;
	}
	return TaskResultPending;
}

static void initFenceMemory( SIRMemoryManager& memory )
{
	const SIRMemoryConfig config = { 64ULL * 1024 * 1024, 32ULL * 1024 * 1024, 8ULL * 1024 * 1024, 32 };
	SIR_FENCE_CHECK( memory.init( config ) );
}

static void testMonotonicFenceAndSafePoint( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 16, 0, 32 } ) );
	SIRTaskFenceTracker tracker;
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecRender, 3 ) );
	SIRTaskHandle tasks[3] = {};
	for ( uint32_t i = 0; i < 3; ++i ) {
		SIR_FENCE_CHECK( scheduler.submit( { deferredProvider, nullptr, TaskPriorityNormal, TaskExecRender }, &tasks[i] ) );
	}
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecRender, 3 ) == 3 );
	sirTaskState_t eState = TaskInvalid;
	sirTaskExecutor_t eExecutor = TaskExecCpu;
	SIR_FENCE_CHECK( scheduler.queryTask( tasks[0], &eState, &eExecutor ) );
	SIR_FENCE_CHECK( eState == TaskAwaitingProvider && eExecutor == TaskExecRender );
	SIRFenceFinalizerContext finalizer[3] = { { 0, 0, true }, { 0, 0, true }, { 0, 0, true } };
	SIR_FENCE_CHECK( tracker.track( tasks[0], 4, releaseFenceResource, &finalizer[0] ) );
	SIR_FENCE_CHECK( !tracker.track( tasks[0], 4 ) );
	SIR_FENCE_CHECK( tracker.track( tasks[1], 4, releaseFenceResource, &finalizer[1] ) );
	SIR_FENCE_CHECK( tracker.track( tasks[2], 7, releaseFenceResource, &finalizer[2] ) );
	SIR_FENCE_CHECK( !tracker.hasCapacity() );
	SIR_FENCE_CHECK( !tracker.track( tasks[2], 8 ) );
	SIR_FENCE_CHECK( !tracker.shutdown() );
	SIR_FENCE_CHECK( !scheduler.shutdown() );
	std::thread wrongThread( [&]() {
		uint32_t nDone = UINT32_MAX;
		SIR_FENCE_CHECK( !tracker.advanceCompleted( 7, TaskResultSuccess, &nDone ) );
		SIR_FENCE_CHECK( nDone == 0 );
		SIR_FENCE_CHECK( !tracker.track( tasks[0], 9 ) );
	} );
	wrongThread.join();
	uint32_t nDone = UINT32_MAX;
	SIR_FENCE_CHECK( tracker.advanceCompleted( 3, TaskResultSuccess, &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( tracker.advanceCompleted( 4, TaskResultSuccess, &nDone ) && nDone == 2 );
	SIR_FENCE_CHECK( finalizer[0].nReleased == 1 && finalizer[1].nReleased == 1 && finalizer[2].nReleased == 0 );
	SIR_FENCE_CHECK( scheduler.getState( tasks[0] ) == TaskCompleted );
	SIR_FENCE_CHECK( scheduler.getState( tasks[2] ) == TaskAwaitingProvider );
	SIR_FENCE_CHECK( !tracker.track( tasks[0], 4 ) );
	SIR_FENCE_CHECK( tracker.advanceCompleted( 7, TaskResultSuccess, &nDone ) && nDone == 1 );
	SIR_FENCE_CHECK( tracker.getPendingCount() == 0 );
	for ( uint32_t i = 0; i < 3; ++i ) {
		SIR_FENCE_CHECK( finalizer[i].nReleased == 1 );
		SIR_FENCE_CHECK( scheduler.releaseTask( tasks[i] ) );
	}
	SIR_FENCE_CHECK( tracker.shutdown() );
	SIR_FENCE_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testFinalizerRetryAndCancellation( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 8, 0, 16 } ) );
	SIRTaskFenceTracker tracker;
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecPhysics, 2 ) );
	SIRTaskHandle parent = {};
	SIR_FENCE_CHECK( scheduler.submit( { deferredProvider, nullptr, TaskPriorityNormal, TaskExecPhysics }, &parent ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecPhysics, 1 ) == 1 );
	std::atomic<uint32_t> nCalls( 0 );
	SIRTaskHandle child = {};
	SIR_FENCE_CHECK(
	    scheduler.submitAfter( { incrementCounter, &nCalls, TaskPriorityNormal, TaskExecCpu }, &parent, 1, &child ) );
	SIRFenceFinalizerContext finalizer = { 0, 0, false };
	SIR_FENCE_CHECK( tracker.track( parent, 11, releaseFenceResource, &finalizer ) );
	SIR_FENCE_CHECK( scheduler.cancel( parent ) );
	uint32_t nDone = UINT32_MAX;
	SIR_FENCE_CHECK( !tracker.advanceCompleted( 11, TaskResultSuccess, &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( tracker.getPendingCount() == 1 && finalizer.nCalls == 1 );
	SIR_FENCE_CHECK( scheduler.getState( parent ) == TaskAwaitingProvider );
	SIR_FENCE_CHECK( scheduler.getState( child ) == TaskBlocked );
	finalizer.bAllow = true;
	SIR_FENCE_CHECK( tracker.advanceCompleted( 11, TaskResultSuccess, &nDone ) && nDone == 1 );
	SIR_FENCE_CHECK( finalizer.nCalls == 2 && finalizer.nReleased == 1 );
	SIR_FENCE_CHECK( scheduler.getState( parent ) == TaskCancelled );
	SIR_FENCE_CHECK( scheduler.getState( child ) == TaskCancelled && nCalls.load() == 0 );
	SIR_FENCE_CHECK( scheduler.releaseTask( child ) && scheduler.releaseTask( parent ) );

	SIRTaskHandle failed = {};
	SIR_FENCE_CHECK( scheduler.submit( { deferredProvider, nullptr, TaskPriorityNormal, TaskExecPhysics }, &failed ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecPhysics, 1 ) == 1 );
	SIRFenceReentryContext reentry = { &tracker, 0 };
	SIR_FENCE_CHECK( tracker.track( failed, 15, rejectNestedAcknowledgement, &reentry ) );
	SIR_FENCE_CHECK( tracker.failQuiesced( &nDone ) && nDone == 1 );
	SIR_FENCE_CHECK( reentry.nDenied == 1 );
	SIR_FENCE_CHECK( tracker.failQuiesced( &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( scheduler.getState( failed ) == TaskFailed );
	SIR_FENCE_CHECK( scheduler.releaseTask( failed ) );
	SIR_FENCE_CHECK( tracker.shutdown() && scheduler.shutdown() );
	memory.shutdown();
}

static void testAdmissionAndRollback( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 8, 0, 16 } ) );
	SIRTaskFenceTracker tracker;
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecAudio, 1 ) );
	SIRFenceFinalizerContext f = { 0, 0, true };
	SIRFenceTrackedContext firstContext = { &tracker, &f, 3, false };
	SIRFenceTrackedContext secondContext = { &tracker, &f, 4, false };
	SIRTaskHandle first = {};
	SIRTaskHandle second = {};
	SIR_FENCE_CHECK(
	    scheduler.submit( { registerFenceInsideCallback, &firstContext, TaskPriorityNormal, TaskExecAudio }, &first ) );
	SIR_FENCE_CHECK(
	    scheduler.submit( { registerFenceInsideCallback, &secondContext, TaskPriorityNormal, TaskExecAudio }, &second ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecAudio, 2 ) == 2 );
	SIR_FENCE_CHECK( scheduler.getState( first ) == TaskAwaitingProvider );
	SIR_FENCE_CHECK( scheduler.getState( second ) == TaskFailed );
	SIR_FENCE_CHECK( !tracker.track( second, 4 ) );
	SIR_FENCE_CHECK( tracker.getPendingCount() == 1 );
	uint32_t nDone = UINT32_MAX;
	SIR_FENCE_CHECK( tracker.advanceCompleted( 3, TaskResultSuccess, &nDone ) && nDone == 1 );
	SIR_FENCE_CHECK( scheduler.releaseTask( first ) && scheduler.releaseTask( second ) );

	SIRFenceTrackedContext rollback = { &tracker, &f, 8, true };
	SIRTaskHandle undone = {};
	SIR_FENCE_CHECK(
	    scheduler.submit( { registerFenceInsideCallback, &rollback, TaskPriorityNormal, TaskExecAudio }, &undone ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecAudio, 1 ) == 1 );
	SIR_FENCE_CHECK( scheduler.getState( undone ) == TaskFailed );
	SIR_FENCE_CHECK( tracker.getPendingCount() == 0 );
	SIR_FENCE_CHECK( scheduler.releaseTask( undone ) );
	SIR_FENCE_CHECK( tracker.shutdown() && scheduler.shutdown() );
	memory.shutdown();
}

static void testGraphIntegration( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 12, 0, 24 } ) );
	SIRTaskFenceTracker tracker;
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecRender, 3 ) );
	SIRTaskGraph graph;
	SIR_FENCE_CHECK( graph.init( &memory, { 4, 4, 8 } ) );
	std::atomic<uint32_t> nCalls( 0 );
	SIRFenceFinalizerContext finalizer = { 0, 0, true };
	SIRFenceTrackedContext context = { &tracker, &finalizer, 24, false };
	const SIRTaskGraphResourceKey keyResource = { 123, 456 };
	const SIRTaskGraphAccess write = { keyResource, 0, 64, TaskGraphWrite };
	const SIRTaskGraphAccess read = { keyResource, 0, 64, TaskGraphRead };
	uint32_t iPass = UINT32_MAX;
	SIR_FENCE_CHECK(
	    graph.addPass( { registerFenceInsideCallback, &context, TaskPriorityNormal, TaskExecRender }, &write, 1, &iPass ) );
	SIR_FENCE_CHECK( graph.addPass( { incrementCounter, &nCalls, TaskPriorityNormal, TaskExecCpu }, &read, 1, &iPass ) );
	SIR_FENCE_CHECK( graph.compile() == TaskGraphOk );
	SIR_FENCE_CHECK( graph.submit( &scheduler ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 1 );
	SIR_FENCE_CHECK( scheduler.pumpCPU( 1 ) == 0 );
	SIRTaskGraphExecutionSummary summary = {};
	SIR_FENCE_CHECK( graph.queryExecution( &summary ) && summary.eState == TaskGraphExecPending );
	uint32_t nDone = 0;
	SIR_FENCE_CHECK( tracker.advanceCompleted( 24, TaskResultSuccess, &nDone ) && nDone == 1 );
	SIR_FENCE_CHECK( scheduler.pumpCPU( 1 ) == 1 );
	SIR_FENCE_CHECK( finalizer.nReleased == 1 && nCalls.load() == 1 );
	SIR_FENCE_CHECK( graph.queryExecution( &summary ) && summary.eState == TaskGraphExecSucceeded );
	SIR_FENCE_CHECK( graph.releaseSubmitted() );
	SIR_FENCE_CHECK( tracker.shutdown() && scheduler.shutdown() );
	memory.shutdown();
}

static sirTaskResult_t completedProvider( void *, SIRTaskHandle ) noexcept
{
	return TaskResultSuccess;
}

static void testRejectedInitializationAndThreadAffinity( void )
{
	SIRMemoryManager memory;
	SIRTaskScheduler scheduler;
	SIRTaskFenceTracker tracker;
	uint32_t nDone = UINT32_MAX;
	SIR_FENCE_CHECK( !tracker.hasCapacity() && tracker.getPendingCount() == 0 );
	SIR_FENCE_CHECK( !tracker.shutdown() );
	SIR_FENCE_CHECK( !tracker.untrackLast( {} ) );
	SIR_FENCE_CHECK( !tracker.advanceCompleted( 0, TaskResultSuccess, nullptr ) );
	SIR_FENCE_CHECK( !tracker.advanceCompleted( 0, TaskResultSuccess, &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( !tracker.init( nullptr, &scheduler, TaskExecRender, 1 ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecRender, 1 ) );
	initFenceMemory( memory );
	SIR_FENCE_CHECK( scheduler.init( &memory, { 8, 0, 16 } ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, nullptr, TaskExecRender, 1 ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecRender, 0 ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecCpu, 1 ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecCount, 1 ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecRender, UINT32_MAX ) );
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecRender, 2 ) );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecRender, 2 ) );
	std::thread wrongThread( [&]() {
		uint32_t nWrongDone = UINT32_MAX;
		SIR_FENCE_CHECK( !tracker.shutdown() );
		SIR_FENCE_CHECK( !tracker.hasCapacity() );
		SIR_FENCE_CHECK( tracker.getPendingCount() == 0 );
		SIR_FENCE_CHECK( !tracker.untrackLast( {} ) );
		SIR_FENCE_CHECK( !tracker.track( {}, 1 ) );
		SIR_FENCE_CHECK( !tracker.advanceCompleted( 1, TaskResultFailure, &nWrongDone ) && nWrongDone == 0 );
		SIRTaskFenceTracker wrongOwner;
		SIR_FENCE_CHECK( !wrongOwner.init( &memory, &scheduler, TaskExecRender, 1 ) );
	} );
	wrongThread.join();
	SIR_FENCE_CHECK( tracker.shutdown() );
	SIR_FENCE_CHECK( !tracker.init( &memory, &scheduler, TaskExecRender, 2 ) );
	SIR_FENCE_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testRejectedTasksAndFenceOrder( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 8, 0, 16 } ) );
	SIRTaskFenceTracker tracker;
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecRender, 3 ) );
	SIRTaskHandle ready = {};
	SIRTaskHandle completed = {};
	SIRTaskHandle wrongExecutor = {};
	SIRTaskHandle deferred = {};
	SIR_FENCE_CHECK( scheduler.submit( { deferredProvider, nullptr, TaskPriorityNormal, TaskExecRender }, &ready ) );
	SIR_FENCE_CHECK( !tracker.track( ready, 5 ) );
	SIR_FENCE_CHECK( scheduler.submit( { completedProvider, nullptr, TaskPriorityNormal, TaskExecRender }, &completed ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecRender, 2 ) == 2 );
	SIR_FENCE_CHECK( !tracker.track( completed, 5 ) );
	SIR_FENCE_CHECK( scheduler.submit( { deferredProvider, nullptr, TaskPriorityNormal, TaskExecCpu }, &wrongExecutor ) );
	SIR_FENCE_CHECK( !tracker.track( wrongExecutor, 5 ) );
	SIR_FENCE_CHECK( !tracker.track( { UINT32_MAX, 0 }, 5 ) );
	SIR_FENCE_CHECK( !tracker.untrackLast( ready ) );
	SIR_FENCE_CHECK( tracker.track( ready, 9 ) );
	const SIRTaskHandle wrongGeneration = { ready.nSlot, ready.nGeneration + 1 };
	SIR_FENCE_CHECK( !tracker.untrackLast( wrongGeneration ) );
	SIR_FENCE_CHECK( !tracker.track( ready, 8 ) );
	SIR_FENCE_CHECK( !tracker.track( ready, 9 ) );
	SIR_FENCE_CHECK( !tracker.untrackLast( ready ) );
	SIR_FENCE_CHECK( !tracker.untrackLast( completed ) );
	SIR_FENCE_CHECK( scheduler.submit( { deferredProvider, nullptr, TaskPriorityNormal, TaskExecRender }, &deferred ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 1 );
	SIR_FENCE_CHECK( tracker.track( deferred, 9 ) );
	uint32_t nDone = UINT32_MAX;
	SIR_FENCE_CHECK( !tracker.advanceCompleted( 9, TaskResultPending, &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( tracker.advanceCompleted( 4, TaskResultSuccess, &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( !tracker.advanceCompleted( 3, TaskResultSuccess, &nDone ) && nDone == 0 );
	SIR_FENCE_CHECK( tracker.advanceCompleted( 9, TaskResultSuccess, &nDone ) && nDone == 2 );
	SIR_FENCE_CHECK( !tracker.track( ready, 9 ) );
	SIR_FENCE_CHECK( scheduler.pumpCPU( 1 ) == 1 );
	SIR_FENCE_CHECK( scheduler.releaseTask( ready ) );
	SIR_FENCE_CHECK( scheduler.releaseTask( completed ) );
	SIR_FENCE_CHECK( scheduler.releaseTask( wrongExecutor ) );
	SIR_FENCE_CHECK( scheduler.releaseTask( deferred ) );
	SIR_FENCE_CHECK( tracker.shutdown() && scheduler.shutdown() );
	memory.shutdown();
}

static void testRollbackWithEarlierPendingRecord( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 8, 0, 16 } ) );
	SIRTaskFenceTracker tracker;
	SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecRender, 2 ) );
	SIRFenceFinalizerContext finalizer = { 0, 0, true };
	SIRFenceTrackedContext firstContext = { &tracker, &finalizer, 10, false };
	SIRFenceTrackedContext rollbackContext = { &tracker, &finalizer, 11, true };
	SIRTaskHandle first = {};
	SIRTaskHandle undone = {};
	SIR_FENCE_CHECK(
	    scheduler.submit( { registerFenceInsideCallback, &firstContext, TaskPriorityNormal, TaskExecRender }, &first ) );
	SIR_FENCE_CHECK(
	    scheduler.submit( { registerFenceInsideCallback, &rollbackContext, TaskPriorityNormal, TaskExecRender }, &undone ) );
	SIR_FENCE_CHECK( scheduler.pumpProvider( TaskExecRender, 2 ) == 2 );
	SIR_FENCE_CHECK( scheduler.getState( first ) == TaskAwaitingProvider );
	SIR_FENCE_CHECK( scheduler.getState( undone ) == TaskFailed );
	SIR_FENCE_CHECK( tracker.getPendingCount() == 1 );
	uint32_t nDone = 0;
	SIR_FENCE_CHECK( tracker.advanceCompleted( 10, TaskResultSuccess, &nDone ) && nDone == 1 );
	SIR_FENCE_CHECK( scheduler.releaseTask( first ) && scheduler.releaseTask( undone ) );
	SIR_FENCE_CHECK( tracker.shutdown() && scheduler.shutdown() );
	memory.shutdown();
}

static void testDestructorShutsDownQuiescentTracker( void )
{
	SIRMemoryManager memory;
	initFenceMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_FENCE_CHECK( scheduler.init( &memory, { 4, 0, 4 } ) );
	{
		SIRTaskFenceTracker tracker;
		SIR_FENCE_CHECK( tracker.init( &memory, &scheduler, TaskExecRender, 1 ) );
		SIR_FENCE_CHECK( tracker.hasCapacity() );
		// Destruction without an explicit shutdown is valid for a quiescent tracker.
	}
	SIR_FENCE_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

int main( void )
{
	testMonotonicFenceAndSafePoint();
	testFinalizerRetryAndCancellation();
	testAdmissionAndRollback();
	testGraphIntegration();
	testRejectedInitializationAndThreadAffinity();
	testRejectedTasksAndFenceOrder();
	testRollbackWithEarlierPendingRecord();
	testDestructorShutsDownQuiescentTracker();
	return 0;
}
