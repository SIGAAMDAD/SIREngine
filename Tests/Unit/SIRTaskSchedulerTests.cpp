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

#include <Core/Jobs/SIRTaskScheduler.h>
#include <Core/Memory/SIRMemoryManager.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

// CTest must execute assertions in both Debug and Release configurations.
#define SIR_TEST_CHECK( expression )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "Task scheduler test failed: %s:%d: %s\n", __FILE__, __LINE__, #expression );                                 \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

static sirTaskResult_t countTask( void *pContext, SIRTaskHandle ) noexcept
{
	( ( std::atomic<uint32_t> * )pContext )->fetch_add( 1 );
	return TaskResultSuccess;
}

static sirTaskResult_t failTask( void *, SIRTaskHandle ) noexcept
{
	return TaskResultFailure;
}

struct SIRTestBlock
{
	std::atomic<bool> bStarted;
	std::atomic<bool> bRelease;
};
static sirTaskResult_t blockTask( void *pContext, SIRTaskHandle ) noexcept
{
	SIRTestBlock *pBlock = ( SIRTestBlock * )pContext;
	pBlock->bStarted.store( true );
	while ( !pBlock->bRelease.load() ) {
		std::this_thread::yield();
	}
	return TaskResultSuccess;
}

static void testScheduler( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 64, 1, 0 } ) );

	// Owner-affine tasks run only when the initialization thread pumps them.
	std::atomic<uint32_t> nCounter( 0 );
	SIRTaskHandle owner = {};
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCounter, TaskPriorityNormal, TaskExecMain }, &owner ) );
	std::thread wrongThread( [&]() { SIR_TEST_CHECK( scheduler.pumpMain( 1 ) == 0 ); } );
	wrongThread.join();
	SIR_TEST_CHECK( nCounter.load() == 0 );
	SIR_TEST_CHECK( scheduler.pumpMain( 1 ) == 1 );
	SIR_TEST_CHECK( scheduler.getState( owner ) == TaskCompleted );
	SIR_TEST_CHECK( scheduler.releaseTask( owner ) );
	SIR_TEST_CHECK( scheduler.getState( owner ) == TaskInvalid );

	// Occupy one worker, then cancel a queued task in constant-time slot lookup.
	SIRTestBlock block = {};
	SIRTaskHandle blocker = {};
	SIR_TEST_CHECK( scheduler.submit( { blockTask, &block, TaskPriorityNormal, TaskExecCpu }, &blocker ) );
	while ( !block.bStarted.load() ) {
		std::this_thread::yield();
	}
	SIRTaskHandle canceled = {};
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCounter, TaskPriorityBackground, TaskExecCpu }, &canceled ) );
	SIR_TEST_CHECK( scheduler.cancel( canceled ) );
	SIR_TEST_CHECK( scheduler.getState( canceled ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.releaseTask( canceled ) );
	block.bRelease.store( true );
	SIR_TEST_CHECK( scheduler.waitTask( blocker ) );
	SIR_TEST_CHECK( scheduler.releaseTask( blocker ) );
	SIR_TEST_CHECK( nCounter.load() == 1 );

	// Recycled slots reject stale generations, and callback failures are terminal.
	SIRTaskHandle failed = {};
	SIR_TEST_CHECK( scheduler.submit( { failTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &failed ) );
	SIR_TEST_CHECK( scheduler.getState( canceled ) == TaskInvalid );
	SIR_TEST_CHECK( scheduler.waitTask( failed ) );
	SIR_TEST_CHECK( scheduler.getState( failed ) == TaskFailed );
	SIR_TEST_CHECK( scheduler.releaseTask( failed ) );

	// Concurrent submissions use the same bounded metadata, without allocations.
	constexpr uint32_t N_PRODUCERS = 4;
	constexpr uint32_t TASKS_PER_PRODUCER = 12;
	SIRTaskHandle handles[N_PRODUCERS][TASKS_PER_PRODUCER] = {};
	std::thread producers[N_PRODUCERS];
	for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
		producers[iProducer] = std::thread( [&, iProducer]() {
			for ( uint32_t iTask = 0; iTask < TASKS_PER_PRODUCER; ++iTask ) {
				SIR_TEST_CHECK(
				    scheduler.submit( { countTask, &nCounter, TaskPriorityNormal, TaskExecCpu }, &handles[iProducer][iTask] ) );
			}
		} );
	}
	for ( uint32_t iProducer = 0; iProducer < N_PRODUCERS; ++iProducer ) {
		producers[iProducer].join();
		for ( uint32_t iTask = 0; iTask < TASKS_PER_PRODUCER; ++iTask ) {
			SIR_TEST_CHECK( scheduler.waitTask( handles[iProducer][iTask] ) );
			SIR_TEST_CHECK( scheduler.releaseTask( handles[iProducer][iTask] ) );
		}
	}
	SIR_TEST_CHECK( nCounter.load() == 1 + N_PRODUCERS * TASKS_PER_PRODUCER );
	SIR_TEST_CHECK( scheduler.getActiveCount() == 0 );
	SIR_TEST_CHECK( scheduler.shutdown() );
	SIR_TEST_CHECK( !scheduler.submit( { countTask, &nCounter, TaskPriorityNormal, TaskExecCpu }, &failed ) );
	memory.shutdown();
}

