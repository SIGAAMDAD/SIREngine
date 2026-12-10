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

#include <Scripting/Core/SIRScriptOptimizationCoordinator.h>
#include <Scripting/Core/SIRScriptBindingRegistry.h>

#include <chrono>
#include <filesystem>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#if defined( _WIN32 )
#include <malloc.h>
#endif

#define SIR_TEST_CHECK( expression )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression );                                                             \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

struct SIROptimizerTestMemory
{
	uint32_t nLive;
	uint32_t nAcquired;
	uint32_t nReleased;
	SIRScriptOptimizationCoordinator *pCoordinator;
	sirScriptResult_t eReentrant;
};
static sirScriptResult_t optimizerTestAllocate( void *pUser, uint32_t nBytes, uint32_t nAlignment,
                                                SIRScriptPayloadAllocation *pAllocation ) noexcept
{
	SIROptimizerTestMemory *pMemory = ( SIROptimizerTestMemory * )pUser;
	if ( pMemory->pCoordinator != nullptr ) {
		SIRScriptOptimizationJobInfo info = {};
		pMemory->eReentrant = pMemory->pCoordinator->query( { 1, 1 }, &info );
	}
	const size_t nAligned = nAlignment < sizeof( void * ) ? sizeof( void * ) : nAlignment;
	const size_t nSize = ( ( nBytes + nAligned - 1 ) / nAligned ) * nAligned;
#if defined( _WIN32 )
	void *pData = _aligned_malloc( nSize, nAligned );
#else
	void *pData = aligned_alloc( nAligned, nSize );
#endif
	if ( pData == nullptr ) {
		return ScriptCapacityExceeded;
	}
	++pMemory->nLive;
	++pMemory->nAcquired;
	*pAllocation = { pData, pMemory->nAcquired };
	return ScriptOk;
}

static void optimizerTestFree( void *pUser, SIRScriptPayloadAllocation allocation ) noexcept
{
	SIROptimizerTestMemory *pMemory = ( SIROptimizerTestMemory * )pUser;
#if defined( _WIN32 )
	_aligned_free( allocation.pData );
#else
	free( allocation.pData );
#endif
	++pMemory->nReleased;
	--pMemory->nLive;
}

struct SIROptimizerTestTransport
{
	SIRScriptArtifactCache *pCache;
	SIRScriptOptimizationCoordinator *pCoordinator;
	sirScriptResult_t eReentrant;
	uint32_t nStarts;
	uint32_t nStops;
	uint32_t nSent;
	uint32_t nDelivered;
	bool bRunning;
	bool bDeliver;
	bool bCorrupt;
	bool bSendFail;
	bool bReceiveFail;
	bool bReturnBackendFailure;
	bool bReenter;
	uint8_t szPending[80][SIRScriptOptimizationProtocol::REPLY_BYTES];
	uint32_t nFront;
	uint32_t nBack;
};
static sirScriptResult_t optimizerTestStart( void *pUser ) noexcept
{
	SIROptimizerTestTransport *p = ( SIROptimizerTestTransport * )pUser;
	p->bRunning = true;
	++p->nStarts;
	return ScriptOk;
}

static void optimizerTestStop( void *pUser ) noexcept
{
	SIROptimizerTestTransport *p = ( SIROptimizerTestTransport * )pUser;
	p->bRunning = false;
	p->nFront = p->nBack = 0;
	++p->nStops;
}

