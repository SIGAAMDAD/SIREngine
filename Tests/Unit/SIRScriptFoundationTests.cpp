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

#include <Scripting/Core/SIRScriptBindingRegistry.h>
#include <Scripting/Core/SIRScriptRuntime.h>
#include <Scripting/Core/SIRScriptIngress.h>
#include <Scripting/Core/SIRScriptServer.h>

#include <stdio.h>
#include <new>
#include <string.h>
#include <thread>
#include <atomic>

#define SIR_TEST_CHECK( condition )                                                                                                        \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRScriptTestProgramSource
{
	uint64_t nPayload;
	uint32_t nAcquires;
	uint32_t nReleases;
	uint32_t nActive;
	bool bFailNextAcquire;
	bool bBadRevision;
	bool bBadAlignment;
	bool bZeroToken;
};
static sirScriptResult_t testAcquireProgram( void *pContext, uint64_t, uint64_t nProgramId, uint64_t nRevision,
                                             SIRScriptProgramView *pView, uint64_t *pToken ) noexcept
{
	SIRScriptTestProgramSource *pSource = ( SIRScriptTestProgramSource * )pContext;
	++pSource->nAcquires;
	if ( pSource->bFailNextAcquire ) {
		pSource->bFailNextAcquire = false;
		return ScriptNotFound;
	}
	pView->nProgramId = nProgramId;
	pView->nRevision = pSource->bBadRevision ? nRevision + 1 : nRevision;
	pView->nFormatId = 100;
	pView->pData = &pSource->nPayload;
	pView->nBytes = sizeof( pSource->nPayload );
	pView->nAlignment = pSource->bBadAlignment ? 3 : alignof( uint64_t );
	*pToken = pSource->bZeroToken ? 0 : pSource->nAcquires;
	if ( *pToken != 0 ) {
		++pSource->nActive;
	}
	return ScriptOk;
}

static void testReleaseProgram( void *pContext, uint64_t ) noexcept
{
	SIRScriptTestProgramSource *pSource = ( SIRScriptTestProgramSource * )pContext;
	++pSource->nReleases;
	--pSource->nActive;
}

static SIRScriptProgramSourceAPI testProgramSourceAPI( SIRScriptTestProgramSource *pSource ) noexcept
{
	SIRScriptProgramSourceAPI api = {};
	api.nABIRevision = SIR_SCRIPT_PROGRAM_SOURCE_ABI_REVISION;
	api.pUser = pSource;
	api.pAcquire = testAcquireProgram;
	api.pRelease = testReleaseProgram;
	return api;
}

struct SIRScriptTestBackend
{
	uint32_t nStarts;
	uint32_t nStops;
	uint32_t nLoads;
	uint32_t nUnloads;
	uint32_t nCreates;
	uint32_t nInitializes;
	uint32_t nShutdowns;
	uint32_t nDestroys;
	uint32_t nInvokes;
	uint32_t nLastEvent;
	uint32_t nLargeMarker;
	uint32_t nPayloadsAtInvoke;
	uint64_t nEventSum;
	bool bPostFromInvoke;
	bool bWrongInvokeThread;
	std::thread::id ownerThread;
	sirScriptResult_t eReentrantStatus;
	bool bFailNextInit;
	bool bFailNextLoad;
	bool bBadProgramView;
	uint32_t nActiveLeasesAtUnload;
	SIRScriptTestProgramSource *pSource;
	SIRScriptRuntime *pRuntime;
	SIRScriptSubscriptionHandle subscription;
	SIRScriptInstanceHandle scheduledInstance;
	SIRScriptTaskHandle taskToCancel;
	SIRScriptTaskHandle taskSpawned;
	sirScriptResult_t eCancelStatus;
	sirScriptResult_t eEnqueueStatus;
	sirScriptResult_t eShutdownEnqueueStatus;
	bool bEnqueueDuringShutdown;
};
static sirScriptResult_t testStart( void *pContext ) noexcept
{
	SIRScriptTestBackend *pBackend = ( SIRScriptTestBackend * )pContext;
	++pBackend->nStarts;
	if ( pBackend->pRuntime != nullptr ) {
		pBackend->eReentrantStatus = pBackend->pRuntime->startBackend( 1 );
	}
	return ScriptOk;
}

static void testStop( void *pContext ) noexcept
{
	++( ( SIRScriptTestBackend * )pContext )->nStops;
}

static sirScriptResult_t testLoad( void *pContext, SIRScriptProgramView view, uint64_t *pToken ) noexcept
{
	SIRScriptTestBackend *pBackend = ( SIRScriptTestBackend * )pContext;
	++pBackend->nLoads;
	if ( view.nFormatId != 100 || view.nBytes != sizeof( uint64_t ) || view.pData == nullptr ) {
		pBackend->bBadProgramView = true;
		return ScriptTypeMismatch;
	}
	if ( pBackend->bFailNextLoad ) {
		pBackend->bFailNextLoad = false;
		return ScriptBackendFailure;
	}
	*pToken = view.nProgramId ^ ( view.nRevision << 32 );
	return ScriptOk;
}

static void testUnload( void *pContext, uint64_t ) noexcept
{
	SIRScriptTestBackend *pBackend = ( SIRScriptTestBackend * )pContext;
	++pBackend->nUnloads;
	if ( pBackend->pSource != nullptr ) {
		pBackend->nActiveLeasesAtUnload = pBackend->pSource->nActive;
	}
}

static sirScriptResult_t testCreate( void *pContext, uint64_t, uint64_t nOwner, uint64_t *pToken ) noexcept
{
	++( ( SIRScriptTestBackend * )pContext )->nCreates;
	*pToken = nOwner;
	return ScriptOk;
}

static sirScriptResult_t testInitialize( void *pContext, uint64_t ) noexcept
{
	SIRScriptTestBackend *pBackend = ( SIRScriptTestBackend * )pContext;
	++pBackend->nInitializes;
	if ( pBackend->bFailNextInit ) {
		pBackend->bFailNextInit = false;
		return ScriptBackendFailure;
	}
	return ScriptOk;
}

static void testShutdown( void *pContext, uint64_t ) noexcept
{
	SIRScriptTestBackend *pBackend = ( SIRScriptTestBackend * )pContext;
	++pBackend->nShutdowns;
	if ( pBackend->bEnqueueDuringShutdown && pBackend->pRuntime != nullptr ) {
		uint32_t nValue = 99;
		SIRScriptTaskHandle task = {};
		pBackend->eShutdownEnqueueStatus = pBackend->pRuntime->enqueueEvent( 25, { &nValue, 4, 4 }, ScriptPhaseEarly, &task );
	}
}

static void testDestroy( void *pContext, uint64_t ) noexcept
{
	++( ( SIRScriptTestBackend * )pContext )->nDestroys;
}

