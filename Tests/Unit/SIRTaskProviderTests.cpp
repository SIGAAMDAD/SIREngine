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
#include <thread>

#define SIR_PROVIDER_CHECK( expression )                                                                                                   \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "Provider test failed %s:%d: %s\n", __FILE__, __LINE__, #expression );                                        \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

static sirTaskResult_t providerDeferred( void *pContext, SIRTaskHandle ) noexcept
{
	( ( std::atomic<uint32_t> * )pContext )->fetch_add( 1 );
	return TaskResultPending;
}

static sirTaskResult_t providerCount( void *pContext, SIRTaskHandle ) noexcept
{
	( ( std::atomic<uint32_t> * )pContext )->fetch_add( 1 );
	return TaskResultSuccess;
}

static void initProviderMemory( SIRMemoryManager& memory )
{
	const SIRMemoryConfig config = { 64ULL * 1024 * 1024, 32ULL * 1024 * 1024, 8ULL * 1024 * 1024, 32 };
	SIR_PROVIDER_CHECK( memory.init( config ) );
}

static void testDeferredCompletionOnRegisteredThread( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 16, 0, 32 } ) );
	std::atomic<uint32_t> nLaunch( 0 );
	std::atomic<uint32_t> nCompleted( 0 );
	std::atomic<bool> bBound( false );
	std::atomic<bool> bPump( false );
	std::atomic<bool> bPumped( false );
	std::atomic<bool> bAcknowledge( false );
	std::atomic<bool> bDone( false );
	SIRTaskHandle render = {};
	SIR_PROVIDER_CHECK( scheduler.submit( { providerDeferred, &nLaunch, TaskPriorityNormal, TaskExecRender }, &render ) );

	std::thread provider( [&]() {
		SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecRender ) );
		bBound.store( true );
		while ( !bPump.load() ) {
			std::this_thread::yield();
		}
		SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecRender, 10 ) == 1 );
		bPumped.store( true );
		while ( !bAcknowledge.load() ) {
			std::this_thread::yield();
		}
		SIR_PROVIDER_CHECK( scheduler.completeProvider( render, TaskResultSuccess ) );
		SIR_PROVIDER_CHECK( !scheduler.completeProvider( render, TaskResultSuccess ) );
		bDone.store( true );
	} );
	while ( !bBound.load() ) {
		std::this_thread::yield();
	}
	SIR_PROVIDER_CHECK( !scheduler.bindProviderOwner( TaskExecRender ) );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 0 );
	SIR_PROVIDER_CHECK( scheduler.getState( render ) == TaskQueued );
	bPump.store( true );
	while ( !bPumped.load() ) {
		std::this_thread::yield();
	}
	SIR_PROVIDER_CHECK( nLaunch.load() == 1 );
	SIR_PROVIDER_CHECK( scheduler.getState( render ) == TaskAwaitingProvider );
	SIR_PROVIDER_CHECK( scheduler.getStats().nAwaitingProvider == 1 );
	SIRTaskHandle dependent = {};
	SIR_PROVIDER_CHECK(
	    scheduler.submitAfter( { providerCount, &nCompleted, TaskPriorityNormal, TaskExecCpu }, &render, 1, &dependent ) );
	SIR_PROVIDER_CHECK( scheduler.getState( dependent ) == TaskBlocked );
	SIR_PROVIDER_CHECK( scheduler.pumpCPU( 10 ) == 0 );
	SIR_PROVIDER_CHECK( !scheduler.completeProvider( render, TaskResultSuccess ) );
	SIR_PROVIDER_CHECK( !scheduler.releaseTask( render ) );
	SIR_PROVIDER_CHECK( !scheduler.shutdown() );
	bAcknowledge.store( true );
	while ( !bDone.load() ) {
		std::this_thread::yield();
	}
	provider.join();
	SIR_PROVIDER_CHECK( scheduler.getState( render ) == TaskCompleted );
	SIR_PROVIDER_CHECK( scheduler.getState( dependent ) == TaskQueued );
	SIR_PROVIDER_CHECK( scheduler.getStats().nAwaitingProvider == 0 );
	SIR_PROVIDER_CHECK( scheduler.pumpCPU( 10 ) == 1 );
	SIR_PROVIDER_CHECK( nCompleted.load() == 1 );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( render ) );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( dependent ) );
	SIR_PROVIDER_CHECK( scheduler.getState( render ) == TaskInvalid );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testCancellationRequiresProviderAcknowledgement( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 8, 0, 16 } ) );
	SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecPhysics ) );
	std::atomic<uint32_t> nCalls( 0 );
	SIRTaskHandle physics = {};
	SIR_PROVIDER_CHECK( scheduler.submit( { providerDeferred, &nCalls, TaskPriorityNormal, TaskExecPhysics }, &physics ) );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecPhysics, 1 ) == 1 );
	SIRTaskHandle child = {};
	SIR_PROVIDER_CHECK(
	    scheduler.submitAfter( { providerCount, &nCalls, TaskPriorityNormal, TaskExecCpu }, &physics, 1, &child ) );
	SIR_PROVIDER_CHECK( scheduler.cancel( physics ) );
	SIR_PROVIDER_CHECK( scheduler.isCancellationRequested( physics ) );
	SIR_PROVIDER_CHECK( scheduler.getState( physics ) == TaskAwaitingProvider );
	SIR_PROVIDER_CHECK( scheduler.getState( child ) == TaskBlocked );
	SIR_PROVIDER_CHECK( !scheduler.shutdown() );
	SIR_PROVIDER_CHECK( scheduler.completeProvider( physics, TaskResultSuccess ) );
	SIR_PROVIDER_CHECK( scheduler.getState( physics ) == TaskCancelled );
	SIR_PROVIDER_CHECK( scheduler.getState( child ) == TaskCancelled );
	SIR_PROVIDER_CHECK( !scheduler.completeProvider( physics, TaskResultSuccess ) );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( physics ) );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( child ) );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testProviderGraphAcrossSafePoints( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 12, 0, 24 } ) );
	SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecRender ) );
	SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecPhysics ) );
	SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecAudio ) );
	SIRTaskGraph graph;
	SIR_PROVIDER_CHECK( graph.init( &memory, { 8, 8, 16 } ) );
	std::atomic<uint32_t> nCount( 0 );
	const SIRTaskGraphResourceKey keyResource = { 0x63, 0x91 };
	const SIRTaskGraphAccess access = { keyResource, 0, 128, TaskGraphWrite };
	const SIRTaskGraphPass passes[] = { { providerCount, &nCount, TaskPriorityNormal, TaskExecCpu },
	                                      { providerDeferred, &nCount, TaskPriorityNormal, TaskExecRender },
	                                      { providerDeferred, &nCount, TaskPriorityNormal, TaskExecPhysics },
	                                      { providerDeferred, &nCount, TaskPriorityNormal, TaskExecAudio },
	                                      { providerCount, &nCount, TaskPriorityNormal, TaskExecCpu } };
	for ( uint32_t iPass = 0; iPass < 5; ++iPass ) {
		uint32_t nIndex = UINT32_MAX;
		SIR_PROVIDER_CHECK( graph.addPass( passes[iPass], &access, 1, &nIndex ) );
		SIR_PROVIDER_CHECK( nIndex == iPass );
	}
	SIR_PROVIDER_CHECK( graph.compile() == TaskGraphOk );
	SIR_PROVIDER_CHECK( graph.submit( &scheduler ) );
	SIRTaskHandle handles[5] = {};
	for ( uint32_t i = 0; i < 5; ++i ) {
		SIR_PROVIDER_CHECK( graph.getSubmittedHandle( i, &handles[i] ) );
	}
	SIR_PROVIDER_CHECK( scheduler.pumpCPU( 10 ) == 1 );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecRender, 10 ) == 1 );
	SIR_PROVIDER_CHECK( scheduler.getState( handles[1] ) == TaskAwaitingProvider );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecPhysics, 10 ) == 0 );
	SIR_PROVIDER_CHECK( scheduler.completeProvider( handles[1], TaskResultSuccess ) );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecPhysics, 10 ) == 1 );
	SIR_PROVIDER_CHECK( scheduler.completeProvider( handles[2], TaskResultFailure ) );
	SIR_PROVIDER_CHECK( scheduler.getState( handles[2] ) == TaskFailed );
	SIR_PROVIDER_CHECK( scheduler.getState( handles[3] ) == TaskCancelled );
	SIR_PROVIDER_CHECK( scheduler.getState( handles[4] ) == TaskCancelled );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecAudio, 10 ) == 0 );
	SIR_PROVIDER_CHECK( nCount.load() == 3 );
	SIR_PROVIDER_CHECK( graph.releaseSubmitted() );
	SIR_PROVIDER_CHECK( scheduler.getActiveCount() == 0 );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