static void testCapacityAndShutdown( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 2, 1, 0 } ) );
	SIRTestBlock block = {};
	SIRTaskHandle first = {};
	SIRTaskHandle second = {};
	SIRTaskHandle denied = {};
	SIR_TEST_CHECK( scheduler.submit( { blockTask, &block, TaskPriorityNormal, TaskExecCpu }, &first ) );
	while ( !block.bStarted.load() ) {
		std::this_thread::yield();
	}
	SIR_TEST_CHECK( scheduler.submit( { failTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &second ) );
	SIR_TEST_CHECK( !scheduler.submit( { failTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &denied ) );
	SIR_TEST_CHECK( !scheduler.releaseTask( first ) );
	SIR_TEST_CHECK( scheduler.cancel( second ) );
	SIR_TEST_CHECK( scheduler.releaseTask( second ) );
	block.bRelease.store( true );
	SIR_TEST_CHECK( scheduler.waitTask( first ) );
	SIR_TEST_CHECK( scheduler.releaseTask( first ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

// Verifies immutable prerequisite registration, dependent activation, and
// that main-affine execution is explicit rather than run by pool workers.
static void testDependencyExecution( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 64, 2, 8 } ) );
	std::atomic<uint32_t> nCount( 0 );
	SIRTestBlock block = {};
	SIRTaskHandle root = {}, parallel = {}, join = {}, tail = {}, main = {};
	SIR_TEST_CHECK( scheduler.submit( { blockTask, &block, TaskPriorityNormal, TaskExecCpu }, &root ) );
	while ( !block.bStarted.load() ) {
		std::this_thread::yield();
	}
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &parallel ) );
	const SIRTaskHandle prerequisites[] = { root, parallel };
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, prerequisites, 2, &join ) );
	SIR_TEST_CHECK( scheduler.getState( join ) == TaskBlocked );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecMain }, &join, 1, &main ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &main, 1, &tail ) );
	SIR_TEST_CHECK( scheduler.getState( tail ) == TaskBlocked );
	SIR_TEST_CHECK( scheduler.waitTask( parallel ) );
	SIR_TEST_CHECK( nCount.load() == 1 );
	SIR_TEST_CHECK( scheduler.getState( join ) == TaskBlocked );
	block.bRelease.store( true );
	SIR_TEST_CHECK( scheduler.waitTask( join ) );
	SIR_TEST_CHECK( nCount.load() == 2 );
	SIR_TEST_CHECK( scheduler.getState( main ) == TaskQueued );
	SIR_TEST_CHECK( scheduler.getState( tail ) == TaskBlocked );
	SIR_TEST_CHECK( scheduler.pumpMain( 1 ) == 1 );
	SIR_TEST_CHECK( scheduler.waitTask( tail ) );
	SIR_TEST_CHECK( nCount.load() == 4 );
	SIR_TEST_CHECK( scheduler.releaseTask( root ) );
	SIR_TEST_CHECK( scheduler.releaseTask( parallel ) );
	SIR_TEST_CHECK( scheduler.releaseTask( join ) );
	SIR_TEST_CHECK( scheduler.releaseTask( main ) );
	SIR_TEST_CHECK( scheduler.releaseTask( tail ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testCancellationCascade( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 64, 1, 16 } ) );
	std::atomic<uint32_t> nCount( 0 );
	SIRTestBlock block = {};
	SIRTaskHandle root = {}, childA = {}, childB = {}, diamond = {}, leaf = {};
	SIR_TEST_CHECK( scheduler.submit( { blockTask, &block, TaskPriorityNormal, TaskExecCpu }, &root ) );
	while ( !block.bStarted.load() ) {
		std::this_thread::yield();
	}
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &root, 1, &childA ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &root, 1, &childB ) );
	const SIRTaskHandle parents[] = { childA, childB };
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, parents, 2, &diamond ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &diamond, 1, &leaf ) );
	SIR_TEST_CHECK( scheduler.cancel( childA ) );
	SIR_TEST_CHECK( scheduler.getState( childA ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.getState( diamond ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.getState( leaf ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.getState( childB ) == TaskBlocked );
	SIR_TEST_CHECK( scheduler.releaseTask( childA ) );
	SIR_TEST_CHECK( scheduler.releaseTask( diamond ) );
	SIR_TEST_CHECK( scheduler.releaseTask( leaf ) );
	block.bRelease.store( true );
	SIR_TEST_CHECK( scheduler.waitTask( childB ) );
	SIR_TEST_CHECK( scheduler.releaseTask( childB ) );
	SIR_TEST_CHECK( scheduler.releaseTask( root ) );
	SIR_TEST_CHECK( nCount.load() == 1 );
	SIR_TEST_CHECK( scheduler.getActiveCount() == 0 );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testFailedParentAndEdgeCapacity( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 32, 1, 2 } ) );
	std::atomic<uint32_t> nCount( 0 );
	SIRTestBlock block = {};
	SIRTaskHandle root = {}, one = {}, two = {}, rejected = {}, failed = {}, downstream = {};
	SIR_TEST_CHECK( scheduler.submit( { blockTask, &block, TaskPriorityNormal, TaskExecCpu }, &root ) );
	while ( !block.bStarted.load() ) {
		std::this_thread::yield();
	}
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &root, 1, &one ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &root, 1, &two ) );
	SIR_TEST_CHECK( !scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &root, 1, &rejected ) );
	SIR_TEST_CHECK( scheduler.getActiveCount() == 3 );
	const SIRTaskHandle duplicates[] = { one, one };
	SIR_TEST_CHECK(
	    !scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, duplicates, 2, &rejected ) );
	SIR_TEST_CHECK( scheduler.cancel( one ) );
	SIR_TEST_CHECK( scheduler.releaseTask( one ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &root, 1, &one ) );
	block.bRelease.store( true );
	SIR_TEST_CHECK( scheduler.waitTask( two ) );
	SIR_TEST_CHECK( scheduler.waitTask( one ) );
	SIR_TEST_CHECK( scheduler.releaseTask( root ) );
	SIR_TEST_CHECK( scheduler.releaseTask( one ) );
	SIR_TEST_CHECK( scheduler.releaseTask( two ) );
	SIR_TEST_CHECK( nCount.load() == 2 );
	SIR_TEST_CHECK( scheduler.submit( { failTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &failed ) );
	SIR_TEST_CHECK( scheduler.waitTask( failed ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &failed, 1, &downstream ) );
	SIR_TEST_CHECK( scheduler.getState( downstream ) == TaskCancelled );
	SIR_TEST_CHECK( !scheduler.cancel( downstream ) );
	SIR_TEST_CHECK( scheduler.releaseTask( downstream ) );
	SIR_TEST_CHECK( scheduler.releaseTask( failed ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testWorkerlessFallback( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 16, 0, 8 } ) );
	std::atomic<uint32_t> nCount( 0 );
	SIRTaskHandle first = {}, second = {}, third = {};
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &first ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecCpu }, &first, 1, &second ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecMain }, &second, 1, &third ) );
	SIR_TEST_CHECK( !scheduler.waitTask( first ) );
	SIR_TEST_CHECK( scheduler.pumpCPU( 8 ) == 2 );
	SIR_TEST_CHECK( nCount.load() == 2 );
	SIR_TEST_CHECK( scheduler.pumpMain( 8 ) == 1 );
	SIR_TEST_CHECK( nCount.load() == 3 );
	SIR_TEST_CHECK( scheduler.releaseTask( first ) );
	SIR_TEST_CHECK( scheduler.releaseTask( second ) );
	SIR_TEST_CHECK( scheduler.releaseTask( third ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testFailedParentPropagation( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 32, 1, 8 } ) );
	std::atomic<uint32_t> nExecuted( 0 );
	SIRTestBlock block = {};
	SIRTaskHandle blocker = {}, failure = {}, dependent = {}, grandchild = {};
	SIR_TEST_CHECK( scheduler.submit( { blockTask, &block, TaskPriorityNormal, TaskExecCpu }, &blocker ) );
	while ( !block.bStarted.load() ) {
		std::this_thread::yield();
	}
	SIR_TEST_CHECK( scheduler.submit( { failTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &failure ) );
	SIR_TEST_CHECK(
	    scheduler.submitAfter( { countTask, &nExecuted, TaskPriorityNormal, TaskExecCpu }, &failure, 1, &dependent ) );
	SIR_TEST_CHECK(
	    scheduler.submitAfter( { countTask, &nExecuted, TaskPriorityNormal, TaskExecMain }, &dependent, 1, &grandchild ) );
	SIR_TEST_CHECK( scheduler.getState( dependent ) == TaskBlocked );
	block.bRelease.store( true );
	SIR_TEST_CHECK( scheduler.waitTask( failure ) );
	SIR_TEST_CHECK( scheduler.getState( failure ) == TaskFailed );
	SIR_TEST_CHECK( scheduler.getState( dependent ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.getState( grandchild ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.pumpMain( 2 ) == 0 );
	SIR_TEST_CHECK( nExecuted.load() == 0 );
	SIR_TEST_CHECK( scheduler.releaseTask( blocker ) );
	SIR_TEST_CHECK( scheduler.releaseTask( failure ) );
	SIR_TEST_CHECK( scheduler.releaseTask( dependent ) );
	SIR_TEST_CHECK( scheduler.releaseTask( grandchild ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

// A callback performs nested submissions on one worker. The remaining
// workers can only execute the gated children by stealing from that worker.
struct SIRTestFanout
{
	SIRTaskScheduler *pScheduler;
	SIRTaskHandle *pHandles;
	uint32_t nCount;
	std::atomic<uint32_t> nStarted;
	std::atomic<bool> bReady;
	std::atomic<bool> bRelease;
};
static sirTaskResult_t gatedChildTask( void *pContext, SIRTaskHandle ) noexcept
{
	SIRTestFanout *pFanout = ( SIRTestFanout * )pContext;
	pFanout->nStarted.fetch_add( 1, std::memory_order_release );
	while ( !pFanout->bRelease.load( std::memory_order_acquire ) ) {
		std::this_thread::yield();
	}
	return TaskResultSuccess;
}

static sirTaskResult_t fanoutTask( void *pContext, SIRTaskHandle ) noexcept
{
	SIRTestFanout *pFanout = ( SIRTestFanout * )pContext;
	for ( uint32_t iTask = 0; iTask < pFanout->nCount; ++iTask ) {
		SIR_TEST_CHECK( pFanout->pScheduler->submit( { gatedChildTask, pFanout, TaskPriorityNormal, TaskExecCpu },
		                                             &pFanout->pHandles[iTask] ) );
	}
	pFanout->bReady.store( true, std::memory_order_release );
	return TaskResultSuccess;
}

static bool waitForAtLeast( std::atomic<uint32_t>& count, uint32_t nExpected )
{
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 5 );
	while ( count.load( std::memory_order_acquire ) < nExpected ) {
		if ( std::chrono::steady_clock::now() >= deadline ) {
			return false;
		}
		std::this_thread::yield();
	}
	return true;
}

static void testWorkerStealing( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 64, 4, 16 } ) );
	SIRTaskHandle children[24] = {};
	SIRTestFanout fanout = {};
	fanout.pScheduler = &scheduler;
	fanout.pHandles = children;
	fanout.nCount = 24;
	SIRTaskHandle parent = {};
	SIR_TEST_CHECK( scheduler.submit( { fanoutTask, &fanout, TaskPriorityNormal, TaskExecCpu }, &parent ) );
	SIR_TEST_CHECK( waitForAtLeast( fanout.nStarted, 2 ) );
	const SIRTaskSchedulerStats midway = scheduler.getStats();
	SIR_TEST_CHECK( midway.nStealSucceeded > 0 );
	fanout.bRelease.store( true, std::memory_order_release );
	SIR_TEST_CHECK( scheduler.waitTask( parent ) );
	for ( uint32_t iTask = 0; iTask < fanout.nCount; ++iTask ) {
		SIR_TEST_CHECK( scheduler.waitTask( children[iTask] ) );
		SIR_TEST_CHECK( scheduler.getState( children[iTask] ) == TaskCompleted );
		SIR_TEST_CHECK( scheduler.releaseTask( children[iTask] ) );
	}
	SIR_TEST_CHECK( scheduler.releaseTask( parent ) );
	const SIRTaskSchedulerStats stats = scheduler.getStats();
	SIR_TEST_CHECK( stats.nSubmitted == 25 );
	SIR_TEST_CHECK( stats.nExecuted == 25 );
	SIR_TEST_CHECK( stats.nActive == 0 );
	SIR_TEST_CHECK( stats.nReadyCpu == 0 );
	SIR_TEST_CHECK( stats.nStealSucceeded <= stats.nStealAttempts );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

// Cancel a local-queue task while its parent still occupies the sole worker.
// This specifically checks that cancellation removes from a worker queue,
// rather than incorrectly modifying the global ingress list.
struct SIRTestLocalCancel
{
	SIRTaskScheduler *pScheduler;
	SIRTaskHandle child;
	std::atomic<bool> bQueued;
	std::atomic<bool> bRelease;
	std::atomic<uint32_t> nExecuted;
};
static sirTaskResult_t blockedSpawner( void *pContext, SIRTaskHandle ) noexcept
{
	SIRTestLocalCancel *pTest = ( SIRTestLocalCancel * )pContext;
	SIR_TEST_CHECK(
	    pTest->pScheduler->submit( { countTask, &pTest->nExecuted, TaskPriorityNormal, TaskExecCpu }, &pTest->child ) );
	pTest->bQueued.store( true, std::memory_order_release );
	while ( !pTest->bRelease.load( std::memory_order_acquire ) ) {
		std::this_thread::yield();
	}
	return TaskResultSuccess;
}

static void testLocalCancellation( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 4, 1, 4 } ) );
	SIRTestLocalCancel context = {};
	context.pScheduler = &scheduler;
	SIRTaskHandle parent = {};
	SIR_TEST_CHECK( scheduler.submit( { blockedSpawner, &context, TaskPriorityNormal, TaskExecCpu }, &parent ) );
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 5 );
	while ( !context.bQueued.load( std::memory_order_acquire ) ) {
		SIR_TEST_CHECK( std::chrono::steady_clock::now() < deadline );
		std::this_thread::yield();
	}
	SIR_TEST_CHECK( scheduler.getState( context.child ) == TaskQueued );
	SIR_TEST_CHECK( scheduler.getStats().nReadyCpu == 1 );
	SIR_TEST_CHECK( scheduler.cancel( context.child ) );
	SIR_TEST_CHECK( scheduler.getStats().nReadyCpu == 0 );
	SIR_TEST_CHECK( scheduler.releaseTask( context.child ) );
	context.bRelease.store( true, std::memory_order_release );
	SIR_TEST_CHECK( scheduler.waitTask( parent ) );
	SIR_TEST_CHECK( scheduler.releaseTask( parent ) );
	SIR_TEST_CHECK( context.nExecuted.load() == 0 );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static sirTaskResult_t pendingProviderTask( void *, SIRTaskHandle ) noexcept
{
	return TaskResultPending;
}