static sirScriptResult_t optimizerTestSend( void *pUser, const uint8_t *pBytes, uint32_t nBytes ) noexcept
{
	SIROptimizerTestTransport *p = ( SIROptimizerTestTransport * )pUser;
	if ( !p->bRunning || p->bSendFail ) {
		return ScriptBackendFailure;
	}
	if ( p->nBack >= 80 ) {
		return ScriptBusy;
	}
	if ( p->bReenter && p->pCoordinator != nullptr ) {
		SIRScriptOptimizationJobInfo info = {};
		p->eReentrant = p->pCoordinator->query( { 1, 1 }, &info );
	}
	SIRScriptOptimizationRequest request = {};
	if ( SIRScriptOptimizationProtocol::decodeRequest( pBytes, nBytes, &request ) != ScriptOk ) {
		return ScriptBackendFailure;
	}
	SIRScriptOptimizationReply reply = {};
	reply.nJobId = request.nJobId;
	reply.eResult = p->bReturnBackendFailure ? ScriptBackendFailure : ScriptOk;
	if ( reply.eResult == ScriptOk ) {
		alignas( 64 ) uint8_t szOutput[256] = {};
		for ( uint32_t i = 0; i < 256; ++i ) {
			szOutput[i] = ( uint8_t )( request.artifact.nRevision + i );
		}
		if ( p->pCache->store( request.artifact, request.key, szOutput, sizeof( szOutput ), 64, &reply.cached ) != ScriptOk ) {
			return ScriptBackendFailure;
		}
	}
	if ( SIRScriptOptimizationProtocol::encodeReply( reply, p->szPending[p->nBack] ) != ScriptOk ) {
		return ScriptBackendFailure;
	}
	if ( p->bCorrupt ) {
		p->szPending[p->nBack][25] ^= 0x80;
	}
	++p->nBack;
	++p->nSent;
	return ScriptOk;
}

static sirScriptResult_t optimizerTestReceive( void *pUser, uint8_t *pBytes, uint32_t nCapacity, uint32_t *pReceived ) noexcept
{
	SIROptimizerTestTransport *p = ( SIROptimizerTestTransport * )pUser;
	if ( p->bReceiveFail ) {
		return ScriptBackendFailure;
	}
	if ( !p->bRunning || !p->bDeliver || p->nFront == p->nBack ) {
		return ScriptBusy;
	}
	if ( nCapacity != SIRScriptOptimizationProtocol::REPLY_BYTES ) {
		return ScriptInvalidArgument;
	}
	memcpy( pBytes, p->szPending[p->nFront++], nCapacity );
	*pReceived = nCapacity;
	++p->nDelivered;
	return ScriptOk;
}

static SIRScriptOptimizationTransportAPI optimizerTestAPI( SIROptimizerTestTransport *pFixture ) noexcept
{
	return {
	    SIR_SCRIPT_OPT_TRANSPORT_ABI_REVISION, pFixture, optimizerTestStart, optimizerTestStop, optimizerTestSend, optimizerTestReceive };
}

static SIRScriptOptimizationRequest optimizerTestRequest( uint64_t nRevision, uint64_t nSchema ) noexcept
{
	SIRScriptOptimizationRequest request = {};
	request.artifact = { 1, 22, nRevision, 77, nSchema, 88, 100 + nRevision };
	char szRecipe[128] = {};
	const int nRecipe = snprintf( szRecipe, sizeof( szRecipe ), "v1/frontend=any/revision=%llu/schema=%llu",
	                              ( unsigned long long )nRevision, ( unsigned long long )nSchema );
	if ( nRecipe > 0 && ( size_t )nRecipe < sizeof( szRecipe ) ) {
		( void )SIRScriptArtifactCache::makeKey( szRecipe, ( uint32_t )nRecipe, &request.key );
	}
	request.nInputBytes = 128;
	request.eTier = ScriptOptTargetCpu;
	return request;
}