struct SIRProviderBlockingContext
{
	std::atomic<bool> bRunning;
	std::atomic<bool> bReturn;
};
static sirTaskResult_t providerBlockingCallback( void *pContext, SIRTaskHandle ) noexcept
{
	SIRProviderBlockingContext *pBlock = ( SIRProviderBlockingContext * )pContext;
	pBlock->bRunning.store( true );
	while ( !pBlock->bReturn.load() ) {
		std::this_thread::yield();
	}
	return TaskResultSuccess;
}

static void testShutdownDuringProviderCallback( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 4, 0, 8 } ) );
	SIRProviderBlockingContext block = {};
	SIRTaskHandle task = {};
	SIR_PROVIDER_CHECK( scheduler.submit( { providerBlockingCallback, &block, TaskPriorityNormal, TaskExecRender }, &task ) );
	std::thread render( [&]() {
		SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecRender ) );
		SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 1 );
	} );
	while ( !block.bRunning.load() ) {
		std::this_thread::yield();
	}
	SIR_PROVIDER_CHECK( scheduler.getState( task ) == TaskRunning );
	SIR_PROVIDER_CHECK( !scheduler.shutdown() );
	SIR_PROVIDER_CHECK( !scheduler.releaseTask( task ) );
	block.bReturn.store( true );
	render.join();
	SIR_PROVIDER_CHECK( scheduler.getState( task ) == TaskCompleted );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( task ) );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testWorkerProviderHandoff( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 24, 2, 24 } ) );
	SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecRender ) );
	std::atomic<uint32_t> nCount( 0 );
	SIRTaskHandle root = {};
	SIRTaskHandle render = {};
	SIRTaskHandle child = {};
	SIR_PROVIDER_CHECK( scheduler.submit( { providerCount, &nCount, TaskPriorityCritical, TaskExecCpu }, &root ) );
	SIR_PROVIDER_CHECK(
	    scheduler.submitAfter( { providerDeferred, &nCount, TaskPriorityNormal, TaskExecRender }, &root, 1, &render ) );
	SIR_PROVIDER_CHECK(
	    scheduler.submitAfter( { providerCount, &nCount, TaskPriorityNormal, TaskExecCpu }, &render, 1, &child ) );
	SIR_PROVIDER_CHECK( scheduler.waitTask( root ) );
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecRender, 1 ) == 1 );
	SIR_PROVIDER_CHECK( scheduler.getState( child ) == TaskBlocked );
	SIR_PROVIDER_CHECK( scheduler.completeProvider( render, TaskResultSuccess ) );
	SIR_PROVIDER_CHECK( scheduler.waitTask( child ) );
	SIR_PROVIDER_CHECK( nCount.load() == 3 );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( root ) );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( render ) );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( child ) );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testPendingCpuCallbackIsFailure( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 4, 0, 4 } ) );
	std::atomic<uint32_t> nCount( 0 );
	SIRTaskHandle cpu = {};
	SIR_PROVIDER_CHECK( scheduler.submit( { providerDeferred, &nCount, TaskPriorityNormal, TaskExecCpu }, &cpu ) );
	SIR_PROVIDER_CHECK( scheduler.pumpCPU( 1 ) == 1 );
	SIR_PROVIDER_CHECK( scheduler.getState( cpu ) == TaskFailed );
	SIR_PROVIDER_CHECK( scheduler.releaseTask( cpu ) );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

