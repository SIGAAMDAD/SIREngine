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

#include <Scripting/Core/SIRScriptServer.h>

#include <stdio.h>
#include <thread>

#define SIR_TEST_CHECK( condition )                                                                                                        \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRCodeTestProvider
{
	alignas( 64 ) uint64_t szData[8];
	uint32_t nAcquires;
	uint32_t nReleases;
	uint32_t nLive;
	bool bBadRevision;
	bool bBadAlignment;
	bool bFailAcquire;
	bool bZeroToken;
	SIRScriptCodeManager *pManager;
	sirScriptResult_t eReentrant;
};
static sirScriptResult_t acquireFixture( void *pUser, uint64_t, uint64_t nId, uint64_t nRevision, SIRScriptProgramView *pView,
                                         uint64_t *pToken ) noexcept
{
	SIRCodeTestProvider *pFixture = ( SIRCodeTestProvider * )pUser;
	if ( pFixture->pManager != nullptr ) {
		pFixture->eReentrant = pFixture->pManager->shutdown();
	}
	if ( pFixture->bFailAcquire ) {
		return ScriptNotFound;
	}
	++pFixture->nAcquires;
	*pView = { nId, pFixture->bBadRevision ? nRevision + 1 : nRevision, 77, pFixture->szData, sizeof( pFixture->szData ), 64 };
	if ( pFixture->bBadAlignment ) {
		pView->pData = ( ( unsigned char * )pFixture->szData ) + 1;
	}
	*pToken = pFixture->bZeroToken ? 0 : pFixture->nAcquires;
	if ( *pToken != 0 ) {
		++pFixture->nLive;
	}
	return ScriptOk;
}

static void releaseFixture( void *pUser, uint64_t ) noexcept
{
	SIRCodeTestProvider *pFixture = ( SIRCodeTestProvider * )pUser;
	++pFixture->nReleases;
	--pFixture->nLive;
	if ( pFixture->pManager != nullptr ) {
		pFixture->eReentrant = pFixture->pManager->shutdown();
	}
}

static SIRScriptProgramSourceAPI fixtureAPI( SIRCodeTestProvider *pFixture ) noexcept
{
	return { SIR_SCRIPT_PROGRAM_SOURCE_ABI_REVISION, pFixture, acquireFixture, releaseFixture };
}

static SIRScriptCodeArtifact artifact( const SIRScriptBindingRegistry& registry, uint64_t nRevision ) noexcept
{
	return { 1, 50, nRevision, 77, registry.schemaFingerprint(), 88, 101 + nRevision };
}