static bool testLifecycleAndRollback( void )
{
	const std::filesystem::path root =
	    std::filesystem::temp_directory_path() /
	    ( "sir-optimizer-jobs-" + std::to_string( std::chrono::steady_clock::now().time_since_epoch().count() ) );
	SIR_TEST_CHECK( std::filesystem::create_directory( root ) );
	SIRScriptArtifactCache cache;
	SIR_TEST_CHECK( cache.configure( root.string().c_str(), 1024 ) == ScriptOk );
	SIRScriptBindingRegistry registry;
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIROptimizerTestMemory memory = {};
	SIRScriptPayloadAllocatorAPI allocator = {
	    SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION, &memory, 1024, 64, optimizerTestAllocate, optimizerTestFree };
	SIRScriptCachedProgramSource source;
	SIR_TEST_CHECK( source.configure( &cache, allocator, 1024 ) == ScriptOk );
	SIRScriptCodeManager manager( &registry );
	SIR_TEST_CHECK( manager.configure( 88, source.makeProgramSourceAPI() ) == ScriptOk );
	SIROptimizerTestTransport transport = {};
	transport.pCache = &cache;
	transport.bDeliver = true;
	transport.bReenter = true;
	SIRScriptOptimizationCoordinator coordinator;
	transport.pCoordinator = &coordinator;
	memory.pCoordinator = &coordinator;
	SIRScriptOptimizationTransportAPI api = optimizerTestAPI( &transport );
	SIR_TEST_CHECK( coordinator.configure( api, nullptr, &manager ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( coordinator.configure( api, &source, &manager ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.configure( api, &source, &manager ) == ScriptWrongState );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );
	SIR_TEST_CHECK( coordinator.start() == ScriptWrongState );
	SIR_TEST_CHECK( transport.nStarts == 1 );
	const SIRScriptOptimizationRequest first = optimizerTestRequest( 1, registry.schemaFingerprint() );
	SIRScriptOptimizationJobHandle hBad = {};
	SIRScriptOptimizationRequest invalid = first;
	invalid.nJobId = 100;
	SIR_TEST_CHECK( coordinator.submit( invalid, true, &hBad ) == ScriptInvalidArgument );
	invalid = first;
	invalid.nInputBytes = 0;
	SIR_TEST_CHECK( coordinator.submit( invalid, true, &hBad ) == ScriptInvalidArgument );

	// Queue cancellation never dispatches to the transport.
	SIRScriptOptimizationJobHandle hQueued = {};
	SIR_TEST_CHECK( coordinator.submit( first, true, &hQueued ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.cancel( hQueued ) == ScriptOk );
	SIRScriptOptimizationJobInfo info = {};
	SIR_TEST_CHECK( coordinator.query( hQueued, &info ) == ScriptOk && info.eState == ScriptJobCanceled );
	SIR_TEST_CHECK( coordinator.release( hQueued ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hQueued, &info ) == ScriptInvalidHandle );

	SIRScriptOptimizationJobHandle hFirst = {};
	SIR_TEST_CHECK( coordinator.submit( first, true, &hFirst ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hFirst, &info ) == ScriptOk && info.eState == ScriptJobQueued );
	SIR_TEST_CHECK( coordinator.release( hFirst ) == ScriptWrongState );
	SIRScriptOptimizationPumpStats stats = {};
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptOk );
	SIR_TEST_CHECK( stats.nSent == 1 && stats.nCompleted == 1 && stats.nReceived == 1 );
	SIR_TEST_CHECK( transport.eReentrant == ScriptBusy );
	SIR_TEST_CHECK( coordinator.query( hFirst, &info ) == ScriptOk && info.eState == ScriptJobCompleted );
	SIR_TEST_CHECK( info.code.nSlot != 0 && info.entry.nSlot != 0 );
	const SIRScriptCodeHandle codeFirst = info.code;
	const SIRScriptCachedEntryHandle entryFirst = info.entry;
	SIR_TEST_CHECK( coordinator.cancel( hFirst ) == ScriptWrongState );
	uint64_t nActive = 0;
	SIR_TEST_CHECK( manager.activeRevision( 1, 22, &nActive ) == ScriptOk && nActive == 1 );
	SIR_TEST_CHECK( coordinator.release( hFirst ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hFirst, &info ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( memory.nLive == 1 && memory.eReentrant == ScriptBusy );

	// An already loaded revision stays pinned while a new one is activated.
	const SIRScriptProgramSourceAPI runtimeSource = manager.makeProgramSourceAPI();
	SIRScriptProgramView view = {};
	uint64_t nOldLease = 0;
	SIR_TEST_CHECK( runtimeSource.pAcquire( runtimeSource.pUser, 1, 22, 1, &view, &nOldLease ) == ScriptOk );
	SIR_TEST_CHECK( nOldLease != 0 && view.nBytes == 256 && ( ( const uint8_t * )view.pData )[0] == 1 );
	SIRScriptOptimizationJobHandle hSecond = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 2, registry.schemaFingerprint() ), true, &hSecond ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptOk && stats.nCompleted == 1 );
	SIR_TEST_CHECK( manager.activeRevision( 1, 22, &nActive ) == ScriptOk && nActive == 2 );
	SIR_TEST_CHECK( ( ( const uint8_t * )view.pData )[0] == 1 );
	runtimeSource.pRelease( runtimeSource.pUser, nOldLease );
	SIR_TEST_CHECK( memory.nLive == 1 );
	SIR_TEST_CHECK( source.unregisterArtifact( entryFirst ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.release( hSecond ) == ScriptOk );

	// Wrong binding schema forces provider acquisition rollback.
	SIRScriptOptimizationJobHandle hMismatch = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 3, registry.schemaFingerprint() + 1 ), true, &hMismatch ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptOk && stats.nFailed == 1 );
	SIR_TEST_CHECK( coordinator.query( hMismatch, &info ) == ScriptOk && info.eState == ScriptJobFailed &&
	                info.eResult == ScriptTypeMismatch );
	SIR_TEST_CHECK( source.stats().nRegisteredArtifacts == 1 );
	SIR_TEST_CHECK( coordinator.release( hMismatch ) == ScriptOk );

	// Dispatched cancellation is a tombstone until the worker reply arrives.
	transport.bDeliver = false;
	SIRScriptOptimizationJobHandle hCanceled = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 4, registry.schemaFingerprint() ), true, &hCanceled ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptOk && stats.nSent == 1 );
	SIR_TEST_CHECK( coordinator.cancel( hCanceled ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.release( hCanceled ) == ScriptWrongState );
	transport.bDeliver = true;
	SIR_TEST_CHECK( coordinator.pump( 0, 1, &stats ) == ScriptOk && stats.nIgnoredCanceled == 1 );
	SIR_TEST_CHECK( coordinator.release( hCanceled ) == ScriptOk );
	SIR_TEST_CHECK( source.stats().nRegisteredArtifacts == 1 );

	SIR_TEST_CHECK( coordinator.shutdown() == ScriptOk );
	SIR_TEST_CHECK( transport.nStops == 1 );
	SIR_TEST_CHECK( manager.retire( codeFirst ) == ScriptInvalidHandle );
	// Find the currently active revision's code handle from the prior reply.
	// The code manager owns it independently of the completed job record.
	SIR_TEST_CHECK( manager.shutdown() == ScriptOk );
	SIR_TEST_CHECK( source.shutdown() == ScriptOk );
	SIR_TEST_CHECK( memory.nLive == 0 && memory.nAcquired == memory.nReleased );
	SIR_TEST_CHECK( std::filesystem::remove_all( root ) >= 1 );
	return true;
}