static void testBurstAndInvalidCompletions( void )
{
	SIRMemoryManager memory;
	initProviderMemory( memory );
	SIRTaskScheduler scheduler;
	SIR_PROVIDER_CHECK( scheduler.init( &memory, { 64, 0, 64 } ) );
	std::atomic<uint32_t> nCalls( 0 );
	SIR_PROVIDER_CHECK( !scheduler.bindProviderOwner( TaskExecCpu ) );
	SIR_PROVIDER_CHECK( !scheduler.bindProviderOwner( TaskExecMain ) );
	SIR_PROVIDER_CHECK( scheduler.bindProviderOwner( TaskExecAudio ) );
	SIRTaskHandle handles[32] = {};
	for ( uint32_t i = 0; i < 32; ++i ) {
		SIR_PROVIDER_CHECK(
		    scheduler.submit( { providerDeferred, &nCalls, TaskPriorityBackground, TaskExecAudio }, &handles[i] ) );
	}
	SIR_PROVIDER_CHECK( scheduler.pumpProvider( TaskExecAudio, 32 ) == 32 );
	SIR_PROVIDER_CHECK( scheduler.getStats().nAwaitingProvider == 32 );
	SIR_PROVIDER_CHECK( !scheduler.completeProvider( handles[0], TaskResultPending ) );
	for ( uint32_t i = 32; i > 0; --i ) {
		SIR_PROVIDER_CHECK( scheduler.completeProvider( handles[i - 1], TaskResultSuccess ) );
		SIR_PROVIDER_CHECK( scheduler.releaseTask( handles[i - 1] ) );
	}
	SIR_PROVIDER_CHECK( nCalls.load() == 32 );
	SIR_PROVIDER_CHECK( scheduler.getStats().nAwaitingProvider == 0 );
	SIR_PROVIDER_CHECK( !scheduler.completeProvider( handles[0], TaskResultSuccess ) );
	SIR_PROVIDER_CHECK( scheduler.shutdown() );
	memory.shutdown();
}

int main( void )
{
	testDeferredCompletionOnRegisteredThread();
	testCancellationRequiresProviderAcknowledgement();
	testProviderGraphAcrossSafePoints();
	testWorkerProviderHandoff();
	testPendingCpuCallbackIsFailure();
	testShutdownDuringProviderCallback();
	testBurstAndInvalidCompletions();
	return 0;
}