static bool testCodeManager( void )
{
	SIRScriptBindingRegistry registry;
	SIRCodeTestProvider provider = {};
	SIRScriptCodeManager manager( &registry );
	provider.pManager = &manager;
	SIRScriptCodeHandle first = {};
	SIR_TEST_CHECK( manager.configure( 88, fixtureAPI( &provider ) ) == ScriptOk );
	SIR_TEST_CHECK( manager.configure( 88, fixtureAPI( &provider ) ) == ScriptWrongState );
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), &first ) == ScriptWrongState );
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), nullptr ) == ScriptInvalidArgument );
	SIRScriptCodeArtifact bad = artifact( registry, 1 );
	bad.nTargetId = 89;
	SIR_TEST_CHECK( manager.stage( bad, &first ) == ScriptTypeMismatch );
	bad = artifact( registry, 1 );
	bad.nSchemaFingerprint ^= 123;
	SIR_TEST_CHECK( manager.stage( bad, &first ) == ScriptTypeMismatch );
	provider.bBadRevision = true;
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), &first ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( provider.nLive == 0 && provider.nReleases == 1 );
	provider.bBadRevision = false;
	provider.bBadAlignment = true;
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), &first ) == ScriptTypeMismatch );
	SIR_TEST_CHECK( provider.nLive == 0 && provider.nReleases == 2 );
	provider.bBadAlignment = false;
	provider.bFailAcquire = true;
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), &first ) == ScriptNotFound );
	provider.bFailAcquire = false;
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), &first ) == ScriptOk );
	SIR_TEST_CHECK( provider.eReentrant == ScriptBusy );
	SIR_TEST_CHECK( manager.stage( artifact( registry, 1 ), &first ) == ScriptDuplicate );
	SIRScriptCodeHandle second = {};
	SIR_TEST_CHECK( manager.stage( artifact( registry, 2 ), &second ) == ScriptOk );
	SIR_TEST_CHECK( manager.activate( first ) == ScriptOk );
	uint64_t nCurrent = 0;
	SIR_TEST_CHECK( manager.activeRevision( 1, 50, &nCurrent ) == ScriptOk && nCurrent == 1 );
	SIRScriptProgramSourceAPI source = manager.makeProgramSourceAPI();
	SIRScriptProgramView view = {};
	uint64_t nLeaseA = 0;
	uint64_t nLeaseB = 0;
	uint64_t nLeaseNew = 0;
	SIR_TEST_CHECK( source.pAcquire( source.pUser, 1, 50, 1, &view, &nLeaseA ) == ScriptOk );
	SIR_TEST_CHECK( source.pAcquire( source.pUser, 1, 50, 1, &view, &nLeaseB ) == ScriptOk );
	SIR_TEST_CHECK( nLeaseA != nLeaseB && view.nBytes == 64 );
	SIR_TEST_CHECK( source.pAcquire( source.pUser, 2, 50, 1, &view, &nLeaseNew ) == ScriptNotFound );
	SIR_TEST_CHECK( manager.shutdown() == ScriptBusy );
	SIR_TEST_CHECK( manager.activate( second ) == ScriptOk );
	SIR_TEST_CHECK( manager.stats().nRetiredArtifacts == 1 && manager.stats().nActiveRuntimeLeases == 2 );
	SIR_TEST_CHECK( source.pAcquire( source.pUser, 1, 50, 1, &view, &nLeaseB ) == ScriptNotFound );
	source.pRelease( source.pUser, nLeaseA );
	source.pRelease( source.pUser, nLeaseA ); // Double release must not steal the next lease.
	SIR_TEST_CHECK( manager.stats().nActiveRuntimeLeases == 1 );
	SIR_TEST_CHECK( provider.nLive == 2 );
	// Failed acquisitions do not overwrite an existing lease token.
	SIR_TEST_CHECK( source.pAcquire( source.pUser, 1, 50, 2, &view, &nLeaseNew ) == ScriptOk );
	SIR_TEST_CHECK( manager.stats().nActiveRuntimeLeases == 2 );
	source.pRelease( source.pUser, nLeaseNew );
	SIR_TEST_CHECK( manager.stats().nActiveRuntimeLeases == 1 );
	SIR_TEST_CHECK( manager.retire( second ) == ScriptOk );
	SIR_TEST_CHECK( provider.nLive == 1 );
	SIR_TEST_CHECK( manager.shutdown() == ScriptBusy );
	source.pRelease( source.pUser, nLeaseB );
	SIR_TEST_CHECK( manager.stats().nArtifacts == 0 );
	SIR_TEST_CHECK( manager.shutdown() == ScriptOk );
	SIR_TEST_CHECK( provider.nLive == 0 && provider.nAcquires == provider.nReleases );
	return true;
}

static bool testCapacityAndOwnership( void )
{
	SIRScriptBindingRegistry registry;
	SIR_TEST_CHECK( registry.publish() == ScriptOk );
	SIRCodeTestProvider provider = {};
	SIRScriptCodeManager manager( &registry );
	SIR_TEST_CHECK( manager.configure( 88, fixtureAPI( &provider ) ) == ScriptOk );
	const SIRScriptProgramSourceAPI source = manager.makeProgramSourceAPI();
	SIRScriptCodeHandle handles[32] = {};
	for ( uint32_t i = 0; i < 32; ++i ) {
		SIRScriptCodeArtifact item = artifact( registry, 1 );
		item.nProgramId = 100 + i;
		SIR_TEST_CHECK( manager.stage( item, &handles[i] ) == ScriptOk );
	}
	SIRScriptCodeArtifact overflow = artifact( registry, 1 );
	overflow.nProgramId = 1000;
	SIRScriptCodeHandle newHandle = {};
	SIR_TEST_CHECK( manager.stage( overflow, &newHandle ) == ScriptCapacityExceeded );
	for ( uint32_t i = 0; i < 32; ++i ) {
		SIR_TEST_CHECK( manager.discard( handles[i] ) == ScriptOk );
	}
	SIR_TEST_CHECK( manager.stage( overflow, &newHandle ) == ScriptOk );
	SIR_TEST_CHECK( manager.discard( handles[0] ) == ScriptInvalidHandle );
	SIR_TEST_CHECK( manager.activate( newHandle ) == ScriptOk );

	uint64_t szLeases[128] = {};
	SIRScriptProgramView view = {};
	for ( uint32_t i = 0; i < 128; ++i ) {
		SIR_TEST_CHECK( source.pAcquire( source.pUser, 1, 1000, 1, &view, &szLeases[i] ) == ScriptOk );
	}
	uint64_t nOverflowLease = 0;
	SIR_TEST_CHECK( source.pAcquire( source.pUser, 1, 1000, 1, &view, &nOverflowLease ) == ScriptCapacityExceeded );
	SIR_TEST_CHECK( manager.stats().nActiveRuntimeLeases == 128 );
	sirScriptResult_t eThreadResult = ScriptOk;
	std::thread worker( [&]() { eThreadResult = source.pAcquire( source.pUser, 1, 1000, 1, &view, &nOverflowLease ); } );
	worker.join();
	SIR_TEST_CHECK( eThreadResult == ScriptBusy );
	SIR_TEST_CHECK( manager.retire( newHandle ) == ScriptOk );
	SIR_TEST_CHECK( manager.shutdown() == ScriptBusy );
	for ( uint32_t i = 0; i < 128; ++i ) {
		source.pRelease( source.pUser, szLeases[i] );
	}
	SIR_TEST_CHECK( manager.stats().nArtifacts == 0 );
	SIR_TEST_CHECK( manager.shutdown() == ScriptOk );
	SIR_TEST_CHECK( provider.nLive == 0 && provider.nAcquires == provider.nReleases );
	return true;
}

