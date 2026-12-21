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
#include <Core/Scheduling/SIRPublishedState.h>
#include <Core/Scheduling/SIRSubsystemCommandQueue.h>
#include <Core/Scheduling/SIRTimelineCoordinator.h>
#include <Core/Scheduling/SIRSimulationSchedule.h>
#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdlib>

#define SIR_FRAME_CHECK( bCondition )                                                                  \
	do {                                                                                               \
		if ( !( bCondition ) ) {                                                                       \
			fprintf( stderr, "frame foundation failed %s:%d: %s\n", __FILE__, __LINE__, #bCondition ); \
			abort();                                                                                   \
		}                                                                                              \
	} while ( 0 )

struct SIRTestSnapshot
{
	uint64_t nTick;
	uint64_t nMirror;
};

static void testTimeline( void )
{
	SIRTimelineCoordinator timeline;
	SIR_FRAME_CHECK( !timeline.init( { 0, 2, 2 } ) );
	SIR_FRAME_CHECK( timeline.init( { 10000000, 2, 2 } ) );
	SIR_FRAME_CHECK( !timeline.init( { 10000000, 2, 2 } ) );
	SIR_FRAME_CHECK( timeline.beginFrame( 100, 25000000 ) );
	SIR_FRAME_CHECK( !timeline.beginFrame( 101, 0 ) );
	SIR_FRAME_CHECK( timeline.canAdvanceFixed() );
	SIR_FRAME_CHECK( timeline.completeFixedStep() );
	SIR_FRAME_CHECK( timeline.completeFixedStep() );
	SIR_FRAME_CHECK( !timeline.canAdvanceFixed() );
	SIR_FRAME_CHECK( timeline.publishFrame() );
	SIR_FRAME_CHECK( timeline.getFrame() == 1 && timeline.getSimulationTick() == 2 );
	SIRTimelineSnapshot snapshot = {};
	SIR_FRAME_CHECK( timeline.getSnapshot( &snapshot ) && snapshot.nDroppedTimeNs == 5000000 );
	SIR_FRAME_CHECK( snapshot.nPublicationRevision == 1 && snapshot.fInterpolationAlpha == 0.0 );
	SIR_FRAME_CHECK( timeline.beginFrame( 200, 10000000 ) );
	SIR_FRAME_CHECK( timeline.publishFrame() );
	SIR_FRAME_CHECK( !timeline.beginFrame( 300, 10000000 ) );
	SIR_FRAME_CHECK( !timeline.acknowledgePresentedFrame( 3 ) );
	SIR_FRAME_CHECK( timeline.acknowledgePresentedFrame( 1 ) );
	SIR_FRAME_CHECK( timeline.beginFrame( 300, 10000000 ) );
	timeline.cancelFrame();
	SIR_FRAME_CHECK( !timeline.isFrameOpen() );
	SIR_FRAME_CHECK( timeline.getFrame() == 2 );
	SIR_FRAME_CHECK( timeline.getSnapshot( &snapshot ) && snapshot.nFrameTimeNs == 200 && snapshot.nDroppedTimeNs == 5000000 );
}

static void testCommandQueues( void )
{
	SIRSubsystemCommandQueue<uint32_t, 4> queue;
	SIR_FRAME_CHECK( queue.tryEnqueue( 10, 10, 100 ) );
	SIR_FRAME_CHECK( queue.tryEnqueue( 11, 1, 101 ) );
	SIR_FRAME_CHECK( queue.tryEnqueue( 12, 3, 102 ) );
	SIR_FRAME_CHECK( queue.tryEnqueue( 13, 2, 103 ) );
	SIR_FRAME_CHECK( !queue.tryEnqueue( 14, 1, 104 ) );

	SIRSubsystemCommand<uint32_t> results[2] = {};
	SIR_FRAME_CHECK( queue.drainReady( 2, results, 2 ) == 2 );
	SIR_FRAME_CHECK( results[0].value == 11 && results[1].value == 13 );
	SIR_FRAME_CHECK( results[0].nSequence == 2 && results[1].nSequence == 4 );
	SIR_FRAME_CHECK( queue.getPendingCount() == 2 );
	SIR_FRAME_CHECK( queue.drainReady( 3, results, 2 ) == 1 && results[0].value == 12 );
	SIR_FRAME_CHECK( queue.drainReady( 9, results, 2 ) == 0 );
	SIR_FRAME_CHECK( queue.drainReady( 10, results, 2 ) == 1 && results[0].value == 10 );
	SIR_FRAME_CHECK( queue.getPendingCount() == 0 );
}

struct SIRQueueProducerContext
{
	SIRSubsystemCommandQueue<uint32_t, 64> *pQueue;
	std::atomic<uint32_t> *pFinished;
	uint32_t nStart;
};

static void queueProducerEntry( void *pContext )
{
	SIRQueueProducerContext *pProducer = (SIRQueueProducerContext *)pContext;
	for ( uint32_t iCommand = 0; iCommand < 200; ++iCommand ) {
		while ( !pProducer->pQueue->tryEnqueue( pProducer->nStart + iCommand, 0, iCommand ) ) {
			std::this_thread::yield();
		}
	}
	pProducer->pFinished->fetch_add( 1, std::memory_order_release );
}

static void testConcurrentCommands( void )
{
	SIRSubsystemCommandQueue<uint32_t, 64> queue;
	std::atomic<uint32_t> nFinished( 0 );
	SIRQueueProducerContext producers[] = { { &queue, &nFinished, 0 }, { &queue, &nFinished, 200 } };
	SIRThread threads[2];
	for ( uint32_t iThread = 0; iThread < 2; ++iThread ) {
		SIR_FRAME_CHECK( threads[iThread].start( queueProducerEntry, &producers[iThread] ) );
	}
	bool szSeen[400] = {};
	uint64_t nLastSequence = 0;
	uint32_t nTotal = 0;
	for ( uint32_t nAttempt = 0; nAttempt < 100000 && nTotal < 400; ++nAttempt ) {
		SIRSubsystemCommand<uint32_t> results[32] = {};
		const uint32_t nDrained = queue.drainReady( 0, results, 32 );
		for ( uint32_t iResult = 0; iResult < nDrained; ++iResult ) {
			SIR_FRAME_CHECK( results[iResult].value < 400 && !szSeen[results[iResult].value] );
			SIR_FRAME_CHECK( results[iResult].nSequence > nLastSequence );
			nLastSequence = results[iResult].nSequence;
			szSeen[results[iResult].value] = true;
			++nTotal;
		}
		if ( nDrained == 0 ) {
			std::this_thread::yield();
		}
	}
	for ( uint32_t iThread = 0; iThread < 2; ++iThread ) {
		SIR_FRAME_CHECK( threads[iThread].join() );
	}
	SIR_FRAME_CHECK( nFinished.load() == 2 && nTotal == 400 && queue.getPendingCount() == 0 );
}

struct SIRSnapshotReader
{
	SIRPublishedState<SIRTestSnapshot> *pState;
	std::atomic<bool> *pStop;
	std::atomic<uint32_t> *pErrors;
};

static void snapshotReadEntry( void *pContext )
{
	SIRSnapshotReader *pReader = (SIRSnapshotReader *)pContext;
	while ( !pReader->pStop->load( std::memory_order_acquire ) ) {
		SIRStateReadLease<SIRTestSnapshot, 3> lease;
		if ( !lease.acquire( *pReader->pState ) ) {
			std::this_thread::yield();
			continue;
		}
		const SIRTestSnapshot *pValue = lease.get();
		if ( pValue == nullptr || pValue->nMirror != pValue->nTick * 3 ) {
			pReader->pErrors->fetch_add( 1, std::memory_order_relaxed );
		}
		lease.release();
	}
}

static void testSnapshots( void )
{
	SIRPublishedState<SIRTestSnapshot> state;
	SIRPublishedState<SIRTestSnapshot, 4> larger;
	SIRTestSnapshot *pLarger = nullptr;
	SIR_FRAME_CHECK( larger.beginWrite( &pLarger ) );
	pLarger->nTick = 42;
	pLarger->nMirror = 126;
	SIR_FRAME_CHECK( larger.commitWrite() );
	SIRStateReadLease<SIRTestSnapshot, 4> largerReader;
	SIR_FRAME_CHECK( largerReader.acquire( larger ) && largerReader.get()->nTick == 42 );
	largerReader.release();
	SIRStateReadLease<SIRTestSnapshot, 3> first;
	SIR_FRAME_CHECK( !first.acquire( state ) );
	SIRTestSnapshot *pWritable = nullptr;
	SIR_FRAME_CHECK( state.beginWrite( &pWritable ) && pWritable != nullptr );
	pWritable->nTick = 1;
	pWritable->nMirror = 3;
	SIR_FRAME_CHECK( state.commitWrite() && first.acquire( state ) );
	SIR_FRAME_CHECK( first.getRevision() == 1 && first.get()->nTick == 1 );

	SIRStateReadLease<SIRTestSnapshot, 3> second;
	SIR_FRAME_CHECK( state.beginWrite( &pWritable ) );
	pWritable->nTick = 2;
	pWritable->nMirror = 6;
	SIR_FRAME_CHECK( state.commitWrite() && second.acquire( state ) );
	SIR_FRAME_CHECK( first.get()->nTick == 1 && second.get()->nTick == 2 );
	SIR_FRAME_CHECK( state.beginWrite( &pWritable ) );
	pWritable->nTick = 3;
	pWritable->nMirror = 9;
	SIR_FRAME_CHECK( state.commitWrite() );
	SIR_FRAME_CHECK( !state.beginWrite( &pWritable ) );
	SIR_FRAME_CHECK( first.get()->nTick == 1 && second.get()->nTick == 2 );
	first.release();
	SIR_FRAME_CHECK( state.beginWrite( &pWritable ) );
	state.cancelWrite();
	SIR_FRAME_CHECK( state.beginWrite( &pWritable ) );
	pWritable->nTick = 4;
	pWritable->nMirror = 12;
	SIR_FRAME_CHECK( state.commitWrite() );
	SIR_FRAME_CHECK( second.get()->nTick == 2 );
	second.release();

	std::atomic<bool> bStop( false );
	std::atomic<uint32_t> nErrors( 0 );
	SIRSnapshotReader reader = { &state, &bStop, &nErrors };
	SIRThread threads[4];
	for ( uint32_t i = 0; i < 4; ++i ) {
		SIR_FRAME_CHECK( threads[i].start( snapshotReadEntry, &reader ) );
	}
	uint32_t nPublished = 4;
	for ( uint32_t nAttempt = 0; nAttempt < 30000 && nPublished < 2000; ++nAttempt ) {
		if ( !state.beginWrite( &pWritable ) ) {
			std::this_thread::yield();
			continue;
		}
		++nPublished;
		pWritable->nTick = nPublished;
		pWritable->nMirror = nPublished * 3;
		SIR_FRAME_CHECK( state.commitWrite() );
	}
	bStop.store( true, std::memory_order_release );
	for ( uint32_t i = 0; i < 4; ++i ) {
		SIR_FRAME_CHECK( threads[i].join() );
	}
	SIR_FRAME_CHECK( nErrors.load() == 0 && nPublished > 100 );
}

static void testConfiguredPublicationCapacity( void )
{
	SIRPublishedState<SIRTestSnapshot, 2> doubleState( 2 );
	SIRTestSnapshot *pWritable = nullptr;
	SIR_FRAME_CHECK( doubleState.beginWrite( &pWritable ) );
	pWritable->nTick = 1;
	pWritable->nMirror = 3;
	SIR_FRAME_CHECK( doubleState.commitWrite() );
	SIRStateReadLease<SIRTestSnapshot, 2> first;
	SIR_FRAME_CHECK( first.acquire( doubleState ) );
	SIR_FRAME_CHECK( doubleState.beginWrite( &pWritable ) );
	pWritable->nTick = 2;
	pWritable->nMirror = 6;
	SIR_FRAME_CHECK( doubleState.commitWrite() );
	SIRStateReadLease<SIRTestSnapshot, 2> second;
	SIR_FRAME_CHECK( second.acquire( doubleState ) );
	SIR_FRAME_CHECK( !doubleState.beginWrite( &pWritable ) );
	first.release();
	SIR_FRAME_CHECK( doubleState.beginWrite( &pWritable ) );
	doubleState.cancelWrite();
	second.release();

	SIRPublishedState<SIRTestSnapshot, 3> invalidLow( 1 );
	SIRPublishedState<SIRTestSnapshot, 3> invalidHigh( 4 );
	SIR_FRAME_CHECK( !invalidLow.beginWrite( &pWritable ) );
	SIR_FRAME_CHECK( !invalidHigh.beginWrite( &pWritable ) );
}

struct SIRDeferredProviderContext
{
	SIRTaskHandle handle;
	uint32_t nCalls;
};

static SIRTaskResult deferredPhysicsJob( void *pContext, SIRTaskHandle task ) noexcept
{
	SIRDeferredProviderContext *pProvider = (SIRDeferredProviderContext *)pContext;
	pProvider->handle = task;
	++pProvider->nCalls;
	return SIRTaskResult::TaskResultPending;
}

static SIRTaskResult failingCpuJob( void *, SIRTaskHandle ) noexcept
{
	return SIRTaskResult::TaskResultFailure;
}

static void testProviderPhases( void )
{
	SIRMemoryManager memory;
	const SIRMemoryConfig config = { 64ULL * 1024 * 1024, 32ULL * 1024 * 1024, 8ULL * 1024 * 1024, 64 };
	SIR_FRAME_CHECK( memory.init( config ) );
	SIRTaskScheduler scheduler;
	SIR_FRAME_CHECK( scheduler.init( &memory, { 8, 0, 8 } ) );
	SIR_FRAME_CHECK( scheduler.bindProviderOwner( SIRTaskExecutor::TaskExecPhysics ) );
	SIRSimulationSchedule schedule;
	SIR_FRAME_CHECK( schedule.init( &memory, &scheduler, { 4, 4, 8 } ) );

	SIRDeferredProviderContext provider = {};
	const SIRSimulationPassDesc job = { { deferredPhysicsJob, &provider, SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecPhysics }, nullptr, 0 };
	SIR_FRAME_CHECK( schedule.begin( &job, 1, nullptr, 0 ) );
	SIRTaskGraphExecutionSummary summary = {};
	SIR_FRAME_CHECK( schedule.poll( &summary ) && summary.eState == SIRTaskGraphExecutionState::TaskGraphExecPending );
	SIR_FRAME_CHECK( !schedule.finish() );
	SIR_FRAME_CHECK( scheduler.pumpProvider( SIRTaskExecutor::TaskExecPhysics, 1 ) == 1 );
	SIR_FRAME_CHECK( provider.nCalls == 1 && scheduler.getStats().nAwaitingProvider == 1 );
	SIR_FRAME_CHECK( schedule.poll( &summary ) && summary.eState == SIRTaskGraphExecutionState::TaskGraphExecPending );
	SIR_FRAME_CHECK( scheduler.completeProvider( provider.handle, SIRTaskResult::TaskResultSuccess ) );
	SIR_FRAME_CHECK( schedule.poll( &summary ) && summary.eState == SIRTaskGraphExecutionState::TaskGraphExecSucceeded );
	SIR_FRAME_CHECK( schedule.finish() );

	const SIRSimulationPassDesc failure = { { failingCpuJob, nullptr, SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecCpu }, nullptr, 0 };
	SIR_FRAME_CHECK( schedule.begin( &failure, 1, nullptr, 0 ) );
	SIR_FRAME_CHECK( schedule.pumpCPU( 1 ) == 1 );
	SIR_FRAME_CHECK( schedule.poll( &summary ) && summary.eState == SIRTaskGraphExecutionState::TaskGraphExecFailed );
	SIR_FRAME_CHECK( schedule.finish() );
	SIR_FRAME_CHECK( scheduler.getActiveCount() == 0 && scheduler.shutdown() );
	memory.shutdown();
}

struct SIRParallelPassState
{
	std::atomic<uint32_t> nEntered;
};

static SIRTaskResult parallelCpuPass( void *pContext, SIRTaskHandle ) noexcept
{
	SIRParallelPassState *pShared = (SIRParallelPassState *)pContext;
	pShared->nEntered.fetch_add( 1, std::memory_order_acq_rel );
	for ( uint32_t iAttempt = 0; iAttempt < 1000000; ++iAttempt ) {
		if ( pShared->nEntered.load( std::memory_order_acquire ) >= 2 ) {
			return SIRTaskResult::TaskResultSuccess;
		}
		std::this_thread::yield();
	}
	return SIRTaskResult::TaskResultFailure;
}

static void testIndependentParallelJobs( void )
{
	SIRMemoryManager memory;
	const SIRMemoryConfig config = { 64ULL * 1024 * 1024, 32ULL * 1024 * 1024, 8ULL * 1024 * 1024, 64 };
	SIR_FRAME_CHECK( memory.init( config ) );
	SIRTaskScheduler scheduler;
	SIR_FRAME_CHECK( scheduler.init( &memory, { 8, 2, 8 } ) );
	SIRSimulationSchedule schedule;
	SIR_FRAME_CHECK( schedule.init( &memory, &scheduler, { 4, 8, 8 } ) );
	SIRParallelPassState shared = {};
	const SIRTaskGraphAccess accesses[2] = {
		{ { 222, 2 }, 0, 16, SIRTaskGraphAccessMode::TaskGraphWrite },
		{ { 333, 3 }, 0, 16, SIRTaskGraphAccessMode::TaskGraphWrite }
	};
	const SIRSimulationPassDesc jobs[2] = {
		{ { parallelCpuPass, &shared, SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecCpu }, &accesses[0], 1 },
		{ { parallelCpuPass, &shared, SIRTaskPriority::TaskPriorityNormal, SIRTaskExecutor::TaskExecCpu }, &accesses[1], 1 }
	};
	SIR_FRAME_CHECK( schedule.begin( jobs, 2, nullptr, 0 ) );
	bool bComplete = false;
	for ( uint32_t iPoll = 0; iPoll < 100000; ++iPoll ) {
		SIRTaskGraphExecutionSummary summary = {};
		SIR_FRAME_CHECK( schedule.poll( &summary ) );
		if ( summary.eState == SIRTaskGraphExecutionState::TaskGraphExecSucceeded ) {
			bComplete = true;
			break;
		}
		SIR_FRAME_CHECK( summary.eState == SIRTaskGraphExecutionState::TaskGraphExecPending );
		std::this_thread::yield();
	}
	SIR_FRAME_CHECK( bComplete && shared.nEntered.load() == 2 );
	SIR_FRAME_CHECK( schedule.finish() && scheduler.shutdown() );
	memory.shutdown();
}

int main( void )
{
	testTimeline();
	testCommandQueues();
	testConcurrentCommands();
	testSnapshots();
	testConfiguredPublicationCapacity();
	testProviderPhases();
	testIndependentParallelJobs();
	puts( "SIRFrameSchedulingTests PASS" );
	return 0;
}
