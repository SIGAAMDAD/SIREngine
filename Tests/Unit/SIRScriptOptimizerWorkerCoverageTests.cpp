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

#include <Scripting/Core/SIRScriptOptimizerWorker.h>
#include <Scripting/Core/SIRScriptOptimizationRecipe.h>
#include <Scripting/Core/SIRScriptSHA256.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <stdio.h>
#include <string.h>
#include <string>

#define SIR_TEST_CHECK( expression )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression );                                                             \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

// Linux-only linker fault injection covers the worker's actual malloc
// failure paths without requiring speculative out-of-budget allocations.
#if defined( SIR_SCRIPT_TEST_MALLOC_FAULT_INJECTION )
static std::atomic<size_t> s_nFailMallocBytes{ 0 };
extern "C" void *__real_malloc( size_t nBytes ) noexcept;
extern "C" void *__wrap_malloc( size_t nBytes ) noexcept
{
	size_t nExpected = nBytes;
	if ( s_nFailMallocBytes.compare_exchange_strong( nExpected, 0, std::memory_order_acq_rel ) ) {
		return nullptr;
	}
	return __real_malloc( nBytes );
}
#endif

struct SIRScriptWorkerCoverageState
{
	alignas( 64 ) uint8_t szOutput[128];
	SIRScriptOptimizerWorker *pWorker;
	const SIRScriptOptimizationRequest *pRequest;
	sirScriptResult_t eReentrantResult;
	uint32_t nMode;
	uint32_t nCompiles;
	uint32_t nReleases;
};
static sirScriptResult_t coverageCompile( void *pUser, const SIRScriptOptimizerWorkView *pView,
                                          SIRScriptOptimizerOutput *pOutput ) noexcept
{
	SIRScriptWorkerCoverageState *pState = ( SIRScriptWorkerCoverageState * )pUser;
	++pState->nCompiles;
	if ( pState->nMode == 6 ) {
		return ScriptBackendFailure;
	}
	if ( pState->nMode == 9 ) {
		SIRScriptOptimizationReply nested = {};
		pState->eReentrantResult = pState->pWorker->process( *pState->pRequest, &nested );
	}
	for ( uint32_t i = 0; i < pView->nInputBytes; ++i ) {
		pState->szOutput[i] = ( ( const uint8_t * )pView->pInput )[i] ^ ( pState->nMode == 10 ? 0x55 : 0x5a );
	}
	*pOutput = { pState->szOutput, pView->nInputBytes, 64 };
	if ( pState->nMode == 1 ) {
		pOutput->nBytes = 0;
	} else if ( pState->nMode == 2 ) {
		pOutput->nBytes = pView->nInputBytes + 1;
	} else if ( pState->nMode == 3 ) {
		pOutput->nAlignment = 3;
	} else if ( pState->nMode == 4 ) {
		pOutput->pBytes = nullptr;
	} else if ( pState->nMode == 5 ) {
		pOutput->pBytes = pState->szOutput + 1;
	} else if ( pState->nMode == 7 ) {
		pOutput->nAlignment = 0;
	} else if ( pState->nMode == 8 ) {
		pOutput->nAlignment = 8192;
	}
	return ScriptOk;
}

static void coverageRelease( void *pUser, SIRScriptOptimizerOutput *pOutput ) noexcept
{
	SIRScriptWorkerCoverageState *pState = ( SIRScriptWorkerCoverageState * )pUser;
	++pState->nReleases;
	*pOutput = {};
}

static SIRScriptOptimizationRequest coverageRequest( const uint8_t szInput[128], uint64_t nJobId,
                                                       SIRScriptOptimizerRecipe *pRecipe ) noexcept
{
	SIRScriptOptimizationRequest request = {};
	request.nJobId = nJobId;
	request.artifact = { 41, 99, 1, 4, 52, 74, 21 };
	request.nInputBytes = 128;
	request.eTier = ScriptOptTargetCpu;
	SIRScriptOptimizerRecipeIngredients ingredients = {};
	static constexpr char szDependencies[] = "dependency-closure-worker-coverage";
	static constexpr char szFrontend[] = "frontend-worker-coverage";
	static constexpr char szOptimizer[] = "optimizer-worker-coverage";
	static constexpr char szOptions[] = "options-worker-coverage";
	SIRScriptSHA256::digest( szDependencies, sizeof( szDependencies ), ingredients.szDependencies );
	SIRScriptSHA256::digest( szFrontend, sizeof( szFrontend ), ingredients.szFrontend );
	SIRScriptSHA256::digest( szOptimizer, sizeof( szOptimizer ), ingredients.szOptimizer );
	SIRScriptSHA256::digest( szOptions, sizeof( szOptions ), ingredients.szOptions );
	if ( SIRScriptOptimizationRecipe::build( request, ingredients, szInput, pRecipe ) == ScriptOk ) {
		request.key = pRecipe->key;
	}
	return request;
}