static void testInvalidInputAndProviderLifecycle( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIRTaskScheduler cold;
	SIRTaskHandle handle = {};
	sirTaskState_t state = TaskInvalid;
	sirTaskExecutor_t executor = TaskExecCpu;
	SIR_TEST_CHECK( !cold.shutdown() );
	SIR_TEST_CHECK( !cold.init( nullptr, { 8, 0, 8 } ) );
	SIR_TEST_CHECK( !cold.init( &memory, { 8, 0, 8 } ) );
	SIR_TEST_CHECK( !cold.bindProviderOwner( TaskExecRender ) );
	SIR_TEST_CHECK( !cold.submit( { countTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &handle ) );
	SIR_TEST_CHECK( !cold.cancel( handle ) );
	SIR_TEST_CHECK( !cold.releaseTask( handle ) );
	SIR_TEST_CHECK( !cold.queryTask( handle, &state, &executor ) );
	SIR_TEST_CHECK( cold.getState( handle ) == TaskInvalid );
	SIR_TEST_CHECK( !cold.completeProvider( handle, TaskResultSuccess ) );
	SIR_TEST_CHECK( cold.pumpMain( 1 ) == 0 && cold.pumpCPU( 1 ) == 0 );
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIR_TEST_CHECK( !cold.init( &memory, { 0, 0, 0 } ) );
	SIR_TEST_CHECK( !cold.init( &memory, { UINT32_MAX, 0, 0 } ) );
	SIR_TEST_CHECK( !cold.init( &memory, { 8, 0, UINT32_MAX } ) );
	SIR_TEST_CHECK( cold.init( &memory, { 8, 0, 8 } ) );
	SIR_TEST_CHECK( !cold.init( &memory, { 8, 0, 8 } ) );
	SIR_TEST_CHECK( !cold.submit( { nullptr, nullptr, TaskPriorityNormal, TaskExecCpu }, &handle ) );
	SIR_TEST_CHECK( !cold.submit( { countTask, nullptr, ( sirTaskPriority_t )255, TaskExecCpu }, &handle ) );
	SIR_TEST_CHECK( !cold.submit( { countTask, nullptr, TaskPriorityNormal, TaskExecCount }, &handle ) );
	SIR_TEST_CHECK( !cold.submit( { countTask, nullptr, TaskPriorityNormal, TaskExecCpu }, nullptr ) );
	SIR_TEST_CHECK( !cold.submitAfter( { countTask, nullptr, TaskPriorityNormal, TaskExecCpu }, nullptr, 1, &handle ) );
	SIR_TEST_CHECK( !cold.queryTask( handle, nullptr, &executor ) );
	SIR_TEST_CHECK( !cold.queryTask( handle, &state, nullptr ) );
	SIR_TEST_CHECK( !cold.queryTask( handle, &state, &executor ) );
	SIR_TEST_CHECK( !cold.isCancellationRequested( handle ) );
	SIR_TEST_CHECK( !cold.waitTask( handle ) );
	SIR_TEST_CHECK( !cold.cancel( handle ) );
	SIR_TEST_CHECK( !cold.releaseTask( handle ) );
	std::atomic<uint32_t> nBatchCount( 0 );
	const SIRTaskBatchTask batch[2] = { { countTask, &nBatchCount, TaskPriorityNormal, TaskExecMain },
	                                      { countTask, &nBatchCount, TaskPriorityNormal, TaskExecMain } };
	SIRTaskBatchTask invalidBatch[2] = { batch[0], batch[1] };
	const SIRTaskBatchEdge edge = { 0, 1 };
	SIRTaskHandle batchHandles[2] = {};
	SIR_TEST_CHECK( !cold.submitBatch( { nullptr, 2, &edge, 1 }, batchHandles ) );
	SIR_TEST_CHECK( !cold.submitBatch( { batch, 2, &edge, 1 }, nullptr ) );
	SIR_TEST_CHECK( !cold.submitBatch( { batch, 0, &edge, 1 }, batchHandles ) );
	SIR_TEST_CHECK( !cold.submitBatch( { batch, 2, nullptr, 1 }, batchHandles ) );
	invalidBatch[0].pFunction = nullptr;
	SIR_TEST_CHECK( !cold.submitBatch( { invalidBatch, 2, &edge, 1 }, batchHandles ) );
	invalidBatch[0] = batch[0];
	invalidBatch[1].ePriority = ( sirTaskPriority_t )255;
	SIR_TEST_CHECK( !cold.submitBatch( { invalidBatch, 2, &edge, 1 }, batchHandles ) );
	invalidBatch[1] = batch[1];
	invalidBatch[1].eExecutor = TaskExecCount;
	SIR_TEST_CHECK( !cold.submitBatch( { invalidBatch, 2, &edge, 1 }, batchHandles ) );
	const SIRTaskBatchEdge backward = { 1, 0 };
	const SIRTaskBatchEdge outOfRange = { 0, 2 };
	SIR_TEST_CHECK( !cold.submitBatch( { batch, 2, &backward, 1 }, batchHandles ) );
	SIR_TEST_CHECK( !cold.submitBatch( { batch, 2, &outOfRange, 1 }, batchHandles ) );
	SIR_TEST_CHECK( !cold.bindProviderOwner( TaskExecCpu ) );
	SIR_TEST_CHECK( !cold.bindProviderOwner( TaskExecCount ) );
	SIR_TEST_CHECK( cold.pumpProvider( TaskExecCpu, 1 ) == 0 );
	SIR_TEST_CHECK( cold.pumpProvider( TaskExecCount, 1 ) == 0 );
	SIR_TEST_CHECK( !cold.completeProvider( handle, TaskResultPending ) );
	SIR_TEST_CHECK( !cold.completeProvider( handle, TaskResultSuccess ) );
	SIR_TEST_CHECK(
	    !cold.submitAfter( { countTask, nullptr, TaskPriorityNormal, TaskExecCpu }, &handle, UINT32_MAX, &handle ) );
	SIR_TEST_CHECK( cold.submit( { pendingProviderTask, nullptr, TaskPriorityNormal, TaskExecRender }, &handle ) );
	SIR_TEST_CHECK( !cold.releaseTask( handle ) );
	SIR_TEST_CHECK( cold.pumpProvider( TaskExecRender, 1 ) == 0 );
	SIR_TEST_CHECK( cold.bindProviderOwner( TaskExecRender ) );
	SIR_TEST_CHECK( cold.bindProviderOwner( TaskExecRender ) );
	std::atomic<uint32_t> nWrongOwner{ 0 };
	std::thread wrong( [&]() {
		if ( cold.pumpProvider( TaskExecRender, 1 ) == 0 && !cold.bindProviderOwner( TaskExecRender ) &&
		     !cold.completeProvider( handle, TaskResultSuccess ) && !cold.shutdown() ) {
			nWrongOwner.store( 1 );
		}
	} );
	wrong.join();
	SIR_TEST_CHECK( nWrongOwner.load() == 1 );
	SIR_TEST_CHECK( cold.pumpProvider( TaskExecRender, 1 ) == 1 );
	SIR_TEST_CHECK( cold.getState( handle ) == TaskAwaitingProvider );
	SIR_TEST_CHECK( !cold.shutdown() );
	SIR_TEST_CHECK( !cold.completeProvider( handle, TaskResultPending ) );
	SIR_TEST_CHECK( cold.cancel( handle ) );
	SIR_TEST_CHECK( cold.isCancellationRequested( handle ) );
	SIR_TEST_CHECK( cold.completeProvider( handle, TaskResultSuccess ) );
	SIR_TEST_CHECK( cold.getState( handle ) == TaskCancelled );
	SIR_TEST_CHECK( !cold.cancel( handle ) );
	SIR_TEST_CHECK( cold.releaseTask( handle ) );
	SIR_TEST_CHECK( cold.submitBatch( { batch, 2, &edge, 1 }, batchHandles ) );
	SIR_TEST_CHECK( cold.pumpMain( 2 ) == 2 && nBatchCount.load() == 2 );
	SIR_TEST_CHECK( cold.getState( batchHandles[0] ) == TaskCompleted );
	SIR_TEST_CHECK( cold.releaseTask( batchHandles[0] ) && cold.releaseTask( batchHandles[1] ) );
	SIR_TEST_CHECK( cold.shutdown() );
	SIR_TEST_CHECK( !cold.shutdown() );
	SIR_TEST_CHECK( !cold.init( &memory, { 8, 0, 8 } ) );
	memory.shutdown();
}

struct SIRTestShutdownPoll
{
	SIRTaskScheduler *pScheduler;
	std::atomic<uint32_t> nStarted;
};
static sirTaskResult_t taskUntilShutdown( void *pContext, SIRTaskHandle task ) noexcept
{
	SIRTestShutdownPoll *pTest = ( SIRTestShutdownPoll * )pContext;
	pTest->nStarted.store( 1, std::memory_order_release );
	while ( !pTest->pScheduler->isCancellationRequested( task ) ) {
		std::this_thread::yield();
	}
	return TaskResultSuccess;
}

static void testShutdownWithLiveTasksAndProviderWait( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	{
		SIRTaskScheduler scheduler;
		SIR_TEST_CHECK( scheduler.init( &memory, { 8, 1, 16 } ) );
		SIR_TEST_CHECK( scheduler.pumpCPU( 1 ) == 0 );
		SIR_TEST_CHECK( !scheduler.waitTask( { UINT32_MAX, 0 } ) );
		SIR_TEST_CHECK( scheduler.bindProviderOwner( TaskExecRender ) );
		SIRTaskHandle provider = {};
		SIR_TEST_CHECK( scheduler.submit( { pendingProviderTask, nullptr, TaskPriorityNormal, TaskExecRender }, &provider ) );
		SIR_TEST_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 1 );
		SIR_TEST_CHECK( !scheduler.waitTask( provider ) );
		SIR_TEST_CHECK( scheduler.completeProvider( provider, TaskResultSuccess ) );
		SIR_TEST_CHECK( scheduler.releaseTask( provider ) );
		SIRTestShutdownPoll context = {};
		context.pScheduler = &scheduler;
		std::atomic<uint32_t> nExecuted( 0 );
		SIRTaskHandle running = {};
		SIRTaskHandle queued = {};
		SIRTaskHandle blocked = {};
		SIR_TEST_CHECK( scheduler.submit( { taskUntilShutdown, &context, TaskPriorityNormal, TaskExecCpu }, &running ) );
		SIR_TEST_CHECK( waitForAtLeast( context.nStarted, 1 ) );
		SIR_TEST_CHECK( scheduler.submit( { countTask, &nExecuted, TaskPriorityNormal, TaskExecCpu }, &queued ) );
		SIR_TEST_CHECK(
		    scheduler.submitAfter( { countTask, &nExecuted, TaskPriorityNormal, TaskExecMain }, &queued, 1, &blocked ) );
		SIR_TEST_CHECK( scheduler.getState( running ) == TaskRunning );
		SIR_TEST_CHECK( scheduler.getState( queued ) == TaskQueued );
		SIR_TEST_CHECK( scheduler.getState( blocked ) == TaskBlocked );
		std::thread unauthorized( [&]() { SIR_TEST_CHECK( !scheduler.shutdown() ); } );
		unauthorized.join();
		SIR_TEST_CHECK( scheduler.shutdown() );
		SIR_TEST_CHECK( nExecuted.load() == 0 );
		SIR_TEST_CHECK( scheduler.getState( running ) == TaskInvalid );
	}
	memory.shutdown();
}