static sirScriptResult_t testInvoke( void *pContext, const SIRScriptInvokeRequest *pRequest ) noexcept
{
	if ( pRequest == nullptr ) {
		return ScriptInvalidArgument;
	}
	const uint64_t nMethod = pRequest->nMethodId;
	const SIRScriptReadFrame arguments = pRequest->arguments;
	SIRScriptTestBackend *pBackend = ( SIRScriptTestBackend * )pContext;
	++pBackend->nInvokes;
	if ( nMethod == 77 && arguments.nBytes == sizeof( uint32_t ) ) {
		pBackend->nLastEvent = *( const uint32_t * )arguments.pData;
		// Disposing a subscription while dispatching must suppress later events.
		if ( pBackend->pRuntime != nullptr && pBackend->subscription.nSlot != 0 ) {
			pBackend->pRuntime->unsubscribe( pBackend->subscription );
			pBackend->subscription = {};
		}
	}
	if ( nMethod == 91 && arguments.nBytes == 512 ) {
		pBackend->nLargeMarker = ( ( const unsigned char * )arguments.pData )[400];
		if ( pBackend->pRuntime != nullptr ) {
			pBackend->nPayloadsAtInvoke = pBackend->pRuntime->queryMemoryFootprint().nLiveExternalPayloads;
		}
	}
	if ( nMethod == 90 ) {
		return ScriptBackendFailure;
	}
	if ( nMethod == 88 && arguments.nBytes == sizeof( uint32_t ) ) {
		pBackend->nLastEvent = *( const uint32_t * )arguments.pData;
		pBackend->nEventSum += pBackend->nLastEvent;
		if ( pBackend->ownerThread != std::thread::id{} && std::this_thread::get_id() != pBackend->ownerThread ) {
			pBackend->bWrongInvokeThread = true;
		}
		if ( pBackend->bPostFromInvoke && pBackend->pRuntime != nullptr ) {
			pBackend->bPostFromInvoke = false;
			uint32_t nFollowup = 777;
			pBackend->eEnqueueStatus = pBackend->pRuntime->postEvent( 25, { &nFollowup, 4, 4 }, ScriptPhaseEarly );
		}
	}
	if ( nMethod == 89 && pBackend->pRuntime != nullptr ) {
		pBackend->eCancelStatus = pBackend->pRuntime->cancelScheduled( pBackend->taskToCancel );
		uint32_t nFollowup = 9001;
		pBackend->eEnqueueStatus = pBackend->pRuntime->enqueueEvent( 25, { &nFollowup, sizeof( nFollowup ), alignof( uint32_t ) },
		                                                             ScriptPhaseEarly, &pBackend->taskSpawned );
	}
	return ScriptOk;
}

static SIRScriptBackendAPI testBackendAPI( SIRScriptTestBackend *pBackend ) noexcept
{
	SIRScriptBackendAPI api = {};
	api.nABIRevision = SIR_SCRIPT_BACKEND_ABI_REVISION;
	api.pUser = pBackend;
	api.pStart = testStart;
	api.pStop = testStop;
	api.pLoadProgram = testLoad;
	api.pUnloadProgram = testUnload;
	api.pCreateInstance = testCreate;
	api.pInitializeInstance = testInitialize;
	api.pShutdownInstance = testShutdown;
	api.pDestroyInstance = testDestroy;
	api.pInvoke = testInvoke;
	return api;
}

static sirScriptResult_t testNative( void *, SIRScriptReadFrame arguments, SIRScriptWriteFrame result ) noexcept
{
	*( uint32_t * )result.pData = *( const uint32_t * )arguments.pData + 4;
	return ScriptOk;
}