struct SIRCodeTestBackend
{
	uint32_t nStarts;
	uint32_t nLoads;
	uint32_t nUnloads;
	uint32_t nCreates;
	uint32_t nDestroys;
	uint32_t nCalls;
	bool bFailNextLoad;
};
static sirScriptResult_t backendStart( void *pUser ) noexcept
{
	++( ( SIRCodeTestBackend * )pUser )->nStarts;
	return ScriptOk;
}
static void backendStop( void * ) noexcept
{
}
static sirScriptResult_t backendLoad( void *pUser, SIRScriptProgramView view, uint64_t *pToken ) noexcept
{
	SIRCodeTestBackend *pBackend = ( SIRCodeTestBackend * )pUser;
	++pBackend->nLoads;
	if ( pBackend->bFailNextLoad ) {
		pBackend->bFailNextLoad = false;
		return ScriptBackendFailure;
	}
	if ( view.nFormatId != 77 ) {
		return ScriptTypeMismatch;
	}
	*pToken = view.nRevision;
	return ScriptOk;
}
static void backendUnload( void *pUser, uint64_t ) noexcept
{
	++( ( SIRCodeTestBackend * )pUser )->nUnloads;
}
static sirScriptResult_t backendCreate( void *pUser, uint64_t, uint64_t, uint64_t *pToken ) noexcept
{
	++( ( SIRCodeTestBackend * )pUser )->nCreates;
	*pToken = 123;
	return ScriptOk;
}
static sirScriptResult_t backendInitialize( void *, uint64_t ) noexcept
{
	return ScriptOk;
}
static void backendShutdown( void *, uint64_t ) noexcept
{
}
static void backendDestroy( void *pUser, uint64_t ) noexcept
{
	++( ( SIRCodeTestBackend * )pUser )->nDestroys;
}
static sirScriptResult_t backendInvoke( void *pUser, const SIRScriptInvokeRequest * ) noexcept
{
	++( ( SIRCodeTestBackend * )pUser )->nCalls;
	return ScriptOk;
}