struct SIRTestPriorityRecord
{
	std::atomic<uint32_t> *pCount;
	uint32_t *pOrder;
	uint32_t nPriority;
};
static sirTaskResult_t recordPriorityTask( void *pContext, SIRTaskHandle ) noexcept
{
	SIRTestPriorityRecord *pRecord = ( SIRTestPriorityRecord * )pContext;
	const uint32_t nIndex = pRecord->pCount->fetch_add( 1, std::memory_order_relaxed );
	pRecord->pOrder[nIndex] = pRecord->nPriority;
	return TaskResultSuccess;
}

static void testPrioritySchedulingFairness( void )
{
	SIRMemoryManager memory;
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 32, 0, 64 } ) );
	std::atomic<uint32_t> nExecuted( 0 );
	uint32_t szOrder[28] = {};
	SIRTestPriorityRecord records[28] = {};
	SIRTaskHandle handles[28] = {};
	for ( uint32_t i = 0; i < 28; ++i ) {
		const sirTaskPriority_t priority = i < 16   ? TaskPriorityCritical
		                                   : i < 24 ? TaskPriorityNormal
		                                            : TaskPriorityBackground;
		records[i] = { &nExecuted, szOrder, ( uint32_t )priority };
		SIR_TEST_CHECK( scheduler.submit( { recordPriorityTask, &records[i], priority, TaskExecMain }, &handles[i] ) );
	}
	SIR_TEST_CHECK( scheduler.pumpMain( 28 ) == 28 );
	SIR_TEST_CHECK( nExecuted.load() == 28 );
	for ( uint32_t i = 0; i < 8; ++i ) {
		SIR_TEST_CHECK( szOrder[i] == TaskPriorityCritical );
	}
	SIR_TEST_CHECK( szOrder[8] == TaskPriorityNormal );
	for ( uint32_t i = 9; i < 17; ++i ) {
		SIR_TEST_CHECK( szOrder[i] == TaskPriorityCritical );
	}
	for ( uint32_t i = 17; i < 20; ++i ) {
		SIR_TEST_CHECK( szOrder[i] == TaskPriorityNormal );
	}
	SIR_TEST_CHECK( szOrder[20] == TaskPriorityBackground );
	for ( uint32_t i = 21; i < 25; ++i ) {
		SIR_TEST_CHECK( szOrder[i] == TaskPriorityNormal );
	}
	for ( uint32_t i = 25; i < 28; ++i ) {
		SIR_TEST_CHECK( szOrder[i] == TaskPriorityBackground );
	}
	for ( uint32_t i = 0; i < 28; ++i ) {
		SIR_TEST_CHECK( scheduler.getState( handles[i] ) == TaskCompleted );
		SIR_TEST_CHECK( scheduler.releaseTask( handles[i] ) );
	}
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