static bool testDirectWorker( void )
{
	const std::filesystem::path root =
	    std::filesystem::temp_directory_path() /
	    ( "sir-opt-direct-coverage-" + std::to_string( std::chrono::steady_clock::now().time_since_epoch().count() ) );
	const std::filesystem::path inputRoot = root / "inputs";
	const std::filesystem::path cacheRoot = root / "cache";
	SIR_TEST_CHECK( std::filesystem::create_directories( inputRoot ) );
	SIR_TEST_CHECK( std::filesystem::create_directories( cacheRoot ) );
	const std::string szInputRoot = inputRoot.string();
	const std::string szCacheRoot = cacheRoot.string();
	SIRScriptOptimizerInputStore inputs;
	SIRScriptArtifactCache cache;
	SIR_TEST_CHECK( inputs.configure( szInputRoot.c_str(), 4096, 1024 ) == ScriptOk );
	SIR_TEST_CHECK( cache.configure( szCacheRoot.c_str(), 4096 ) == ScriptOk );

	uint8_t szInput[128] = {};
	for ( uint32_t i = 0; i < sizeof( szInput ); ++i ) {
		szInput[i] = ( uint8_t )i;
	}
	SIRScriptOptimizerRecipe recipe = {};
	SIRScriptOptimizationRequest request = coverageRequest( szInput, 1, &recipe );
	SIR_TEST_CHECK( inputs.stage( request, recipe.szBytes, sizeof( recipe.szBytes ), szInput ) == ScriptOk );

	SIRScriptWorkerCoverageState state = {};
	SIRScriptOptimizerBackendAPI backend = { SIR_SCRIPT_OPT_BACKEND_ABI_REVISION, &state, coverageCompile, coverageRelease };
	SIRScriptOptimizerWorker worker;
	SIRScriptOptimizationReply reply = {};
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptWrongState );
	SIR_TEST_CHECK( worker.configure( nullptr, &cache, backend, 128 ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( worker.configure( &inputs, nullptr, backend, 128 ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, 0 ) == ScriptInvalidArgument );
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, ( uint64_t )UINT32_MAX + 1 ) == ScriptInvalidArgument );
	backend.nABIRevision = 0;
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, 128 ) == ScriptInvalidArgument );
	backend.nABIRevision = SIR_SCRIPT_OPT_BACKEND_ABI_REVISION;
	backend.pCompile = nullptr;
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, 128 ) == ScriptInvalidArgument );
	backend.pCompile = coverageCompile;
	backend.pRelease = nullptr;
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, 128 ) == ScriptInvalidArgument );
	backend.pRelease = coverageRelease;
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, 128 ) == ScriptOk );
	SIR_TEST_CHECK( worker.configure( &inputs, &cache, backend, 128 ) == ScriptWrongState );
	SIR_TEST_CHECK( worker.process( request, nullptr ) == ScriptInvalidArgument );
	SIRScriptOptimizationRequest invalid = request;
	invalid.nJobId = 0;
	SIR_TEST_CHECK( worker.process( invalid, &reply ) == ScriptInvalidArgument );

	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk );
	SIR_TEST_CHECK( reply.eResult == ScriptOk && state.nCompiles == 1 && state.nReleases == 1 );
	SIR_TEST_CHECK( SIRScriptOptimizationProtocol::validateCompletion( request, reply ) == ScriptOk );
	alignas( 64 ) uint8_t szFetched[128] = {};
	SIR_TEST_CHECK( cache.fetch( reply.cached, szFetched, sizeof( szFetched ) ) == ScriptOk );
	for ( uint32_t i = 0; i < sizeof( szFetched ); ++i ) {
		SIR_TEST_CHECK( szFetched[i] == ( uint8_t )( szInput[i] ^ 0x5a ) );
	}
	request.nJobId = 2;
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptOk );

#if defined( SIR_SCRIPT_TEST_MALLOC_FAULT_INJECTION )
	// Fail each of the two worker-owned allocations in isolation. The
	// instrumented failure must be consumed, and the next request must recover.
	request.nJobId = 4;
	s_nFailMallocBytes.store( SIRScriptOptimizationRecipe::RECIPE_BYTES, std::memory_order_release );
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptCapacityExceeded );
	SIR_TEST_CHECK( s_nFailMallocBytes.load() == 0 );
	request.nJobId = 5;
	s_nFailMallocBytes.store( sizeof( szInput ), std::memory_order_release );
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptCapacityExceeded );
	SIR_TEST_CHECK( s_nFailMallocBytes.load() == 0 );
	request.nJobId = 6;
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptOk );
#endif

	SIRScriptOptimizerRecipe absentRecipe = {};
	uint8_t szAbsent[128] = {};
	memset( szAbsent, 0x33, sizeof( szAbsent ) );
	SIRScriptOptimizationRequest absent = coverageRequest( szAbsent, 3, &absentRecipe );
	SIR_TEST_CHECK( worker.process( absent, &reply ) == ScriptOk && reply.eResult == ScriptNotFound );
	const uint32_t nCompilesBeforeFailures = state.nCompiles;
	for ( uint32_t nMode = 1; nMode <= 8; ++nMode ) {
		state.nMode = nMode;
		request.nJobId = 10 + nMode;
		SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk );
		SIR_TEST_CHECK( reply.eResult == ( nMode == 6 ? ScriptBackendFailure : ScriptCapacityExceeded ) );
	}
	SIR_TEST_CHECK( state.nCompiles == nCompilesBeforeFailures + 8 );
	SIR_TEST_CHECK( state.nReleases == state.nCompiles );

	state.nMode = 9;
	state.pWorker = &worker;
	state.pRequest = &request;
	request.nJobId = 20;
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptOk );
	SIR_TEST_CHECK( state.eReentrantResult == ScriptInvalidArgument );

	SIRScriptOptimizerWorker smallWorker;
	state.nMode = 0;
	SIR_TEST_CHECK( smallWorker.configure( &inputs, &cache, backend, 64 ) == ScriptOk );
	request.nJobId = 21;
	SIR_TEST_CHECK( smallWorker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptCapacityExceeded );
	SIR_TEST_CHECK( state.nReleases == state.nCompiles );

	// The same recipe key must reject a backend output that differs from the
	// valid cached artifact, without returning an apparently valid descriptor.
	state.nMode = 10;
	request.nJobId = 22;
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptTypeMismatch );
	SIR_TEST_CHECK( reply.cached.nBytes == 0 && state.nReleases == state.nCompiles );

	// The input-store header remains valid after a payload mutation. A worker
	// must reject this later fetch failure without calling the compiler.
	state.nMode = 0;
	std::filesystem::path inputFile;
	for ( const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator( inputRoot ) ) {
		if ( entry.path().extension() == ".sirinput" ) {
			inputFile = entry.path();
			break;
		}
	}
	SIR_TEST_CHECK( !inputFile.empty() );
	FILE *pCorrupt = fopen( inputFile.string().c_str(), "r+b" );
	SIR_TEST_CHECK( pCorrupt != nullptr );
	SIR_TEST_CHECK( fseek( pCorrupt, -1, SEEK_END ) == 0 );
	SIR_TEST_CHECK( fputc( 0xfe, pCorrupt ) != EOF );
	SIR_TEST_CHECK( fclose( pCorrupt ) == 0 );
	const uint32_t nCompilesBeforeCorrupt = state.nCompiles;
	request.nJobId = 23;
	SIR_TEST_CHECK( worker.process( request, &reply ) == ScriptOk && reply.eResult == ScriptTypeMismatch );
	SIR_TEST_CHECK( reply.cached.nBytes == 0 && state.nCompiles == nCompilesBeforeCorrupt );

	SIR_TEST_CHECK( inputs.erase( request.key ) == ScriptOk );
	SIR_TEST_CHECK( cache.erase( request.key ) == ScriptOk );
	std::filesystem::remove_all( root );
	return true;
}

int main( void )
{
	if ( !testDirectWorker() ) {
		return 1;
	}
	puts( "optimizer worker direct coverage: PASS" );
	return 0;
}