static bool testFailureAndCapacity( void )
{
	const std::filesystem::path root =
	    std::filesystem::temp_directory_path() /
	    ( "sir-optimizer-errors-" + std::to_string( std::chrono::steady_clock::now().time_since_epoch().count() ) );
	SIR_TEST_CHECK( std::filesystem::create_directory( root ) );
	SIRScriptArtifactCache cache;
	SIR_TEST_CHECK( cache.configure( root.string().c_str(), 1024 ) == ScriptOk );
	SIRScriptBindingRegistry registry;
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIROptimizerTestMemory memory = {};
	SIRScriptPayloadAllocatorAPI allocator = {
	    SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION, &memory, 1024, 64, optimizerTestAllocate, optimizerTestFree };
	SIRScriptCachedProgramSource source;
	SIR_TEST_CHECK( source.configure( &cache, allocator, 1024 ) == ScriptOk );
	SIRScriptCodeManager manager( &registry );
	SIR_TEST_CHECK( manager.configure( 88, source.makeProgramSourceAPI() ) == ScriptOk );
	SIROptimizerTestTransport transport = {};
	transport.pCache = &cache;
	transport.bDeliver = false;
	SIRScriptOptimizationCoordinator coordinator;
	SIR_TEST_CHECK( coordinator.configure( optimizerTestAPI( &transport ), &source, &manager ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );

	// Saturation is deterministic and recovery requires releasing a terminal job.
	SIRScriptOptimizationJobHandle handles[64] = {};
	for ( uint32_t i = 0; i < 64; ++i ) {
		SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( i + 1, registry.schemaFingerprint() ), false, &handles[i] ) ==
		                ScriptOk );
	}
	SIRScriptOptimizationJobHandle nExtra = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 65, registry.schemaFingerprint() ), false, &nExtra ) ==
	                ScriptCapacityExceeded );
	for ( uint32_t i = 0; i < 64; ++i ) {
		SIR_TEST_CHECK( coordinator.cancel( handles[i] ) == ScriptOk );
		SIR_TEST_CHECK( coordinator.release( handles[i] ) == ScriptOk );
	}
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 65, registry.schemaFingerprint() ), false, &nExtra ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( handles[0], nullptr ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( coordinator.cancel( handles[0] ) == ScriptInvalidHandle );
	SIRScriptOptimizationPumpStats stats = {};
	transport.bCorrupt = true;
	transport.bDeliver = true;
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptTypeMismatch );
	SIRScriptOptimizationJobInfo info = {};
	SIR_TEST_CHECK( coordinator.query( nExtra, &info ) == ScriptOk && info.eState == ScriptJobFailed );
	SIR_TEST_CHECK( coordinator.release( nExtra ) == ScriptOk );
	SIR_TEST_CHECK( transport.nStops == 1 );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptWrongState );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );
	transport.bCorrupt = false;
	transport.bSendFail = true;
	SIRScriptOptimizationJobHandle hSendFail = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 70, registry.schemaFingerprint() ), false, &hSendFail ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptBackendFailure );
	transport.bSendFail = false;
	SIR_TEST_CHECK( coordinator.query( hSendFail, &info ) == ScriptOk && info.eState == ScriptJobQueued );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );
	transport.bReceiveFail = true;
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptBackendFailure );
	SIR_TEST_CHECK( coordinator.query( hSendFail, &info ) == ScriptOk && info.eState == ScriptJobFailed );
	SIR_TEST_CHECK( coordinator.release( hSendFail ) == ScriptOk );
	transport.bReceiveFail = false;
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );
	transport.bReturnBackendFailure = true;
	SIRScriptOptimizationJobHandle hWorkerFailure = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 71, registry.schemaFingerprint() ), false, &hWorkerFailure ) ==
	                ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptOk && stats.nFailed == 1 );
	SIR_TEST_CHECK( coordinator.query( hWorkerFailure, &info ) == ScriptOk && info.eResult == ScriptBackendFailure );
	SIR_TEST_CHECK( coordinator.release( hWorkerFailure ) == ScriptOk );

	// Per-pump send budget is Fifo; an external watchdog can fail in-flight
	// work without losing queued jobs or retaining canceled tombstones.
	transport.bReturnBackendFailure = false;
	transport.bDeliver = false;
	SIRScriptOptimizationJobHandle hInflight = {};
	SIRScriptOptimizationJobHandle hPending = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 72, registry.schemaFingerprint() ), false, &hInflight ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 73, registry.schemaFingerprint() ), false, &hPending ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 0, &stats ) == ScriptOk && stats.nSent == 1 );
	SIR_TEST_CHECK( coordinator.query( hInflight, &info ) == ScriptOk && info.eState == ScriptJobInFlight );
	SIR_TEST_CHECK( coordinator.query( hPending, &info ) == ScriptOk && info.eState == ScriptJobQueued );
	SIR_TEST_CHECK( coordinator.cancel( hInflight ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.workerFailed() == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hInflight, &info ) == ScriptOk && info.eState == ScriptJobCanceled &&
	                !info.bAwaitingReply );
	SIR_TEST_CHECK( coordinator.release( hInflight ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.cancel( hPending ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.release( hPending ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );

	// A failed in-flight compile is explicitly reissued with a fresh wire ID.
	transport.bReturnBackendFailure = true;
	transport.bDeliver = false;
	SIRScriptOptimizationJobHandle hRetry = {};
	SIR_TEST_CHECK( coordinator.submit( optimizerTestRequest( 74, registry.schemaFingerprint() ), false, &hRetry ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 0, &stats ) == ScriptOk && stats.nSent == 1 );
	SIR_TEST_CHECK( coordinator.query( hRetry, &info ) == ScriptOk && info.eState == ScriptJobInFlight );
	const uint64_t nOldJobId = info.nJobId;
	SIR_TEST_CHECK( coordinator.retryFailed( hRetry ) == ScriptWrongState );
	SIR_TEST_CHECK( coordinator.workerFailed() == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hRetry, &info ) == ScriptOk && info.eState == ScriptJobFailed &&
	                info.eResult == ScriptBackendFailure && !info.bAwaitingReply );
	SIR_TEST_CHECK( coordinator.retryFailed( { 0, 0 } ) == ScriptInvalidHandle );
	sirScriptResult_t eRetryThread = ScriptOk;
	std::thread retryThread( [&]() { eRetryThread = coordinator.retryFailed( hRetry ); } );
	retryThread.join();
	SIR_TEST_CHECK( eRetryThread == ScriptBusy );
	SIR_TEST_CHECK( coordinator.retryFailed( hRetry ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hRetry, &info ) == ScriptOk && info.eState == ScriptJobQueued &&
	                info.nJobId > nOldJobId && !info.bAwaitingReply );
	SIR_TEST_CHECK( coordinator.retryFailed( hRetry ) == ScriptWrongState );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 0, &stats ) == ScriptOk && stats.nSent == 1 );

	// Even a correctly encoded late reply from the old worker is rejected.
	SIRScriptOptimizationReply staleReply = {};
	staleReply.nJobId = nOldJobId;
	staleReply.eResult = ScriptBackendFailure;
	SIR_TEST_CHECK( SIRScriptOptimizationProtocol::encodeReply( staleReply, transport.szPending[transport.nFront] ) == ScriptOk );
	transport.bDeliver = true;
	SIR_TEST_CHECK( coordinator.pump( 0, 1, &stats ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( coordinator.query( hRetry, &info ) == ScriptOk && info.eState == ScriptJobFailed );
	SIR_TEST_CHECK( coordinator.retryFailed( hRetry ) == ScriptOk );
	SIR_TEST_CHECK( coordinator.query( hRetry, &info ) == ScriptOk && info.nJobId > nOldJobId + 1 );
	SIR_TEST_CHECK( coordinator.start() == ScriptOk );
	SIR_TEST_CHECK( coordinator.pump( 1, 1, &stats ) == ScriptOk && stats.nFailed == 1 );
	SIR_TEST_CHECK( coordinator.query( hRetry, &info ) == ScriptOk && info.eState == ScriptJobFailed &&
	                info.eResult == ScriptBackendFailure );
	SIR_TEST_CHECK( coordinator.release( hRetry ) == ScriptOk );

	SIRScriptOptimizationJobHandle hThread = {};
	sirScriptResult_t eWrongThread = ScriptOk;
	std::thread thread(
	    [&]() { eWrongThread = coordinator.submit( optimizerTestRequest( 72, registry.schemaFingerprint() ), false, &hThread ); } );
	thread.join();
	SIR_TEST_CHECK( eWrongThread == ScriptBusy );
	SIR_TEST_CHECK( coordinator.shutdown() == ScriptOk );
	SIR_TEST_CHECK( source.shutdown() == ScriptOk );
	SIR_TEST_CHECK( manager.shutdown() == ScriptOk );
	SIR_TEST_CHECK( memory.nLive == 0 );
	SIR_TEST_CHECK( std::filesystem::remove_all( root ) >= 1 );
	return true;
}

int main( void )
{
	if ( !testLifecycleAndRollback() || !testFailureAndCapacity() ) {
		return 1;
	}
	puts( "scripting optimization coordinator: PASS" );
	return 0;
}