static bool testBindings( void ) noexcept
{
	SIRScriptBindingRegistry registry;
	const SIRScriptTypeDescriptor type = { 10, sizeof( uint32_t ), alignof( uint32_t ),
	                                         ScriptTypePlainBytes | ScriptTypeNoPointers };
	const SIRScriptFunctionDescriptor function = { 11, 12, 10, 10, 0, 1 };
	SIR_TEST_CHECK( registry.registerType( type ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( type ) == ScriptDuplicate );
	SIR_TEST_CHECK( registry.registerType( { 99, 8, 3, 0 } ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( registry.registerType( { 99, 8, 8, 0x80000000U } ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( registry.registerType( { 99, 3, 4, 0 } ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( registry.registerFunction( function, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerFunction( function, testNative, nullptr ) == ScriptDuplicate );
	SIR_TEST_CHECK( registry.registerEvent( { 25, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 30, 4, 4, 0 } ) == ScriptWrongState );
	SIR_TEST_CHECK( registry.publish() == ScriptWrongState );

	uint32_t nArgument = 15;
	uint32_t nResult = 0;
	const SIRScriptReadFrame arguments = { &nArgument, sizeof( nArgument ), alignof( uint32_t ) };
	const SIRScriptWriteFrame result = { &nResult, sizeof( nResult ), alignof( uint32_t ) };
	SIR_TEST_CHECK( registry.invokeNative( { 11, 12, 1, arguments, result } ) == ScriptOk );
	SIR_TEST_CHECK( nResult == 19 );
	SIR_TEST_CHECK( registry.invokeNative( { 11, 55, 1, arguments, result } ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( registry.invokeNative( { 11, 12, 2, arguments, result } ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( registry.invokeNative( { 11, 12, 1, { nullptr, 4, 4 }, result } ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( registry.invokeNative( { 11, 12, 1, { &nArgument, 8, 4 }, result } ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( registry.validateEvent( 25, arguments ) == ScriptOk );
	SIR_TEST_CHECK( registry.validateEvent( 25, { nullptr, 0, 1 } ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( registry.validateEvent( 26, arguments ) == ScriptNotFound );
	return true;
}

static bool testSchemaFingerprint( void ) noexcept
{
	SIRScriptBindingRegistry first;
	SIRScriptBindingRegistry second;
	SIRScriptBindingRegistry changed;
	SIR_TEST_CHECK( first.schemaFingerprint() == 0 );
	SIRScriptBindingRegistry *szRegistries[] = { &first, &second, &changed };
	for ( SIRScriptBindingRegistry *pRegistry : szRegistries ) {
		SIR_TEST_CHECK( pRegistry->registerType( { 10, 4, 4, ScriptTypePlainBytes | ScriptTypeNoPointers } ) ==
		                ScriptOk );
	}
	SIR_TEST_CHECK( first.registerType( { 20, 8, 8, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( second.registerType( { 20, 8, 8, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( changed.registerType( { 20, 8, 8, ScriptTypePlainBytes } ) == ScriptOk );
	SIR_TEST_CHECK( first.registerFunction( { 101, 201, 10, 20, 0, 1 }, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( first.registerFunction( { 201, 301, 20, 10, 1, 2 }, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( second.registerFunction( { 201, 301, 20, 10, 1, 2 }, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( second.registerFunction( { 101, 201, 10, 20, 0, 1 }, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( changed.registerFunction( { 101, 201, 10, 20, 0, 1 }, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( changed.registerFunction( { 201, 301, 20, 10, 1, 2 }, testNative, nullptr ) == ScriptOk );
	SIR_TEST_CHECK( first.registerEvent( { 25, 20 } ) == ScriptOk );
	SIR_TEST_CHECK( first.registerEvent( { 26, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( second.registerEvent( { 26, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( second.registerEvent( { 25, 20 } ) == ScriptOk );
	SIR_TEST_CHECK( changed.registerEvent( { 25, 20 } ) == ScriptOk );
	SIR_TEST_CHECK( changed.registerEvent( { 26, 10 } ) == ScriptOk );
	for ( SIRScriptBindingRegistry *pRegistry : szRegistries ) {
		SIR_TEST_CHECK( pRegistry->publish() == ScriptOk );
	}
	SIR_TEST_CHECK( first.schemaFingerprint() != 0 );
	SIR_TEST_CHECK( first.schemaFingerprint() == second.schemaFingerprint() );
	SIR_TEST_CHECK( first.schemaFingerprint() != changed.schemaFingerprint() );
	return true;
}

static bool testRuntime( void ) noexcept
{
	SIRScriptServer server;
	SIRScriptTestProgramSource source = {};
	source.nPayload = 0x123456789ABCDEF0ULL;
	SIR_TEST_CHECK( server.runtime().setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );
	SIRScriptBindingRegistry& registry = server.bindings();
	SIR_TEST_CHECK( registry.registerType( { 10, sizeof( uint32_t ), alignof( uint32_t ),
	                                         ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 25, 10 } ) == ScriptOk );
	SIRScriptRuntime& runtime = server.runtime();
	SIRScriptTestBackend backend = {};
	backend.pRuntime = &runtime;
	const SIRScriptBackendAPI api = testBackendAPI( &backend );
	SIRScriptBackendAPI mismatched = api;
	mismatched.nABIRevision = 999;
	SIR_TEST_CHECK( runtime.registerBackend( 1, mismatched ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( runtime.registerBackend( 1, api ) == ScriptOk );
	SIR_TEST_CHECK( runtime.registerBackend( 1, api ) == ScriptDuplicate );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptWrongState );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptOk );
	SIR_TEST_CHECK( backend.eReentrantStatus == ScriptBusy );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptWrongState );
	SIR_TEST_CHECK( runtime.unregisterBackend( 1 ) == ScriptBusy );

	SIRScriptProgramHandle program = {};
	SIR_TEST_CHECK( runtime.loadProgram( 1, 123, 1, &program ) == ScriptOk );
	SIR_TEST_CHECK( program.nSlot != 0 && program.nGeneration != 0 );
	SIR_TEST_CHECK( runtime.loadProgram( 1, 123, 1, &program ) == ScriptDuplicate );
	SIR_TEST_CHECK( runtime.createInstance( program, 99, nullptr ) == ScriptInvalidArgument );

	backend.bFailNextInit = true;
	SIRScriptInstanceHandle failed = {};
	SIR_TEST_CHECK( runtime.createInstance( program, 99, &failed ) == ScriptBackendFailure );
	SIR_TEST_CHECK( backend.nDestroys == 1 && backend.nShutdowns == 0 );
	SIR_TEST_CHECK( failed.nSlot == 0 );

	SIRScriptInstanceHandle instance = {};
	SIR_TEST_CHECK( runtime.createInstance( program, 99, &instance ) == ScriptOk );
	SIR_TEST_CHECK( instance.nSlot != 0 );
	SIR_TEST_CHECK( runtime.unloadProgram( program ) == ScriptBusy );
	SIR_TEST_CHECK( runtime.stopBackend( 1 ) == ScriptBusy );

	SIRScriptSubscriptionHandle subscription = {};
	SIR_TEST_CHECK( runtime.subscribe( instance, 999, 77, &subscription ) == ScriptNotFound );
	SIR_TEST_CHECK( runtime.subscribe( instance, 25, 77, &subscription ) == ScriptOk );
	SIR_TEST_CHECK( runtime.subscribe( instance, 25, 77, &backend.subscription ) == ScriptDuplicate );
	backend.subscription = subscription;
	uint32_t nValue = 314;
	SIR_TEST_CHECK( runtime.publishEvent( 25, { &nValue, 4, 4 } ) == ScriptOk );
	SIR_TEST_CHECK( backend.nInvokes == 1 && backend.nLastEvent == 314 );
	SIR_TEST_CHECK( runtime.publishEvent( 25, { &nValue, 4, 4 } ) == ScriptOk );
	SIR_TEST_CHECK( backend.nInvokes == 1 );
	SIR_TEST_CHECK( runtime.unsubscribe( subscription ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.publishEvent( 25, { nullptr, 0, 1 } ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( runtime.invoke( instance, 1234, { nullptr, 4, 4 }, { nullptr, 0, 1 } ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( runtime.invoke( instance, 1234, { nullptr, 0, 1 }, { nullptr, 0, 1 } ) == ScriptOk );
	SIR_TEST_CHECK( runtime.destroyInstance( instance ) == ScriptOk );
	SIR_TEST_CHECK( backend.nShutdowns == 1 && backend.nDestroys == 2 );
	SIR_TEST_CHECK( runtime.destroyInstance( instance ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.invoke( instance, 1234, {}, {} ) == ScriptInvalidHandle );

	SIRScriptInstanceHandle reused = {};
	SIR_TEST_CHECK( runtime.createInstance( program, 101, &reused ) == ScriptOk );
	SIR_TEST_CHECK( reused.nSlot == instance.nSlot && reused.nGeneration != instance.nGeneration );
	SIR_TEST_CHECK( runtime.destroyInstance( reused ) == ScriptOk );
	const SIRScriptProgramHandle oldProgram = program;
	SIR_TEST_CHECK( runtime.unloadProgram( program ) == ScriptOk );
	SIR_TEST_CHECK( runtime.unloadProgram( oldProgram ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.stopBackend( 1 ) == ScriptOk );
	SIR_TEST_CHECK( backend.nStarts == 1 && backend.nStops == 1 );
	SIR_TEST_CHECK( backend.nLoads == 1 && backend.nUnloads == 1 );
	SIR_TEST_CHECK( runtime.unregisterBackend( 1 ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptNotFound );
	return true;
}

static bool testScheduler( void ) noexcept
{
	SIRScriptServer server;
	SIRScriptTestProgramSource source = {};
	source.nPayload = 0x123456789ABCDEF0ULL;
	SIR_TEST_CHECK( server.runtime().setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );
	SIRScriptBindingRegistry& registry = server.bindings();
	SIRScriptRuntime& runtime = server.runtime();
	SIR_TEST_CHECK( registry.registerType( { 10, 4, 4, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 11, 512, 16, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 12, 128, 128, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 25, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 26, 11 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 27, 12 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 13, 8, 8, 0 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 28, 13 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );

	SIRScriptTestBackend backend = {};
	backend.pRuntime = &runtime;
	SIR_TEST_CHECK( runtime.registerBackend( 1, testBackendAPI( &backend ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptOk );
	SIRScriptProgramHandle program = {};
	SIRScriptInstanceHandle instance = {};
	SIR_TEST_CHECK( runtime.loadProgram( 1, 123, 1, &program ) == ScriptOk );
	SIR_TEST_CHECK( runtime.createInstance( program, 101, &instance ) == ScriptOk );
	backend.scheduledInstance = instance;
	SIRScriptSubscriptionHandle subscription = {};
	SIR_TEST_CHECK( runtime.subscribe( instance, 25, 88, &subscription ) == ScriptOk );

	uint32_t nValue = 400;
	SIRScriptTaskHandle first = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 25, { &nValue, 4, 4 }, ScriptPhaseEarly, &first ) == ScriptOk );
	nValue = 0;
	uint32_t nProcessed = 0;
	uint32_t nStale = 0;
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseEarly ) == 1 );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 0, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 0 && runtime.pendingCount( ScriptPhaseEarly ) == 1 );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 1, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && nStale == 0 && backend.nLastEvent == 400 );
	SIR_TEST_CHECK( runtime.cancelScheduled( first ) == ScriptInvalidHandle );

	uint32_t nLate = 777;
	SIRScriptTaskHandle late = {};
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nLate, 4, 4 }, ScriptPhaseLate, &late ) == ScriptOk );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 20, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 0 );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseLate, 20, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && backend.nLastEvent == 777 );
	SIR_TEST_CHECK( runtime.cancelScheduled( late ) == ScriptInvalidHandle );

	uint32_t nMethodArg = 500;
	SIRScriptTaskHandle trigger = {};
	SIRScriptTaskHandle victim = {};
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 89, 10, { &nMethodArg, 4, 4 }, ScriptPhaseEarly, &trigger ) == ScriptOk );
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nMethodArg, 4, 4 }, ScriptPhaseEarly, &victim ) == ScriptOk );
	backend.taskToCancel = victim;
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 20, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && nStale == 0 );
	SIR_TEST_CHECK( backend.eCancelStatus == ScriptOk && backend.eEnqueueStatus == ScriptOk );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseEarly ) == 1 );
	SIR_TEST_CHECK( backend.nLastEvent == 777 );
	SIR_TEST_CHECK( runtime.cancelScheduled( victim ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 20, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && backend.nLastEvent == 9001 );

	SIRScriptTaskHandle canceled = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 25, { &nMethodArg, 4, 4 }, ScriptPhaseLate, &canceled ) == ScriptOk );
	SIR_TEST_CHECK( runtime.cancelScheduled( canceled ) == ScriptOk );
	SIR_TEST_CHECK( runtime.cancelScheduled( canceled ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseLate ) == 0 );

	SIRScriptTaskHandle invalid = {};
	alignas( 8 ) unsigned char szUnsafe[8] = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 28, { szUnsafe, 8, 8 }, ScriptPhaseEarly, &invalid ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 13, { szUnsafe, 8, 8 }, ScriptPhaseEarly, &invalid ) ==
	                ScriptTypeMismatch );
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 0, { szUnsafe, 8, 8 }, ScriptPhaseEarly, &invalid ) ==
	                ScriptTypeMismatch );
	alignas( 16 ) unsigned char szLarge[512] = {};
	alignas( 128 ) unsigned char szWide[128] = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 26, { szLarge, 512, 16 }, ScriptPhaseEarly, &invalid ) == ScriptCapacityExceeded );
	SIR_TEST_CHECK( runtime.enqueueEvent( 27, { szWide, 128, 128 }, ScriptPhaseEarly, &invalid ) == ScriptCapacityExceeded );
	SIR_TEST_CHECK( runtime.enqueueEvent( 25, { nullptr, 4, 4 }, ScriptPhaseEarly, &invalid ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( runtime.enqueueEvent( 25, { &nMethodArg, 4, 4 }, ( sirScriptPhase_t )9, &invalid ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( runtime.pumpPhase( ( sirScriptPhase_t )9, 1, &nProcessed, &nStale ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 1, &nProcessed, &nProcessed ) == ScriptInvalidArgument );

	SIRScriptTaskHandle tasks[64] = {};
	for ( uint32_t iTask = 0; iTask < 64; ++iTask ) {
		SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nMethodArg, 4, 4 }, ScriptPhaseLate, &tasks[iTask] ) ==
		                ScriptOk );
	}
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nMethodArg, 4, 4 }, ScriptPhaseLate, &invalid ) ==
	                ScriptCapacityExceeded );
	SIR_TEST_CHECK( runtime.cancelScheduled( tasks[10] ) == ScriptOk );
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nMethodArg, 4, 4 }, ScriptPhaseLate, &invalid ) == ScriptOk );
	SIR_TEST_CHECK( invalid.nSlot == tasks[10].nSlot && invalid.nGeneration != tasks[10].nGeneration );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseLate, 64, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 64 && nStale == 0 );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseLate ) == 0 );

	SIRScriptTaskHandle failing = {};
	SIRScriptTaskHandle succeeding = {};
	uint32_t nSuccessValue = 600;
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 90, 0, { nullptr, 0, 1 }, ScriptPhaseEarly, &failing ) == ScriptOk );
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nSuccessValue, 4, 4 }, ScriptPhaseEarly, &succeeding ) ==
	                ScriptOk );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 20, &nProcessed, &nStale ) == ScriptBackendFailure );
	SIR_TEST_CHECK( nProcessed == 2 && nStale == 0 && backend.nLastEvent == 600 );

	SIRScriptTaskHandle stale = {};
	SIR_TEST_CHECK( runtime.enqueueInvoke( instance, 88, 10, { &nMethodArg, 4, 4 }, ScriptPhaseEarly, &stale ) == ScriptOk );
	SIR_TEST_CHECK( runtime.destroyInstance( instance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 2, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && nStale == 1 );
	SIR_TEST_CHECK( runtime.cancelScheduled( stale ) == ScriptInvalidHandle );

	sirScriptResult_t eFromOtherThread = ScriptOk;
	std::thread foreign( [&]() { eFromOtherThread = runtime.enqueueEvent( 25, { &nMethodArg, 4, 4 }, ScriptPhaseLate, &invalid ); } );
	foreign.join();
	SIR_TEST_CHECK( eFromOtherThread == ScriptBusy );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseLate ) == 0 );
	SIR_TEST_CHECK( runtime.unloadProgram( program ) == ScriptOk );
	SIR_TEST_CHECK( runtime.stopBackend( 1 ) == ScriptOk );
	return true;
}

static bool testShutdownAll( void ) noexcept
{
	SIRScriptServer server;
	SIRScriptTestProgramSource source = {};
	source.nPayload = 0x123456789ABCDEF0ULL;
	SIR_TEST_CHECK( server.runtime().setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );
	SIRScriptRuntime& runtime = server.runtime();
	SIRScriptBindingRegistry& registry = server.bindings();
	SIRScriptTestBackend backend = {};
	backend.pRuntime = &runtime;
	SIR_TEST_CHECK( registry.registerType( { 10, 4, 4, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 25, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	backend.bEnqueueDuringShutdown = true;
	SIR_TEST_CHECK( runtime.registerBackend( 123, testBackendAPI( &backend ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 123 ) == ScriptOk );
	SIRScriptProgramHandle program = {};
	SIRScriptInstanceHandle instance = {};
	SIRScriptSubscriptionHandle subscription = {};
	SIRScriptTaskHandle task = {};
	SIR_TEST_CHECK( runtime.loadProgram( 123, 456, 1, &program ) == ScriptOk );
	SIR_TEST_CHECK( runtime.createInstance( program, 789, &instance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.subscribe( instance, 25, 88, &subscription ) == ScriptOk );
	uint32_t nPayload = 99;
	SIR_TEST_CHECK( runtime.enqueueEvent( 25, { &nPayload, 4, 4 }, ScriptPhaseLate, &task ) == ScriptOk );
	SIR_TEST_CHECK( runtime.shutdownAll() == ScriptOk );
	SIR_TEST_CHECK( backend.nShutdowns == 1 && backend.nDestroys == 1 );
	SIR_TEST_CHECK( backend.nUnloads == 1 && backend.nStops == 1 && backend.nInvokes == 0 );
	SIR_TEST_CHECK( backend.eShutdownEnqueueStatus == ScriptBusy );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseEarly ) == 0 );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseLate ) == 0 );
	SIR_TEST_CHECK( runtime.cancelScheduled( task ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.destroyInstance( instance ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.unloadProgram( program ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.unsubscribe( subscription ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.shutdownAll() == ScriptOk );
	SIR_TEST_CHECK( backend.nStops == 1 && backend.nShutdowns == 1 );
	SIR_TEST_CHECK( runtime.unregisterBackend( 123 ) == ScriptOk );
	return true;
}

static bool testCrossBackendEvents( void ) noexcept
{
	SIRScriptServer server;
	SIRScriptTestProgramSource source = {};
	source.nPayload = 0x123456789ABCDEF0ULL;
	SIR_TEST_CHECK( server.runtime().setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );
	SIRScriptBindingRegistry& registry = server.bindings();
	SIRScriptRuntime& runtime = server.runtime();
	SIRScriptTestBackend first = {};
	SIRScriptTestBackend second = {};
	SIR_TEST_CHECK( registry.registerType( { 10, 4, 4, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 25, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIR_TEST_CHECK( runtime.registerBackend( 1, testBackendAPI( &first ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.registerBackend( 2, testBackendAPI( &second ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 2 ) == ScriptOk );
	SIRScriptProgramHandle firstProgram = {};
	SIRScriptProgramHandle secondProgram = {};
	SIRScriptInstanceHandle firstInstance = {};
	SIRScriptInstanceHandle secondInstance = {};
	SIRScriptSubscriptionHandle firstSubscription = {};
	SIRScriptSubscriptionHandle secondSubscription = {};
	SIR_TEST_CHECK( runtime.loadProgram( 1, 123, 1, &firstProgram ) == ScriptOk );
	SIR_TEST_CHECK( runtime.loadProgram( 2, 456, 1, &secondProgram ) == ScriptOk );
	SIR_TEST_CHECK( source.nActive == 2 );
	SIR_TEST_CHECK( runtime.createInstance( firstProgram, 100, &firstInstance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.createInstance( secondProgram, 200, &secondInstance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.subscribe( firstInstance, 25, 88, &firstSubscription ) == ScriptOk );
	SIR_TEST_CHECK( runtime.subscribe( secondInstance, 25, 88, &secondSubscription ) == ScriptOk );

	uint32_t nPayload = 55;
	SIRScriptTaskHandle task = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 25, { &nPayload, 4, 4 }, ScriptPhaseEarly, &task ) == ScriptOk );
	uint32_t nProcessed = 0;
	uint32_t nStale = 0;
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 1, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && nStale == 0 );
	SIR_TEST_CHECK( first.nInvokes == 1 && second.nInvokes == 1 );
	SIR_TEST_CHECK( first.nLastEvent == 55 && second.nLastEvent == 55 );

	SIR_TEST_CHECK( runtime.destroyInstance( firstInstance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.unloadProgram( firstProgram ) == ScriptOk );
	SIR_TEST_CHECK( source.nActive == 1 );
	SIR_TEST_CHECK( runtime.stopBackend( 1 ) == ScriptOk );
	nPayload = 99;
	SIR_TEST_CHECK( runtime.publishEvent( 25, { &nPayload, 4, 4 } ) == ScriptOk );
	SIR_TEST_CHECK( first.nInvokes == 1 && second.nInvokes == 2 && second.nLastEvent == 99 );
	SIR_TEST_CHECK( runtime.shutdownAll() == ScriptOk );
	SIR_TEST_CHECK( first.nStops == 1 && second.nStops == 1 );
	SIR_TEST_CHECK( first.nShutdowns == 1 && second.nShutdowns == 1 );
	SIR_TEST_CHECK( source.nActive == 0 && source.nReleases == 2 );
	return true;
}

static bool testProgramSourceLeases( void ) noexcept
{
	SIRScriptServer server;
	SIRScriptBindingRegistry& registry = server.bindings();
	SIRScriptRuntime& runtime = server.runtime();
	SIRScriptTestProgramSource source = {};
	source.nPayload = 0xCAFE1234U;
	SIRScriptTestBackend backend = {};
	backend.pSource = &source;
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIR_TEST_CHECK( runtime.registerBackend( 1, testBackendAPI( &backend ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptOk );

	SIRScriptProgramHandle program = {};
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptWrongState );
	SIRScriptProgramSourceAPI wrong = testProgramSourceAPI( &source );
	wrong.nABIRevision = 2;
	SIR_TEST_CHECK( runtime.setProgramSource( wrong ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( runtime.setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );

	source.bFailNextAcquire = true;
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptNotFound );
	SIR_TEST_CHECK( source.nActive == 0 && source.nReleases == 0 );
	source.bBadRevision = true;
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptTypeMismatch );
	source.bBadRevision = false;
	SIR_TEST_CHECK( source.nActive == 0 && source.nReleases == 1 );
	source.bBadAlignment = true;
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptTypeMismatch );
	source.bBadAlignment = false;
	SIR_TEST_CHECK( source.nActive == 0 && source.nReleases == 2 );
	source.bZeroToken = true;
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptBackendFailure );
	source.bZeroToken = false;
	SIR_TEST_CHECK( source.nActive == 0 && source.nReleases == 2 );

	backend.bFailNextLoad = true;
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptBackendFailure );
	SIR_TEST_CHECK( source.nActive == 0 && source.nReleases == 3 );
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 1, &program ) == ScriptOk );
	SIR_TEST_CHECK( !backend.bBadProgramView && source.nActive == 1 );
	SIR_TEST_CHECK( runtime.clearProgramSource() == ScriptBusy );
	SIR_TEST_CHECK( runtime.setProgramSource( testProgramSourceAPI( &source ) ) == ScriptBusy );
	SIRScriptInstanceHandle instance = {};
	SIR_TEST_CHECK( runtime.createInstance( program, 100, &instance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.unloadProgram( program ) == ScriptBusy );
	SIR_TEST_CHECK( source.nActive == 1 );
	SIR_TEST_CHECK( runtime.destroyInstance( instance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.unloadProgram( program ) == ScriptOk );
	SIR_TEST_CHECK( backend.nActiveLeasesAtUnload == 1 && source.nActive == 0 && source.nReleases == 4 );
	SIR_TEST_CHECK( runtime.clearProgramSource() == ScriptOk );
	SIR_TEST_CHECK( runtime.loadProgram( 1, 500, 2, &program ) == ScriptWrongState );
	SIR_TEST_CHECK( runtime.stopBackend( 1 ) == ScriptOk );
	return true;
}

static bool testCrossThreadIngress( void ) noexcept
{
	SIRScriptServer server;
	SIRScriptBindingRegistry& registry = server.bindings();
	SIRScriptRuntime& runtime = server.runtime();
	SIRScriptTestProgramSource source = {};
	source.nPayload = 0x789ABCDEULL;
	SIRScriptTestBackend backend = {};
	backend.ownerThread = std::this_thread::get_id();
	backend.pRuntime = &runtime;
	SIR_TEST_CHECK( registry.registerType( { 10, 4, 4, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 11, 8, 8, ScriptTypePlainBytes } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 25, 10 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 26, 11 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIR_TEST_CHECK( runtime.setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.registerBackend( 1, testBackendAPI( &backend ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptOk );
	SIRScriptProgramHandle program = {};
	SIRScriptInstanceHandle instance = {};
	SIRScriptSubscriptionHandle subscription = {};
	SIR_TEST_CHECK( runtime.loadProgram( 1, 100, 1, &program ) == ScriptOk );
	SIR_TEST_CHECK( runtime.createInstance( program, 200, &instance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.subscribe( instance, 25, 88, &subscription ) == ScriptOk );
	const SIRScriptRuntimeFootprint initial = runtime.queryMemoryFootprint();
	SIR_TEST_CHECK( initial.nRuntimeBytes >= initial.nIngressBytes + initial.nSchedulerBytes );
	SIR_TEST_CHECK( initial.nIngressBytes >= 64 * 256 && initial.nIngressCalls == 0 );

	uint64_t nPointerFrame = 0;
	SIR_TEST_CHECK( runtime.postEvent( 26, { &nPointerFrame, 8, 8 }, ScriptPhaseEarly ) == ScriptTypeMismatch );
	uint32_t nBad = 5;
	SIR_TEST_CHECK( runtime.postEvent( 25, { &nBad, 4, 4 }, ScriptPhaseCount ) == ScriptInvalidArgument );

	std::atomic<uint32_t> nProducerFailures( 0 );
	std::thread workers[4];
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		workers[iWorker] = std::thread( [&runtime, &nProducerFailures, iWorker]() {
			for ( uint32_t iEvent = 0; iEvent < 16; ++iEvent ) {
				uint32_t nValue = 1;
				const sirScriptPhase_t ePhase = iWorker % 2 == 0 ? ScriptPhaseEarly : ScriptPhaseLate;
				if ( runtime.postEvent( 25, { &nValue, 4, 4 }, ePhase ) != ScriptOk ) {
					nProducerFailures.fetch_add( 1, std::memory_order_relaxed );
				}
			}
		} );
	}
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		workers[iWorker].join();
	}
	SIR_TEST_CHECK( nProducerFailures.load() == 0 );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nIngressCalls == 64 );
	SIR_TEST_CHECK( runtime.pendingCount( ScriptPhaseEarly ) == 0 );
	uint32_t nProcessed = 0;
	SIR_TEST_CHECK( runtime.pumpIngress( ScriptPhaseEarly, 12, &nProcessed ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 12 && backend.nInvokes == 12 );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nIngressCalls == 52 );
	backend.bPostFromInvoke = true;
	SIR_TEST_CHECK( runtime.pumpIngress( ScriptPhaseEarly, 100, &nProcessed ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 20 && backend.eEnqueueStatus == ScriptOk );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nIngressCalls == 33 );
	SIR_TEST_CHECK( runtime.pumpIngress( ScriptPhaseLate, 100, &nProcessed ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 32 );
	SIR_TEST_CHECK( runtime.pumpIngress( ScriptPhaseEarly, 100, &nProcessed ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && backend.nLastEvent == 777 );
	SIR_TEST_CHECK( backend.nInvokes == 65 && backend.nEventSum == 841 && !backend.bWrongInvokeThread );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nIngressCalls == 0 );

	SIR_TEST_CHECK( runtime.shutdownAll() == ScriptOk );
	SIR_TEST_CHECK( runtime.postEvent( 25, { &nBad, 4, 4 }, ScriptPhaseEarly ) == ScriptBusy );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nIngressCalls == 0 );
	return true;
}

static bool testConcurrentIngress( void ) noexcept
{
	SIRScriptIngress ingress;
	std::atomic<uint32_t> nFinished( 0 );
	std::atomic<uint32_t> nFailures( 0 );
	std::thread workers[4];
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		workers[iWorker] = std::thread( [&ingress, &nFinished, &nFailures, iWorker]() {
			for ( uint32_t iEvent = 0; iEvent < 320; ++iEvent ) {
				SIRScriptIngressPacket packet = {};
				packet.nEventTypeId = iWorker + 1;
				packet.nBytes = sizeof( uint32_t );
				packet.nAlignment = alignof( uint32_t );
				const uint32_t nValue = iWorker * 320 + iEvent;
				memcpy( packet.szPayload, &nValue, sizeof( nValue ) );
				for ( ;; ) {
					const sirScriptResult_t eResult = ingress.tryPost( ScriptPhaseEarly, packet );
					if ( eResult == ScriptOk ) {
						break;
					}
					if ( eResult != ScriptCapacityExceeded ) {
						nFailures.fetch_add( 1, std::memory_order_relaxed );
						break;
					}
					std::this_thread::yield();
				}
			}
			nFinished.fetch_add( 1, std::memory_order_release );
		} );
	}
	uint32_t nReceived = 0;
	uint64_t nSum = 0;
	while ( nFinished.load( std::memory_order_acquire ) != 4 || ingress.pendingCount( ScriptPhaseEarly ) != 0 ) {
		const uint64_t nEnd = ingress.snapshotTail( ScriptPhaseEarly );
		for ( uint32_t iTask = 0; iTask < 32; ++iTask ) {
			SIRScriptIngressPacket packet = {};
			if ( !ingress.tryPop( ScriptPhaseEarly, nEnd, &packet ) ) {
				break;
			}
			uint32_t nValue = 0;
			memcpy( &nValue, packet.szPayload, sizeof( nValue ) );
			nSum += nValue;
			++nReceived;
		}
		std::this_thread::yield();
	}
	for ( uint32_t iWorker = 0; iWorker < 4; ++iWorker ) {
		workers[iWorker].join();
	}
	SIR_TEST_CHECK( nReceived == 1280 && nFailures.load() == 0 );
	SIR_TEST_CHECK( nSum == ( uint64_t )1279 * 1280 / 2 );
	ingress.close();
	return true;
}

static bool testIngressCapacity( void ) noexcept
{
	SIRScriptIngress ingress;
	SIRScriptIngressPacket packet = {};
	packet.nEventTypeId = 123;
	packet.nBytes = 4;
	packet.nAlignment = 4;
	for ( uint32_t iEvent = 0; iEvent < 64; ++iEvent ) {
		SIR_TEST_CHECK( ingress.tryPost( ScriptPhaseEarly, packet ) == ScriptOk );
	}
	SIR_TEST_CHECK( ingress.pendingCount( ScriptPhaseEarly ) == 64 );
	SIR_TEST_CHECK( ingress.tryPost( ScriptPhaseEarly, packet ) == ScriptCapacityExceeded );
	const uint64_t nSnapshot = ingress.snapshotTail( ScriptPhaseEarly );
	for ( uint32_t iEvent = 0; iEvent < 64; ++iEvent ) {
		SIRScriptIngressPacket read = {};
		SIR_TEST_CHECK( ingress.tryPop( ScriptPhaseEarly, nSnapshot, &read ) );
		SIR_TEST_CHECK( read.nEventTypeId == 123 );
	}
	SIR_TEST_CHECK( ingress.pendingCount( ScriptPhaseEarly ) == 0 );
	SIR_TEST_CHECK( ingress.tryPost( ScriptPhaseEarly, packet ) == ScriptOk );
	ingress.close();
	SIR_TEST_CHECK( ingress.tryPost( ScriptPhaseEarly, packet ) == ScriptBusy );
	ingress.clear();
	SIR_TEST_CHECK( ingress.pendingCount( ScriptPhaseEarly ) == 0 );
	return true;
}

struct SIRScriptTestPayloadHeap
{
	uint32_t nAllocations;
	uint32_t nReleases;
	uint32_t nLive;
	bool bRejectNext;
};
static sirScriptResult_t testAllocatePayload( void *pContext, uint32_t nBytes, uint32_t nAlignment,
                                              SIRScriptPayloadAllocation *pAllocation ) noexcept
{
	SIRScriptTestPayloadHeap *pHeap = ( SIRScriptTestPayloadHeap * )pContext;
	*pAllocation = {};
	if ( pHeap->bRejectNext ) {
		pHeap->bRejectNext = false;
		return ScriptCapacityExceeded;
	}
	void *pMemory = ::operator new( nBytes, std::align_val_t( nAlignment ), std::nothrow );
	if ( pMemory == nullptr ) {
		return ScriptCapacityExceeded;
	}
	++pHeap->nAllocations;
	++pHeap->nLive;
	pAllocation->pData = pMemory;
	pAllocation->nToken = ( ( uint64_t )nAlignment << 32 ) | pHeap->nAllocations;
	return ScriptOk;
}

static void testReleasePayload( void *pContext, SIRScriptPayloadAllocation allocation ) noexcept
{
	SIRScriptTestPayloadHeap *pHeap = ( SIRScriptTestPayloadHeap * )pContext;
	const uint32_t nAlignment = ( uint32_t )( allocation.nToken >> 32 );
	::operator delete( allocation.pData, std::align_val_t( nAlignment ) );
	++pHeap->nReleases;
	--pHeap->nLive;
}

static SIRScriptPayloadAllocatorAPI testPayloadAPI( SIRScriptTestPayloadHeap *pHeap ) noexcept
{
	return { SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION, pHeap, 1024, 256, testAllocatePayload, testReleasePayload };
}

static bool testAllocatedScheduler( void ) noexcept
{
	SIRScriptTestPayloadHeap heap = {};
	SIRScriptScheduler scheduler;
	SIRScriptScheduledCall call = {};
	call.nDispatchId = 55;
	call.nAlignment = 64;
	call.nBytes = 512;
	call.eKind = ScriptScheduledEvent;
	alignas( 64 ) unsigned char szPayload[512] = {};
	for ( uint32_t iByte = 0; iByte < sizeof( szPayload ); ++iByte ) {
		szPayload[iByte] = ( unsigned char )( iByte & 255 );
	}
	SIRScriptTaskHandle first = {};
	SIR_TEST_CHECK( scheduler.enqueue( ScriptPhaseEarly, call, szPayload, &first ) == ScriptCapacityExceeded );
	SIRScriptPayloadAllocatorAPI invalid = testPayloadAPI( &heap );
	invalid.nABIRevision = 90;
	SIR_TEST_CHECK( scheduler.setPayloadAllocator( invalid ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( scheduler.setPayloadAllocator( testPayloadAPI( &heap ) ) == ScriptOk );
	SIR_TEST_CHECK( scheduler.enqueue( ScriptPhaseEarly, call, szPayload, &first ) == ScriptOk );
	SIR_TEST_CHECK( first.nSlot != 0 && heap.nLive == 1 && scheduler.allocatedPayloadBytes() == 512 );
	SIR_TEST_CHECK( scheduler.setPayloadAllocator( {} ) == ScriptBusy );
	memset( szPayload, 0, sizeof( szPayload ) );
	SIRScriptScheduledCall transferred = {};
	SIR_TEST_CHECK( scheduler.dequeue( ScriptPhaseEarly, scheduler.lastSequence(), &transferred ) );
	SIR_TEST_CHECK( transferred.allocation.pData != nullptr && transferred.nBytes == 512 );
	SIR_TEST_CHECK( ( ( unsigned char * )transferred.allocation.pData )[129] == 129 );
	SIR_TEST_CHECK( scheduler.cancel( first ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( scheduler.livePayloadCount() == 1 );
	SIR_TEST_CHECK( scheduler.setPayloadAllocator( {} ) == ScriptBusy );
	scheduler.releasePayload( &transferred );
	SIR_TEST_CHECK( heap.nLive == 0 && scheduler.allocatedPayloadBytes() == 0 );
	SIR_TEST_CHECK( scheduler.peakPayloadBytes() == 512 );
	SIR_TEST_CHECK( scheduler.setPayloadAllocator( {} ) == ScriptOk );

	SIR_TEST_CHECK( scheduler.setPayloadAllocator( testPayloadAPI( &heap ) ) == ScriptOk );
	call.nBytes = 512;
	heap.bRejectNext = true;
	SIR_TEST_CHECK( scheduler.enqueue( ScriptPhaseEarly, call, szPayload, &first ) == ScriptCapacityExceeded );
	SIR_TEST_CHECK( scheduler.pendingCount( ScriptPhaseEarly ) == 0 && heap.nLive == 0 );
	SIR_TEST_CHECK( scheduler.enqueue( ScriptPhaseEarly, call, szPayload, &first ) == ScriptOk );
	SIR_TEST_CHECK( scheduler.cancel( first ) == ScriptOk );
	SIR_TEST_CHECK( heap.nLive == 0 && heap.nReleases == 2 );
	SIR_TEST_CHECK( scheduler.enqueue( ScriptPhaseLate, call, szPayload, &first ) == ScriptOk );
	scheduler.clear();
	SIR_TEST_CHECK( heap.nLive == 0 && heap.nReleases == 3 );
	return true;
}

static bool testRuntimePayloadHeap( void ) noexcept
{
	SIRScriptTestPayloadHeap heap = {};
	SIRScriptServer server;
	SIRScriptBindingRegistry& registry = server.bindings();
	SIRScriptRuntime& runtime = server.runtime();
	SIR_TEST_CHECK( registry.registerType( { 18, 512, 16, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 19, 128, 128, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerType( { 20, 2048, 16, ScriptTypePlainBytes | ScriptTypeNoPointers } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 80, 18 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 81, 19 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.registerEvent( { 82, 20 } ) == ScriptOk );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIRScriptTestProgramSource source = {};
	SIRScriptTestBackend backend = {};
	backend.pRuntime = &runtime;
	SIR_TEST_CHECK( runtime.setProgramSource( testProgramSourceAPI( &source ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.registerBackend( 1, testBackendAPI( &backend ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.startBackend( 1 ) == ScriptOk );
	SIRScriptProgramHandle program = {};
	SIRScriptInstanceHandle instance = {};
	SIRScriptSubscriptionHandle subscription = {};
	SIR_TEST_CHECK( runtime.loadProgram( 1, 321, 1, &program ) == ScriptOk );
	SIR_TEST_CHECK( runtime.createInstance( program, 123, &instance ) == ScriptOk );
	SIR_TEST_CHECK( runtime.subscribe( instance, 80, 91, &subscription ) == ScriptOk );
	alignas( 16 ) unsigned char szLarge[512] = {};
	alignas( 128 ) unsigned char szWide[128] = {};
	alignas( 16 ) unsigned char szTooLarge[2048] = {};
	szLarge[400] = 42;
	SIRScriptTaskHandle first = {};
	SIRScriptTaskHandle second = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 80, { szLarge, 512, 16 }, ScriptPhaseEarly, &first ) == ScriptCapacityExceeded );
	SIR_TEST_CHECK( runtime.setPayloadAllocator( testPayloadAPI( &heap ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.enqueueEvent( 80, { szLarge, 512, 16 }, ScriptPhaseEarly, &first ) == ScriptOk );
	SIR_TEST_CHECK( runtime.enqueueEvent( 81, { szWide, 128, 128 }, ScriptPhaseLate, &second ) == ScriptOk );
	SIRScriptTaskHandle invalid = {};
	SIR_TEST_CHECK( runtime.enqueueEvent( 82, { szTooLarge, 2048, 16 }, ScriptPhaseEarly, &invalid ) ==
	                ScriptCapacityExceeded );
	const SIRScriptRuntimeFootprint footprint = runtime.queryMemoryFootprint();
	SIR_TEST_CHECK( footprint.nExternalPayloadBytes == 640 && footprint.nLiveExternalPayloads == 2 );
	SIR_TEST_CHECK( footprint.nPeakExternalPayloadBytes == 640 && footprint.nScheduledCalls == 2 );
	SIR_TEST_CHECK( runtime.setPayloadAllocator( {} ) == ScriptBusy );
	SIR_TEST_CHECK( runtime.cancelScheduled( first ) == ScriptOk );
	uint32_t nProcessed = 0;
	uint32_t nStale = 0;
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseLate, 1, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( nProcessed == 1 && nStale == 0 && heap.nLive == 0 );
	SIR_TEST_CHECK( runtime.cancelScheduled( second ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nExternalPayloadBytes == 0 );
	SIR_TEST_CHECK( runtime.setPayloadAllocator( {} ) == ScriptOk );
	SIR_TEST_CHECK( runtime.setPayloadAllocator( testPayloadAPI( &heap ) ) == ScriptOk );
	SIR_TEST_CHECK( runtime.enqueueEvent( 80, { szLarge, 512, 16 }, ScriptPhaseEarly, &first ) == ScriptOk );
	szLarge[400] = 0;
	SIR_TEST_CHECK( runtime.pumpPhase( ScriptPhaseEarly, 1, &nProcessed, &nStale ) == ScriptOk );
	SIR_TEST_CHECK( backend.nLargeMarker == 42 && backend.nPayloadsAtInvoke == 1 );
	SIR_TEST_CHECK( heap.nLive == 0 );
	SIR_TEST_CHECK( runtime.enqueueEvent( 80, { szLarge, 512, 16 }, ScriptPhaseEarly, &first ) == ScriptOk );
	SIR_TEST_CHECK( runtime.shutdownAll() == ScriptOk );
	SIR_TEST_CHECK( heap.nLive == 0 && heap.nAllocations == heap.nReleases );
	SIR_TEST_CHECK( runtime.queryMemoryFootprint().nExternalPayloadBytes == 0 );
	return true;
}

int main( void )
{
	if ( !testBindings() || !testSchemaFingerprint() || !testRuntime() || !testScheduler() || !testShutdownAll() ||
	     !testCrossBackendEvents() || !testProgramSourceLeases() || !testCrossThreadIngress() || !testIngressCapacity() ||
	     !testConcurrentIngress() || !testAllocatedScheduler() || !testRuntimePayloadHeap() ) {
		return 1;
	}
	puts( "SIREngine scripting foundation PASS" );
	return 0;
}