struct SIRTestNestedPump
{
	SIRTaskScheduler *pScheduler;
	uint32_t nNestedRuns;
};
static sirTaskResult_t nestedPumpTask( void *pContext, SIRTaskHandle ) noexcept
{
	SIRTestNestedPump *pPump = ( SIRTestNestedPump * )pContext;
	pPump->nNestedRuns = pPump->pScheduler->pumpMain( 1 );
	return TaskResultSuccess;
}

static void testNestedPumpAndCompletedPrerequisite( void )
{
	SIRMemoryManager memory;
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 8, 0, 8 } ) );
	SIRTestNestedPump context = { &scheduler, UINT32_MAX };
	std::atomic<uint32_t> nCount( 0 );
	SIRTaskHandle first = {};
	SIRTaskHandle second = {};
	SIRTaskHandle third = {};
	SIR_TEST_CHECK( scheduler.submit( { nestedPumpTask, &context, TaskPriorityNormal, TaskExecMain }, &first ) );
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCount, TaskPriorityNormal, TaskExecMain }, &second ) );
	SIR_TEST_CHECK( scheduler.pumpMain( 2 ) == 2 );
	SIR_TEST_CHECK( context.nNestedRuns == 0 && nCount.load() == 1 );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCount, TaskPriorityNormal, TaskExecMain }, &first, 1, &third ) );
	SIR_TEST_CHECK( scheduler.getState( third ) == TaskQueued );
	SIR_TEST_CHECK( scheduler.pumpMain( 1 ) == 1 && nCount.load() == 2 );
	SIR_TEST_CHECK( scheduler.releaseTask( first ) && scheduler.releaseTask( second ) && scheduler.releaseTask( third ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testMetadataExhaustionAndInvalidPredecessors( void )
{
	SIRMemoryManager tiny;
	const SIRMemoryConfig tinyConfig = { 16ULL * 1024 * 1024, 32ULL * 1024, 128ULL * 1024, 4 };
	SIR_TEST_CHECK( tiny.init( tinyConfig ) );
	SIRTaskScheduler unavailable;
	SIR_TEST_CHECK( !unavailable.init( &tiny, { 512, 0, 512 } ) );
	SIR_TEST_CHECK( !unavailable.shutdown() );
	tiny.shutdown();
	SIRMemoryManager memory;
	const SIRMemoryConfig config = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 8 };
	SIR_TEST_CHECK( memory.init( config ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 8, 0, 8 } ) );
	SIRTaskHandle ignored = {};
	const SIRTaskHandle stale = { UINT32_MAX, 0 };
	SIR_TEST_CHECK( !scheduler.submitAfter( { countTask, nullptr, TaskPriorityNormal, TaskExecMain }, &stale, 1, &ignored ) );
	std::atomic<uint32_t> nCounter( 0 );
	SIRTaskHandle parent = {};
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCounter, TaskPriorityNormal, TaskExecMain }, &parent ) );
	const SIRTaskHandle duplicates[2] = { parent, parent };
	SIR_TEST_CHECK(
	    !scheduler.submitAfter( { countTask, &nCounter, TaskPriorityNormal, TaskExecMain }, duplicates, 2, &ignored ) );
	SIR_TEST_CHECK( scheduler.cancel( parent ) );
	SIR_TEST_CHECK( scheduler.releaseTask( parent ) );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testWorkerAndEdgeMetadataAdmissionFailure( void )
{
	const SIRMemoryConfig config = { 64ULL * 1024 * 1024, 64ULL * 1024, 8ULL * 1024 * 1024, 16 };
	{
		SIRMemoryManager memory;
		SIR_TEST_CHECK( memory.init( config ) );
		SIRTaskScheduler scheduler;
		// Small slot metadata succeeds, but thousands of worker records cannot fit.
		// Failed worker admission must not start any native worker threads.
		SIR_TEST_CHECK( !scheduler.init( &memory, { 8, 32768, 8 } ) );
		SIR_TEST_CHECK( scheduler.getActiveCount() == 0 );
		SIR_TEST_CHECK( !scheduler.shutdown() );
		memory.shutdown();
	}
	{
		SIRMemoryManager memory;
		SIR_TEST_CHECK( memory.init( config ) );
		SIRTaskScheduler scheduler;
		// Worker metadata is admitted, but the declared dependency edge pool
		// is too large for the arena. Neither failure may publish a scheduler.
		SIR_TEST_CHECK( !scheduler.init( &memory, { 8, 1, UINT32_MAX - 1 } ) );
		SIR_TEST_CHECK( scheduler.getActiveCount() == 0 );
		SIR_TEST_CHECK( !scheduler.shutdown() );
		memory.shutdown();
	}
}

