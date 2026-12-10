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

#include "SIRAudioMockBackend.h"
#include <Audio/SIRAudioSystem.h>
#include <Core/Containers/SIRContainerResult.h>
#include <stdlib.h>
#include <thread>
#include <atomic>
#include <limits>

static void testCheck( bool bCondition ) noexcept
{
	if ( !bCondition ) {
		abort();
	}
}

static std::atomic<uint32_t> s_nLiveAllocations( 0 );

static void *testAllocate( void *, size_t nBytes, size_t ) noexcept
{
	void *pMemory = malloc( nBytes );
	if ( pMemory != nullptr ) {
		s_nLiveAllocations.fetch_add( 1 );
	}
	return pMemory;
}

static void testFree( void *, void *pData, size_t, size_t ) noexcept
{
	if ( pData != nullptr ) {
		s_nLiveAllocations.fetch_sub( 1 );
		free( pData );
	}
}

static void testQueue( const SIRContainerAllocator *pAllocator )
{
	SIRAudioQueue<SIRAudioCommand> queue;
	testCheck( !queue.initialize( pAllocator, 3 ) );
	testCheck( queue.initialize( pAllocator, 4 ) );
	SIRAudioCommand command = {};
	command.nSequence = 1;
	for ( uint64_t iIndex = 1; iIndex <= 4; ++iIndex ) {
		command.nSequence = iIndex;
		testCheck( queue.tryPush( command ) );
	}
	testCheck( !queue.tryPush( command ) );
	for ( uint64_t iIndex = 1; iIndex <= 4; ++iIndex ) {
		testCheck( queue.tryPop( command ) );
		testCheck( command.nSequence == iIndex );
	}
	testCheck( !queue.tryPop( command ) );
	queue.shutdown();
}

static void testConcurrentQueue( const SIRContainerAllocator *pAllocator )
{
	SIRAudioQueue<SIRAudioCommand> queue;
	testCheck( queue.initialize( pAllocator, 256 ) );
	constexpr uint32_t N_PER_PRODUCER = 2000;
	std::thread producers[4];
	for ( uint32_t iProducer = 0; iProducer < 4; ++iProducer ) {
		producers[iProducer] = std::thread( [&, iProducer]() {
			SIRAudioCommand command = {};
			for ( uint32_t iIndex = 0; iIndex < N_PER_PRODUCER; ++iIndex ) {
				command.nSequence = ( uint64_t )iProducer * N_PER_PRODUCER + iIndex + 1;
				while ( !queue.tryPush( command ) ) {
					std::this_thread::yield();
				}
			}
		} );
	}
	uint8_t seen[N_PER_PRODUCER * 4] = {};
	uint32_t nReceived = 0;
	SIRAudioCommand command = {};
	while ( nReceived < N_PER_PRODUCER * 4 ) {
		if ( !queue.tryPop( command ) ) {
			std::this_thread::yield();
			continue;
		}
		testCheck( command.nSequence >= 1 && command.nSequence <= N_PER_PRODUCER * 4 );
		testCheck( !seen[command.nSequence - 1] );
		seen[command.nSequence - 1] = 1;
		++nReceived;
	}
	for ( std::thread& producer : producers ) {
		producer.join();
	}
	queue.shutdown();
}