static bool testRuntimeIntegration( void )
{
	SIRCodeTestProvider provider = {};
	SIRScriptServer server;
	SIRCodeTestBackend backend = {};
	SIR_TEST_CHECK( server.bindings().publish() == ScriptOk );
	SIR_TEST_CHECK( server.codeManager().configure( 88, fixtureAPI( &provider ) ) == ScriptOk );
	SIR_TEST_CHECK( server.useCodeManagerSource() == ScriptOk );
	const SIRScriptBackendAPI api = { SIR_SCRIPT_BACKEND_ABI_REVISION,
	                                    &backend,
	                                    backendStart,
	                                    backendStop,
	                                    backendLoad,
	                                    backendUnload,
	                                    backendCreate,
	                                    backendInitialize,
	                                    backendShutdown,
	                                    backendDestroy,
	                                    backendInvoke };
	SIR_TEST_CHECK( server.runtime().registerBackend( 1, api ) == ScriptOk );
	SIR_TEST_CHECK( server.runtime().startBackend( 1 ) == ScriptOk );
	SIRScriptCodeHandle first = {};
	SIRScriptCodeHandle second = {};
	SIR_TEST_CHECK( server.codeManager().stage( artifact( server.bindings(), 1 ), &first ) == ScriptOk );
	SIR_TEST_CHECK( server.codeManager().activate( first ) == ScriptOk );
	SIRScriptProgramHandle program = {};
	backend.bFailNextLoad = true;
	SIR_TEST_CHECK( server.runtime().loadProgram( 1, 50, 1, &program ) == ScriptBackendFailure );
	SIR_TEST_CHECK( server.codeManager().stats().nActiveRuntimeLeases == 0 );
	SIR_TEST_CHECK( server.runtime().loadProgram( 1, 50, 1, &program ) == ScriptOk );
	SIRScriptInstanceHandle instance = {};
	SIR_TEST_CHECK( server.runtime().createInstance( program, 9, &instance ) == ScriptOk );
	SIR_TEST_CHECK( server.codeManager().stage( artifact( server.bindings(), 2 ), &second ) == ScriptOk );
	SIR_TEST_CHECK( server.codeManager().activate( second ) == ScriptOk );
	SIR_TEST_CHECK( server.runtime().loadProgram( 1, 50, 1, &program ) == ScriptDuplicate );
	SIR_TEST_CHECK( server.codeManager().stats().nRetiredArtifacts == 1 );
	SIR_TEST_CHECK( server.runtime().destroyInstance( instance ) == ScriptOk );
	SIR_TEST_CHECK( server.runtime().unloadProgram( program ) == ScriptOk );
	SIR_TEST_CHECK( server.codeManager().stats().nRetiredArtifacts == 0 );
	SIR_TEST_CHECK( provider.nLive == 1 );
	SIRScriptProgramHandle secondProgram = {};
	SIR_TEST_CHECK( server.runtime().loadProgram( 1, 50, 2, &secondProgram ) == ScriptOk );
	SIR_TEST_CHECK( server.runtime().shutdownAll() == ScriptOk );
	SIR_TEST_CHECK( backend.nLoads == 3 && backend.nUnloads == 2 && backend.nDestroys == 1 );
	SIR_TEST_CHECK( server.codeManager().shutdown() == ScriptOk );
	SIR_TEST_CHECK( provider.nLive == 0 && provider.nAcquires == provider.nReleases );
	return true;
}

static bool testImplicitServerShutdown( void )
{
	SIRCodeTestProvider provider = {};
	SIRCodeTestBackend backend = {};
	{
		SIRScriptServer server;
		SIR_TEST_CHECK( server.bindings().publish() == ScriptOk );
		SIR_TEST_CHECK( server.codeManager().configure( 88, fixtureAPI( &provider ) ) == ScriptOk );
		SIR_TEST_CHECK( server.useCodeManagerSource() == ScriptOk );
		const SIRScriptBackendAPI api = { SIR_SCRIPT_BACKEND_ABI_REVISION,
		                                    &backend,
		                                    backendStart,
		                                    backendStop,
		                                    backendLoad,
		                                    backendUnload,
		                                    backendCreate,
		                                    backendInitialize,
		                                    backendShutdown,
		                                    backendDestroy,
		                                    backendInvoke };
		SIR_TEST_CHECK( server.runtime().registerBackend( 1, api ) == ScriptOk );
		SIR_TEST_CHECK( server.runtime().startBackend( 1 ) == ScriptOk );
		SIRScriptCodeHandle code = {};
		SIR_TEST_CHECK( server.codeManager().stage( artifact( server.bindings(), 7 ), &code ) == ScriptOk );
		SIR_TEST_CHECK( server.codeManager().activate( code ) == ScriptOk );
		SIRScriptProgramHandle program = {};
		SIR_TEST_CHECK( server.runtime().loadProgram( 1, 50, 7, &program ) == ScriptOk );
		SIR_TEST_CHECK( provider.nLive == 1 );
	}
	SIR_TEST_CHECK( provider.nLive == 0 );
	SIR_TEST_CHECK( provider.nAcquires == provider.nReleases );
	SIR_TEST_CHECK( backend.nLoads == 1 && backend.nUnloads == 1 );
	return true;
}

int main( void )
{
	if ( !testCodeManager() || !testCapacityAndOwnership() || !testRuntimeIntegration() || !testImplicitServerShutdown() ) {
		return 1;
	}
	puts( "script code manager PASS" );
	return 0;
}