static void testSchedulerDestructorWithoutExplicitShutdown( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	{
		SIRTaskScheduler scheduler;
		SIR_TEST_CHECK( scheduler.init( &memory, { 4, 0, 1 } ) );
		SIR_TEST_CHECK( scheduler.getActiveCount() == 0 );
		// Verify that the destructor shuts down an initialized but idle scheduler.
	}
	memory.shutdown();
}

static void testBatchRejectsExhaustedLiveDependencyEdges( void )
{
	const SIRMemoryConfig memoryConfig = { 64ULL * 1024 * 1024, 16ULL * 1024 * 1024, 4ULL * 1024 * 1024, 16 };
	SIRMemoryManager memory;
	SIR_TEST_CHECK( memory.init( memoryConfig ) );
	SIRTaskScheduler scheduler;
	SIR_TEST_CHECK( scheduler.init( &memory, { 8, 0, 1 } ) );

	std::atomic<uint32_t> nCalls{ 0 };
	SIRTaskHandle hParent = {};
	SIRTaskHandle hChild = {};
	SIR_TEST_CHECK( scheduler.submit( { countTask, &nCalls, TaskPriorityNormal, TaskExecMain }, &hParent ) );
	SIR_TEST_CHECK( scheduler.submitAfter( { countTask, &nCalls, TaskPriorityNormal, TaskExecMain }, &hParent, 1, &hChild ) );
	SIR_TEST_CHECK( scheduler.getState( hChild ) == TaskBlocked );
	const SIRTaskBatchTask tasks[2] = { { countTask, &nCalls, TaskPriorityNormal, TaskExecMain },
	                                      { countTask, &nCalls, TaskPriorityNormal, TaskExecMain } };
	const SIRTaskBatchEdge edge = { 0, 1 };
	SIRTaskHandle handles[2] = { { UINT32_MAX, UINT32_MAX }, { UINT32_MAX, UINT32_MAX } };
	SIR_TEST_CHECK( !scheduler.submitBatch( { tasks, 2, &edge, 1 }, handles ) );
	SIR_TEST_CHECK( handles[0].nSlot == UINT32_MAX && handles[1].nSlot == UINT32_MAX );
	SIR_TEST_CHECK( scheduler.getActiveCount() == 2 );

	SIR_TEST_CHECK( scheduler.cancel( hParent ) );
	SIR_TEST_CHECK( scheduler.getState( hChild ) == TaskCancelled );
	SIR_TEST_CHECK( scheduler.releaseTask( hChild ) );
	SIR_TEST_CHECK( scheduler.releaseTask( hParent ) );
	SIR_TEST_CHECK( nCalls.load() == 0 );
	SIR_TEST_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

int main( void )
{
	testScheduler();
	testCapacityAndShutdown();
	testDependencyExecution();
	testCancellationCascade();
	testFailedParentAndEdgeCapacity();
	testWorkerlessFallback();
	testFailedParentPropagation();
	testWorkerStealing();
	testLocalCancellation();
	testInvalidInputAndProviderLifecycle();
	testShutdownWithLiveTasksAndProviderWait();
	testPrioritySchedulingFairness();
	testNestedPumpAndCompletedPrerequisite();
	testMetadataExhaustionAndInvalidPredecessors();
	testWorkerAndEdgeMetadataAdmissionFailure();
	testSchedulerDestructorWithoutExplicitShutdown();
	testBatchRejectsExhaustedLiveDependencyEdges();
	return 0;
}