static void testLifecycle( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 0, 4, 2, 8, 0 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle first = {};
	testCheck( audio.playEvent( 100, {}, first ) == AudioPending );
	testCheck( audio.update() == 1 );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	testCheck( audio.getPlaybackState( first, eState ) == AudioOk && eState == AudioPlaybackPlaying );
	testCheck( audio.stopEvent( first, AudioStopImmediate ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.getPlaybackState( first, eState ) == AudioOk && eState == AudioPlaybackFinished );
	SIRAudioPlayingHandle second = {};
	testCheck( audio.playEvent( 101, {}, second ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.stopEvent( first, AudioStopImmediate ) == AudioInvalidHandle );
	testCheck( audio.setParameter( second, 99, 0.5f ) == AudioPending );
	testCheck( audio.update() == 1 );
	backend.failNextPlay();
	testCheck( audio.playEvent( 102, {}, first ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.getPlaybackState( first, eState ) == AudioOk && eState == AudioPlaybackFailed );
	audio.shutdown();
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	testCheck( audio.stopEvent( second, AudioStopImmediate ) == AudioInvalidHandle );
	audio.shutdown();
}

struct SIRAudioLifecycleFixture
{
	uint32_t nNotifications;
	uint32_t nStarted;
	uint32_t nStopped;
	uint32_t nFinished;
	uint32_t nFailed;
	uint64_t nLastSequence;
};
static void testLifecycleNotify( void *pData, const SIRAudioCompletion *pCompletion ) noexcept
{
	SIRAudioLifecycleFixture *pFixture = ( SIRAudioLifecycleFixture * )pData;
	testCheck( pCompletion != nullptr );
	++pFixture->nNotifications;
	pFixture->nLastSequence = pCompletion->nSequence;
	if ( pCompletion->eType == AudioCompletionStarted ) {
		++pFixture->nStarted;
	} else if ( pCompletion->eType == AudioCompletionStopped ) {
		++pFixture->nStopped;
	} else if ( pCompletion->eType == AudioCompletionFinished ) {
		++pFixture->nFinished;
	} else if ( pCompletion->eType == AudioCompletionFailed ) {
		++pFixture->nFailed;
	}
}

static void testLifecycleNotifications( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 0, 8, 4, 4, 0 };
	const SIRAudioLifecycleCallback callback = { nullptr, nullptr };
	audio.setLifecycleCallback( callback );
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioLifecycleFixture fixture = {};
	audio.setLifecycleCallback( { &fixture, testLifecycleNotify } );
	SIRAudioPlayingHandle first = {};
	testCheck( audio.playEvent( 100, {}, first ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( fixture.nNotifications == 1 && fixture.nStarted == 1 );
	const uint64_t nStartSequence = fixture.nLastSequence;
	SIRAudioCompletion stale = {};
	stale.eType = AudioCompletionStarted;
	stale.hPlaying = first;
	stale.nSequence = nStartSequence + 123;
	testCheck( backend.injectCompletion( stale ) );
	audio.update();
	testCheck( fixture.nNotifications == 1 );
	testCheck( audio.stopEvent( first, AudioStopImmediate ) == AudioPending );
	testCheck( audio.update() == 1 && fixture.nStopped == 1 && fixture.nNotifications == 2 );
	backend.failNextPlay();
	SIRAudioPlayingHandle second = {};
	testCheck( audio.playEvent( 101, {}, second ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( fixture.nFailed == 1 && fixture.nNotifications == 3 );
	stale.eType = AudioCompletionFinished;
	stale.hPlaying = first;
	stale.nSequence = nStartSequence;
	testCheck( backend.injectCompletion( stale ) );
	audio.update();
	testCheck( fixture.nNotifications == 3 );
	SIRAudioPlayingHandle third = {};
	testCheck( audio.playEvent( 102, {}, third ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( fixture.nStarted == 2 && fixture.nNotifications == 4 );
	SIRAudioCompletion done = {};
	done.eType = AudioCompletionFinished;
	done.hPlaying = third;
	done.nSequence = fixture.nLastSequence;
	testCheck( backend.injectCompletion( done ) );
	audio.update();
	testCheck( fixture.nFinished == 1 && fixture.nNotifications == 5 );
	audio.setLifecycleCallback( {} );
	audio.shutdown();
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle fourth = {};
	testCheck( audio.playEvent( 103, {}, fourth ) == AudioPending );
	audio.update();
	testCheck( fixture.nNotifications == 5 );
	audio.shutdown();
}

static void testQueueBoundaries( const SIRContainerAllocator *pAllocator )
{
	SIRAudioQueue<SIRAudioCompletion> queue;
	testCheck( !queue.initialize( nullptr, 4 ) );
	testCheck( !queue.initialize( pAllocator, 1 ) );
	testCheck( !queue.initialize( pAllocator, 5 ) );
	testCheck( queue.initialize( pAllocator, 2 ) );
	testCheck( !queue.initialize( pAllocator, 2 ) );
	SIRAudioCompletion item = {};
	testCheck( queue.tryPush( item ) );
	testCheck( queue.tryPush( item ) );
	testCheck( !queue.tryPush( item ) );
	testCheck( queue.tryPop( item ) );
	testCheck( queue.tryPop( item ) );
	testCheck( !queue.tryPop( item ) );
	queue.shutdown();
	testCheck( !queue.tryPush( item ) );
	testCheck( !queue.tryPop( item ) );
}

static void testFailureAndCapacity( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 4, 0, 2, 2, 2, 0 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle handles[4] = {};
	testCheck( audio.playEvent( 100, {}, handles[0] ) == AudioPending );
	testCheck( audio.playEvent( 101, {}, handles[1] ) == AudioPending );
	testCheck( audio.playEvent( 102, {}, handles[2] ) == AudioCapacity );
	testCheck( handles[2].nEpoch == 0 );
	testCheck( audio.update() == 2 );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	testCheck( audio.getPlaybackState( handles[0], eState ) == AudioOk && eState == AudioPlaybackPlaying );
	testCheck( audio.getPlaybackState( handles[1], eState ) == AudioOk && eState == AudioPlaybackPlaying );
	testCheck( audio.stopEvent( handles[0], AudioStopImmediate ) == AudioPending );
	testCheck( audio.stopEvent( handles[0], AudioStopImmediate ) == AudioInvalidHandle );
	backend.failNextStop();
	testCheck( audio.update() == 1 );
	testCheck( audio.getPlaybackState( handles[0], eState ) == AudioOk && eState == AudioPlaybackPlaying );
	testCheck( audio.stopEvent( handles[0], AudioStopImmediate ) == AudioPending );
	testCheck( audio.stopEvent( handles[1], AudioStopImmediate ) == AudioPending );
	testCheck( audio.update() == 2 );
	testCheck( audio.getPlaybackState( handles[0], eState ) == AudioOk && eState == AudioPlaybackFinished );
	testCheck( audio.getPlaybackState( handles[1], eState ) == AudioOk && eState == AudioPlaybackFinished );
	audio.shutdown();
}

static void testStaleAfterReuse( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 0, 2, 2, 2, 0 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle first = {};
	testCheck( audio.playEvent( 200, {}, first ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.stopEvent( first, AudioStopImmediate ) == AudioPending );
	testCheck( audio.update() == 1 );
	SIRAudioPlayingHandle second = {};
	testCheck( audio.playEvent( 201, {}, second ) == AudioPending );
	testCheck( first.nSlot == second.nSlot && first.nGeneration != second.nGeneration );
	testCheck( audio.stopEvent( first, AudioStopImmediate ) == AudioInvalidHandle );
	testCheck( audio.update() == 1 );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	const SIRAudioCompletion late = { first, 1, AudioBackendError, AudioCompletionFailed, {} };
	testCheck( backend.injectCompletion( late ) );
	testCheck( audio.update() == 0 );
	testCheck( audio.getPlaybackState( second, eState ) == AudioOk && eState == AudioPlaybackPlaying );
	audio.shutdown();
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	testCheck( audio.stopEvent( second, AudioStopImmediate ) == AudioInvalidHandle );
	audio.shutdown();
}

static void testLateParameterFailure( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 0, 4, 2, 2, 0 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle playing = {};
	testCheck( audio.playEvent( 300, {}, playing ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.setParameter( playing, 55, 0.75f ) == AudioPending );
	testCheck( audio.update() == 1 );
	const SIRAudioCompletion failedControl = { playing, 2, AudioUnsupported, AudioCompletionFailed, {} };
	testCheck( backend.injectCompletion( failedControl ) );
	testCheck( audio.update() == 0 );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	testCheck( audio.getPlaybackState( playing, eState ) == AudioOk && eState == AudioPlaybackPlaying );
	audio.shutdown();
}

static void *testRejectAllocation( void *, size_t, size_t ) noexcept
{
	return nullptr;
}

static void testInitializationRollback( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig valid = { 2, 0, 4, 2, 2, 0 };
	SIRAudioBackendOps ops = SIRAudioMockBackend::getOps();
	ops.nAbiVersion = 999;
	testCheck( audio.initialize( valid, pAllocator, ops, &backend ) == AudioInvalidArgument );
	const SIRContainerAllocator rejecting = { nullptr, testRejectAllocation, testFree, 0, 0 };
	testCheck( audio.initialize( valid, &rejecting, SIRAudioMockBackend::getOps(), &backend ) == AudioCapacity );
	const uint32_t nBefore = s_nLiveAllocations.load();
	const SIRAudioSystemConfig invalidMock = { 2, 0, 4, 2, 3, 0 };
	testCheck( audio.initialize( invalidMock, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioCapacity );
	testCheck( s_nLiveAllocations.load() == nBefore );
	testCheck( audio.initialize( valid, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	testCheck( audio.platformContext().nProcessId != 0 );
	audio.shutdown();
	testCheck( audio.platformContext().nProcessId == 0 );
}

static void testStopReservedQueue( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 4, 0, 4, 2, 2, 0 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle handles[3] = {};
	for ( uint32_t iIndex = 0; iIndex < 3; ++iIndex ) {
		testCheck( audio.playEvent( 400 + iIndex, {}, handles[iIndex] ) == AudioPending );
	}
	testCheck( audio.update() == 3 );
	testCheck( audio.stopEvent( handles[0], AudioStopImmediate ) == AudioPending );
	testCheck( audio.stopEvent( handles[1], AudioStopImmediate ) == AudioPending );
	testCheck( audio.stopEvent( handles[2], AudioStopImmediate ) == AudioCapacity );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	testCheck( audio.getPlaybackState( handles[2], eState ) == AudioOk && eState == AudioPlaybackPlaying );
	testCheck( audio.update() == 2 );
	testCheck( audio.stopEvent( handles[2], AudioStopImmediate ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.getPlaybackState( handles[2], eState ) == AudioOk && eState == AudioPlaybackFinished );
	audio.shutdown();
}

static void testNaturalFinish( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 0, 4, 2, 2, 0 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioPlayingHandle first = {};
	testCheck( audio.playEvent( 500, {}, first ) == AudioPending );
	testCheck( audio.update() == 1 );
	const SIRAudioCompletion natural = { first, 1, AudioOk, AudioCompletionFinished, {} };
	testCheck( backend.injectCompletion( natural ) );
	testCheck( audio.update() == 0 );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	testCheck( audio.getPlaybackState( first, eState ) == AudioOk && eState == AudioPlaybackFinished );
	SIRAudioPlayingHandle second = {};
	testCheck( audio.playEvent( 501, {}, second ) == AudioPending );
	testCheck( second.nGeneration != first.nGeneration );
	audio.shutdown();
}

static void testSpatialLifetime( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 1, 8, 2, 4, 1 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioEmitterHandle emitter = {};
	SIRAudioEmitterHandle overflow = {};
	testCheck( audio.registerEmitter( emitter ) == AudioOk );
	testCheck( audio.registerEmitter( overflow ) == AudioCapacity );
	SIRAudioListenerHandle listener = {};
	testCheck( audio.registerListener( listener ) == AudioOk );
	SIRAudioListenerHandle otherListener = {};
	testCheck( audio.registerListener( otherListener ) == AudioCapacity );
	SIRAudioAttributes attributes = {};
	attributes.fPosition[0] = 3.25f;
	attributes.fForward[2] = -1.0f;
	attributes.fUp[1] = 1.0f;
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioPending );
	testCheck( audio.setListenerAttributes( listener, attributes ) == AudioPending );
	attributes.fPosition[0] = 15.0f;
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioPending );
	testCheck( audio.update() == 3 );
	testCheck( backend.getSpatialUpdateCount() == 3 );
	testCheck( backend.getLastSpatialType() == AudioCommandSetAttributes );
	testCheck( backend.getLastAttributes().fPosition[0] == 15.0f );
	SIRAudioPlayingHandle playing = {};
	testCheck( audio.playEvent( 701, emitter, playing ) == AudioPending );
	testCheck( audio.releaseEmitter( emitter ) == AudioBusy );
	testCheck( audio.update() == 1 );
	testCheck( audio.releaseEmitter( emitter ) == AudioBusy );
	testCheck( audio.stopEvent( playing, AudioStopImmediate ) == AudioPending );
	testCheck( audio.update() == 1 );
	backend.failNextRelease();
	testCheck( audio.releaseEmitter( emitter ) == AudioPending );
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioInvalidHandle );
	testCheck( audio.update() == 1 );
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.releaseEmitter( emitter ) == AudioPending );
	testCheck( audio.releaseEmitter( emitter ) == AudioInvalidHandle );
	testCheck( audio.update() == 1 );
	testCheck( audio.setEmitterParameter( emitter, 12, 1.0f ) == AudioInvalidHandle );
	SIRAudioEmitterHandle recycled = {};
	testCheck( audio.registerEmitter( recycled ) == AudioOk );
	testCheck( recycled.nGeneration != emitter.nGeneration );
	testCheck( audio.playEvent( 702, emitter, playing ) == AudioInvalidHandle );
	testCheck( audio.releaseListener( listener ) == AudioPending );
	testCheck( audio.setListenerAttributes( listener, attributes ) == AudioInvalidHandle );
	testCheck( audio.update() == 1 );
	testCheck( audio.registerListener( otherListener ) == AudioOk );
	testCheck( otherListener.nGeneration != listener.nGeneration );
	audio.shutdown();
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	testCheck( audio.releaseEmitter( recycled ) == AudioInvalidHandle );
	testCheck( audio.releaseListener( otherListener ) == AudioInvalidHandle );
	audio.shutdown();
}

static void testSpatialNegative( const SIRContainerAllocator *pAllocator )
{
	SIRAudioMockBackend backend( pAllocator );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 1, 2, 2, 2, 1 };
	testCheck( audio.initialize( config, pAllocator, SIRAudioMockBackend::getOps(), &backend ) == AudioOk );
	SIRAudioEmitterHandle emitter = {};
	SIRAudioListenerHandle listener = {};
	testCheck( audio.registerEmitter( emitter ) == AudioOk );
	testCheck( audio.registerListener( listener ) == AudioOk );
	SIRAudioAttributes attributes = {};
	attributes.fPosition[0] = 1.0f;
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioPending );
	testCheck( audio.setListenerAttributes( listener, attributes ) == AudioPending );
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioCapacity );
	attributes.fPosition[0] = std::numeric_limits<float>::quiet_NaN();
	testCheck( audio.setEmitterAttributes( emitter, attributes ) == AudioInvalidArgument );
	attributes.fPosition[0] = 3.0f;
	testCheck( audio.update() == 2 );
	backend.failNextRelease();
	testCheck( audio.releaseListener( listener ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.setListenerAttributes( listener, attributes ) == AudioPending );
	testCheck( audio.update() == 1 );
	testCheck( audio.releaseListener( listener ) == AudioPending );
	testCheck( audio.update() == 1 );
	audio.shutdown();
}

int main( void )
{
	const SIRContainerAllocator allocator = { nullptr, testAllocate, testFree, 0, 0 };
	testQueue( &allocator );
	testConcurrentQueue( &allocator );
	testQueueBoundaries( &allocator );
	testLifecycle( &allocator );
	testLifecycleNotifications( &allocator );
	testFailureAndCapacity( &allocator );
	testStaleAfterReuse( &allocator );
	testLateParameterFailure( &allocator );
	testInitializationRollback( &allocator );
	testStopReservedQueue( &allocator );
	testNaturalFinish( &allocator );
	testSpatialLifetime( &allocator );
	testSpatialNegative( &allocator );
	testCheck( s_nLiveAllocations.load() == 0 );
	return 0;
}
