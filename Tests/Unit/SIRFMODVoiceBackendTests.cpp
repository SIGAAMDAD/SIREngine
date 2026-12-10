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

#include <Audio/FMOD/SIRFMODVoiceBackend.h>
#include <Audio/FMOD/SIRFMODMixerBackend.h>
#include <Audio/FMOD/SIRFMODSnapshotBackend.h>
#include <Audio/SIRAudioSystem.h>
#include <stdlib.h>
#include <stdio.h>
#include <limits>
#include <string.h>

static void checkVoiceAt( bool bValid, uint32_t nLine ) noexcept
{
	if ( !bValid ) {
		fprintf( stderr, "FMOD voice test failure at line %u\n", nLine );
		abort();
	}
}

#define checkVoice( condition ) checkVoiceAt( ( condition ), __LINE__ )

static uint32_t s_nAllocations = 0;
static void *testVoiceAllocate( void *, size_t nBytes, size_t ) noexcept
{
	void *pMemory = malloc( nBytes );
	if ( pMemory != nullptr ) {
		++s_nAllocations;
	}
	return pMemory;
}

static void testVoiceDeallocate( void *, void *pMemory, size_t, size_t ) noexcept
{
	if ( pMemory != nullptr ) {
		--s_nAllocations;
		free( pMemory );
	}
}

struct SIRFMODTestInstance
{
	uint64_t nEventId;
	bool bUsed;
	bool bStopped;
};
struct SIRFMODVoiceFixture
{
	SIRFMODTestInstance instances[8] = {};
	uint32_t nCreateCalls = 0;
	uint32_t nStartCalls = 0;
	uint32_t nStopCalls = 0;
	uint32_t nReleaseCalls = 0;
	uint32_t nUpdateCalls = 0;
	uint32_t nResolveCalls = 0;
	uint32_t nInstanceParameterCalls = 0;
	uint32_t nGlobalParameterCalls = 0;
	uint32_t nBusVolumeCalls = 0;
	uint32_t nBusMuteCalls = 0;
	uint32_t nVCAVolumeCalls = 0;
	float fBusVolume = 1.0f;
	float fVCAVolume = 1.0f;
	uint8_t bBusMuted = 0;
	uint32_t nFailMixerVolume = 0;
	uint64_t nLastParameterId = 0;
	float fLastParameterValue = 0.0f;
	uint32_t nFailParameter = 0;
	uint32_t nAdvancedVolumeCalls = 0;
	uint32_t nAdvancedPitchCalls = 0;
	uint32_t nAdvancedPauseCalls = 0;
	uint32_t nAdvancedSeekCalls = 0;
	uint32_t nFailAdvanced = 0;
	float fAdvancedVolume = 1.0f;
	float fAdvancedPitch = 1.0f;
	uint8_t bAdvancedPaused = 0;
	int32_t nAdvancedTimeline = 0;
	uint32_t nEmitterSpatialCalls = 0;
	uint32_t nListenerSpatialCalls = 0;
	uint32_t nListenerCountCalls = 0;
	uint32_t nListenerWeightCalls = 0;
	uint32_t nFailSpatial = 0;
	uint32_t iLastListener = UINT32_MAX;
	float fListenerWeight = -1.0f;
	SIRAudioAttributes lastSpatial = {};
	uint32_t nFailResolve = 0;
	uint32_t nFailCreate = 0;
	uint32_t nFailStart = 0;
	uint32_t nFailStop = 0;
	uint32_t nFailRelease = 0;
	uint32_t nFailPoll = 0;
	bool bStudioOwned = false;
};
static int32_t testContextCreate( void *pData, void **ppStudio ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	pFixture->bStudioOwned = true;
	*ppStudio = pFixture;
	return 0;
}
static int32_t testContextGetCore( void *, void *pStudio, void **ppCore ) noexcept
{
	*ppCore = pStudio;
	return 0;
}
static int32_t testContextVersion( void *, void *, uint32_t *pVersion ) noexcept
{
	*pVersion = 0x00020400;
	return 0;
}
static int32_t testContextGetDrivers( void *, void *, int32_t *pCount ) noexcept
{
	*pCount = 1;
	return 0;
}
static int32_t testContextSetDriver( void *, void *, int32_t ) noexcept
{
	return 0;
}
static int32_t testContextNoSound( void *, void * ) noexcept
{
	return 0;
}
static int32_t testContextInitialize( void *, void *, const SIRFMODContextConfig * ) noexcept
{
	return 0;
}
static int32_t testContextUpdate( void *pData, void * ) noexcept
{
	++( ( SIRFMODVoiceFixture * )pData )->nUpdateCalls;
	return 0;
}
static int32_t testContextRelease( void *pData, void * ) noexcept
{
	( ( SIRFMODVoiceFixture * )pData )->bStudioOwned = false;
	return 0;
}

static int32_t testContextDeviceLossCallback( void *, void *, void *, void ( * )( void * ) noexcept ) noexcept
{
	return 0;
}

static int32_t fakeQueryOutputDevice( void *pUserData, void *, int32_t *pDriver, uint64_t *pPhysicalId ) noexcept
{
	( void )pUserData;
	*pDriver = 0;
	*pPhysicalId = UINT64_C( 0xAA55 );
	return 0;
}

static SIRFMODNativeOps makeContextOps( SIRFMODVoiceFixture *pFixture ) noexcept
{
	return { 3,
	         0x00020400,
	         pFixture,

	         testContextCreate,
	         testContextGetCore,
	         testContextVersion,
	         testContextGetDrivers,
	         testContextSetDriver,
	         fakeQueryOutputDevice,
	         testContextNoSound,
	         testContextInitialize,
	         testContextUpdate,
	         testContextRelease,
	         testContextDeviceLossCallback };
}

static int32_t testResolve( void *pData, void *pStudio, const char *szPath, void **ppDescription ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture );
	++pFixture->nResolveCalls;
	if ( pFixture->nFailResolve != 0 ) {
		--pFixture->nFailResolve;
		return -41;
	}
	if ( strcmp( szPath, "event:/A" ) == 0 ) {
		*ppDescription = &pFixture->instances[6];
	} else if ( strcmp( szPath, "event:/B" ) == 0 ) {
		*ppDescription = &pFixture->instances[7];
	} else {
		return -42;
	}
	return 0;
}
static int32_t testCreateInstance( void *pData, void *pDescription, void **ppInstance ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pDescription == &pFixture->instances[6] || pDescription == &pFixture->instances[7] );
	++pFixture->nCreateCalls;
	if ( pFixture->nFailCreate != 0 ) {
		--pFixture->nFailCreate;
		return -43;
	}
	for ( uint32_t i = 0; i < 6; ++i ) {
		if ( !pFixture->instances[i].bUsed ) {
			pFixture->instances[i].bUsed = true;
			pFixture->instances[i].bStopped = false;
			*ppInstance = &pFixture->instances[i];
			return 0;
		}
	}
	return -44;
}
static int32_t testStart( void *pData, void * ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	++pFixture->nStartCalls;
	if ( pFixture->nFailStart != 0 ) {
		--pFixture->nFailStart;
		return -45;
	}
	return 0;
}
static int32_t testStop( void *pData, void *pInstance, sirAudioStopMode_t eMode ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	++pFixture->nStopCalls;
	if ( pFixture->nFailStop != 0 ) {
		--pFixture->nFailStop;
		return -46;
	}
	if ( eMode == AudioStopImmediate ) {
		( ( SIRFMODTestInstance * )pInstance )->bStopped = true;
	}
	return 0;
}
static int32_t testIsStopped( void *pData, void *pInstance, uint8_t *pbStopped ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	if ( pFixture->nFailPoll != 0 ) {
		--pFixture->nFailPoll;
		return -47;
	}
	*pbStopped = ( ( SIRFMODTestInstance * )pInstance )->bStopped ? 1 : 0;
	return 0;
}
static int32_t testRelease( void *pData, void *pInstance ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	++pFixture->nReleaseCalls;
	if ( pFixture->nFailRelease != 0 ) {
		--pFixture->nFailRelease;
		return -48;
	}
	( ( SIRFMODTestInstance * )pInstance )->bUsed = false;
	return 0;
}
static SIRFMODVoiceNativeOps makeVoiceOps( SIRFMODVoiceFixture *pFixture ) noexcept
{
	return { 4,         pFixture, testResolve,   testCreateInstance,
	         testStart, testStop, testIsStopped, testRelease,
	         nullptr,   nullptr,  nullptr,       nullptr,
	         nullptr,   nullptr,  nullptr,       nullptr,
	         nullptr,   nullptr,  nullptr };
}

static int32_t testInstanceParameter( void *pData, void *pInstance, uint64_t nNativeId, float fValue ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	++pFixture->nInstanceParameterCalls;
	pFixture->nLastParameterId = nNativeId;
	pFixture->fLastParameterValue = fValue;
	if ( pFixture->nFailParameter != 0 ) {
		--pFixture->nFailParameter;
		return -55;
	}
	return 0;
}

static int32_t testGlobalParameter( void *pData, void *pStudio, uint64_t nNativeId, float fValue ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture );
	++pFixture->nGlobalParameterCalls;
	pFixture->nLastParameterId = nNativeId;
	pFixture->fLastParameterValue = fValue;
	if ( pFixture->nFailParameter != 0 ) {
		--pFixture->nFailParameter;
		return -56;
	}
	return 0;
}

static int32_t testEmitterSpatial( void *pData, void *pInstance, const SIRAudioAttributes *pAttributes ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	++pFixture->nEmitterSpatialCalls;
	if ( pFixture->nFailSpatial != 0 ) {
		--pFixture->nFailSpatial;
		return -71;
	}
	pFixture->lastSpatial = *pAttributes;
	return 0;
}

static int32_t testListenerSpatial( void *pData, void *pStudio, uint32_t iListener, const SIRAudioAttributes *pAttributes ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture );
	++pFixture->nListenerSpatialCalls;
	pFixture->iLastListener = iListener;
	pFixture->lastSpatial = *pAttributes;
	return 0;
}

static int32_t testListenerCount( void *pData, void *pStudio, uint32_t nListeners ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture && nListeners == 1 );
	++pFixture->nListenerCountCalls;
	return 0;
}

static int32_t testListenerWeight( void *pData, void *pStudio, uint32_t iListener, float fWeight ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture && iListener == 0 );
	++pFixture->nListenerWeightCalls;
	pFixture->fListenerWeight = fWeight;
	return 0;
}

static int32_t testAdvancedVolume( void *pData, void *pInstance, float fVolume ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	++pFixture->nAdvancedVolumeCalls;
	if ( pFixture->nFailAdvanced != 0 ) {
		--pFixture->nFailAdvanced;
		return -91;
	}
	pFixture->fAdvancedVolume = fVolume;
	return 0;
}

static int32_t testAdvancedPitch( void *pData, void *pInstance, float fPitch ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	++pFixture->nAdvancedPitchCalls;
	pFixture->fAdvancedPitch = fPitch;
	return 0;
}

static int32_t testAdvancedPaused( void *pData, void *pInstance, uint8_t bPaused ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	++pFixture->nAdvancedPauseCalls;
	pFixture->bAdvancedPaused = bPaused;
	return 0;
}

static int32_t testAdvancedSeek( void *pData, void *pInstance, int32_t nMilliseconds ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	++pFixture->nAdvancedSeekCalls;
	pFixture->nAdvancedTimeline = nMilliseconds;
	return 0;
}

static int32_t testAdvancedQuery( void *pData, void *pInstance, int32_t *pnMilliseconds ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pInstance != nullptr );
	*pnMilliseconds = pFixture->nAdvancedTimeline;
	return 0;
}

static void testAdvancedInstanceControls( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceNativeOps nativeOps = makeVoiceOps( &fixture );
	nativeOps.setInstanceVolume = testAdvancedVolume;
	nativeOps.setInstancePitch = testAdvancedPitch;
	nativeOps.setInstancePaused = testAdvancedPaused;
	nativeOps.setInstanceTimeline = testAdvancedSeek;
	nativeOps.getInstanceTimeline = testAdvancedQuery;
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, nativeOps, 1 ) == AudioOk );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 0, 16, 4, 4, 0 };
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	SIRAudioPlayingHandle playing = {};
	checkVoice( audio.playEvent( 10, {}, playing ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( audio.setPlayingVolume( playing, -0.1f ) == AudioInvalidArgument );
	checkVoice( audio.setPlayingPitch( playing, 0.0f ) == AudioInvalidArgument );
	checkVoice( audio.seekPlayingTimeline( playing, 0x80000000U ) == AudioInvalidArgument );
	checkVoice( audio.setPlayingVolume( playing, 0.5f ) == AudioPending );
	checkVoice( audio.setPlayingPitch( playing, 1.25f ) == AudioPending );
	checkVoice( audio.setPlayingPaused( playing, true ) == AudioPending );
	checkVoice( audio.seekPlayingTimeline( playing, 1234 ) == AudioPending );
	checkVoice( audio.update() == 4 );
	checkVoice( fixture.fAdvancedVolume == 0.5f && fixture.fAdvancedPitch == 1.25f );
	checkVoice( fixture.bAdvancedPaused == 1 && fixture.nAdvancedTimeline == 1234 );
	uint32_t nTimeline = 0;
	checkVoice( backend.getPlayingTimeline( playing, nTimeline ) == AudioOk && nTimeline == 1234 );
	fixture.nFailAdvanced = 1;
	checkVoice( audio.setPlayingVolume( playing, 0.75f ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( fixture.nAdvancedVolumeCalls == 2 && fixture.fAdvancedVolume == 0.5f );
	checkVoice( audio.setPlayingPaused( playing, false ) == AudioPending );
	checkVoice( audio.setPlayingPitch( playing, 0.8f ) == AudioPending );
	checkVoice( audio.seekPlayingTimeline( playing, 200 ) == AudioPending );
	checkVoice( audio.update() == 3 );
	checkVoice( fixture.bAdvancedPaused == 0 && fixture.fAdvancedPitch == 0.8f );
	checkVoice( backend.getPlayingTimeline( playing, nTimeline ) == AudioOk && nTimeline == 200 );
	checkVoice( audio.stopEvent( playing, AudioStopImmediate ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( backend.getPlayingTimeline( playing, nTimeline ) == AudioInvalidHandle );
	checkVoice( audio.setPlayingVolume( playing, 0.5f ) == AudioInvalidHandle );
	audio.shutdown();
	checkVoice( context.shutdown() == FmodOk );
}

static void testParameterDispatch( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceNativeOps nativeOps = makeVoiceOps( &fixture );
	nativeOps.setInstanceParameter = testInstanceParameter;
	nativeOps.setGlobalParameter = testGlobalParameter;
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, nativeOps, 1, 2 ) == AudioOk );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 1, 0, 8, 4, 2, 0 };
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	checkVoice( backend.registerParameter( 200, 0x1111222233334444ULL, AudioControlGlobal ) == AudioOk );
	checkVoice( backend.registerParameter( 100, 0x5555666677778888ULL, AudioControlPlaying ) == AudioOk );
	checkVoice( backend.registerParameter( 100, 9, AudioControlPlaying ) == AudioInvalidArgument );
	checkVoice( backend.registerParameter( 300, 9, AudioControlPlaying ) == AudioCapacity );
	checkVoice( backend.registerParameter( 0, 9, AudioControlPlaying ) == AudioInvalidArgument );
	checkVoice( backend.registerParameter( 400, 0, AudioControlGlobal ) == AudioInvalidArgument );
	checkVoice( backend.registerParameter( 400, 9, AudioControlEmitter ) == AudioInvalidArgument );
	checkVoice( audio.setGlobalParameter( 200, 0.25f ) == AudioPending );
	audio.update();
	checkVoice( fixture.nGlobalParameterCalls == 1 );
	checkVoice( fixture.nLastParameterId == 0x1111222233334444ULL && fixture.fLastParameterValue == 0.25f );
	SIRAudioPlayingHandle playing = {};
	checkVoice( audio.playEvent( 10, {}, playing ) == AudioPending );
	audio.update();
	checkVoice( audio.setParameter( playing, 100, 0.75f ) == AudioPending );
	audio.update();
	checkVoice( fixture.nInstanceParameterCalls == 1 );
	checkVoice( fixture.nLastParameterId == 0x5555666677778888ULL && fixture.fLastParameterValue == 0.75f );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	const SIRAudioBackendOps backendOps = SIRFMODVoiceBackend::getBackendOps();
	SIRAudioCommand invalid = {};
	invalid.eType = AudioCommandSetParameter;
	invalid.hPlaying = playing;
	invalid.nControlId = 200;
	checkVoice( backendOps.submit( &backend, &invalid, 1 ) == AudioUnsupported );
	invalid.eType = AudioCommandSetGlobalParameter;
	invalid.nControlId = 100;
	checkVoice( backendOps.submit( &backend, &invalid, 1 ) == AudioUnsupported );
	checkVoice( fixture.nGlobalParameterCalls == 1 && fixture.nInstanceParameterCalls == 1 );
	fixture.nFailParameter = 1;
	SIRAudioCommand failed = {};
	failed.eType = AudioCommandSetParameter;
	failed.hPlaying = playing;
	failed.nControlId = 100;
	failed.fValue = 0.5f;
	checkVoice( backendOps.submit( &backend, &failed, 1 ) == AudioBackendError );
	checkVoice( backend.getLastNativeResult() == -55 );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	checkVoice( backend.unregisterParameter( 100 ) == AudioOk );
	checkVoice( backend.unregisterParameter( 100 ) == AudioInvalidArgument );
	checkVoice( backend.unregisterParameter( 200 ) == AudioOk );
	checkVoice( audio.stopEvent( playing, AudioStopImmediate ) == AudioPending );
	audio.update();
	audio.shutdown();
	checkVoice( context.shutdown() == FmodOk );
}

static void testSpatialDriver( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceNativeOps nativeOps = makeVoiceOps( &fixture );
	nativeOps.setInstanceSpatial = testEmitterSpatial;
	nativeOps.setListenerSpatial = testListenerSpatial;
	nativeOps.setListenerCount = testListenerCount;
	nativeOps.setListenerWeight = testListenerWeight;
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, nativeOps, 1, 0, 2, 1 ) == AudioOk );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 2, 8, 4, 4, 1 };
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	checkVoice( fixture.nListenerCountCalls == 1 );
	checkVoice( fixture.nListenerWeightCalls == 1 && fixture.fListenerWeight == 0.0f );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	SIRAudioEmitterHandle emitter = {};
	SIRAudioListenerHandle listener = {};
	checkVoice( audio.registerEmitter( emitter ) == AudioOk );
	checkVoice( audio.registerListener( listener ) == AudioOk );
	SIRAudioAttributes attributes = {};
	attributes.fPosition[0] = 19.0f;
	attributes.fForward[2] = -1.0f;
	attributes.fUp[1] = 1.0f;
	checkVoice( audio.setEmitterAttributes( emitter, attributes ) == AudioPending );
	checkVoice( audio.setListenerAttributes( listener, attributes ) == AudioPending );
	audio.update();
	checkVoice( fixture.nListenerSpatialCalls == 1 && fixture.nListenerWeightCalls == 2 );
	checkVoice( fixture.fListenerWeight == 1.0f );
	SIRAudioPlayingHandle playing = {};
	checkVoice( audio.playEvent( 10, emitter, playing ) == AudioPending );
	audio.update();
	checkVoice( fixture.nEmitterSpatialCalls == 1 && fixture.lastSpatial.fPosition[0] == 19.0f );
	checkVoice( audio.releaseEmitter( emitter ) == AudioBusy );
	attributes.fPosition[0] = 25.0f;
	fixture.nFailSpatial = 1;
	checkVoice( audio.setEmitterAttributes( emitter, attributes ) == AudioPending );
	audio.update();
	checkVoice( fixture.nEmitterSpatialCalls >= 2 );
	audio.update();
	checkVoice( fixture.lastSpatial.fPosition[0] == 25.0f );
	checkVoice( audio.stopEvent( playing, AudioStopImmediate ) == AudioPending );
	audio.update();
	checkVoice( audio.releaseEmitter( emitter ) == AudioPending );
	checkVoice( audio.releaseListener( listener ) == AudioPending );
	audio.update();
	checkVoice( fixture.fListenerWeight == 0.0f );
	checkVoice( fixture.nListenerWeightCalls >= 3 );
	audio.shutdown();
	checkVoice( context.shutdown() == FmodOk );
}

static void testEmitterParameterDispatch( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceNativeOps nativeOps = makeVoiceOps( &fixture );
	nativeOps.setInstanceParameter = testInstanceParameter;
	nativeOps.setGlobalParameter = testGlobalParameter;
	nativeOps.setInstanceSpatial = testEmitterSpatial;
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, nativeOps, 1, 1, 2, 0, 1 ) == AudioOk );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 2, 8, 4, 4, 0 };
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	checkVoice( backend.registerParameter( 99, 0xABCDEF1234ULL, AudioControlEmitter ) == AudioOk );
	SIRAudioEmitterHandle first = {};
	SIRAudioEmitterHandle second = {};
	checkVoice( audio.registerEmitter( first ) == AudioOk );
	checkVoice( audio.registerEmitter( second ) == AudioOk );
	checkVoice( audio.setEmitterParameter( first, 99, 0.25f ) == AudioPending );
	audio.update();
	checkVoice( fixture.nInstanceParameterCalls == 0 );
	SIRAudioCommand command = {};
	command.eType = AudioCommandSetEmitterParameter;
	command.hEmitter = second;
	command.nControlId = 99;
	command.fValue = 0.5f;
	const SIRAudioBackendOps ops = SIRFMODVoiceBackend::getBackendOps();
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioCapacity );
	command.nControlId = 123;
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioUnsupported );
	command.nControlId = 99;
	command.hEmitter.nGeneration = 0;
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioInvalidHandle );
	SIRAudioPlayingHandle playing = {};
	checkVoice( audio.playEvent( 10, first, playing ) == AudioPending );
	audio.update();
	checkVoice( fixture.nInstanceParameterCalls == 1 );
	checkVoice( fixture.nLastParameterId == 0xABCDEF1234ULL && fixture.fLastParameterValue == 0.25f );
	checkVoice( audio.setEmitterParameter( first, 99, 0.5f ) == AudioPending );
	audio.update();
	checkVoice( fixture.nInstanceParameterCalls == 2 && fixture.fLastParameterValue == 0.5f );
	fixture.nFailParameter = 2;
	checkVoice( audio.setEmitterParameter( first, 99, 0.75f ) == AudioPending );
	audio.update();
	checkVoice( fixture.nFailParameter == 0 );
	audio.update();
	checkVoice( fixture.fLastParameterValue == 0.75f );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	checkVoice( audio.stopEvent( playing, AudioStopImmediate ) == AudioPending );
	audio.update();
	checkVoice( audio.releaseEmitter( first ) == AudioPending );
	audio.update();
	command.hEmitter = second;
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioOk );
	SIRAudioPlayingHandle next = {};
	checkVoice( audio.playEvent( 10, second, next ) == AudioPending );
	audio.update();
	checkVoice( fixture.fLastParameterValue == 0.5f );
	checkVoice( backend.unregisterParameter( 99 ) == AudioOk );
	checkVoice( audio.stopEvent( next, AudioStopImmediate ) == AudioPending );
	audio.update();
	checkVoice( audio.releaseEmitter( second ) == AudioPending );
	audio.update();
	audio.shutdown();
	checkVoice( context.shutdown() == FmodOk );
}

static int32_t testMixerResolveBus( void *pData, void *pStudio, const char *szPath, void **ppBus ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture );
	if ( strcmp( szPath, "bus:/Master" ) != 0 ) {
		return -81;
	}
	*ppBus = &pFixture->instances[6];
	return 0;
}

static int32_t testMixerResolveVCA( void *pData, void *pStudio, const char *szPath, void **ppVCA ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture );
	if ( strcmp( szPath, "vca:/Music" ) != 0 ) {
		return -82;
	}
	*ppVCA = &pFixture->instances[7];
	return 0;
}

static int32_t testMixerBusVolume( void *pData, void *pBus, float fVolume ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pBus == &pFixture->instances[6] );
	++pFixture->nBusVolumeCalls;
	if ( pFixture->nFailMixerVolume != 0 ) {
		--pFixture->nFailMixerVolume;
		return -85;
	}
	pFixture->fBusVolume = fVolume;
	return 0;
}

static int32_t testMixerBusMute( void *pData, void *pBus, uint8_t bMute ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pBus == &pFixture->instances[6] );
	++pFixture->nBusMuteCalls;
	pFixture->bBusMuted = bMute;
	return 0;
}

static int32_t testMixerVCAVolume( void *pData, void *pVCA, float fVolume ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pVCA == &pFixture->instances[7] );
	++pFixture->nVCAVolumeCalls;
	pFixture->fVCAVolume = fVolume;
	return 0;
}

static SIRFMODMixerNativeOps testMixerOps( SIRFMODVoiceFixture *pFixture ) noexcept
{
	return { 1, pFixture, testMixerResolveBus, testMixerResolveVCA, testMixerBusVolume, testMixerBusMute, testMixerVCAVolume };
}

static int32_t testSnapshotResolve( void *pData, void *pStudio, const char *szPath, void **ppDescription ) noexcept
{
	SIRFMODVoiceFixture *pFixture = ( SIRFMODVoiceFixture * )pData;
	checkVoice( pStudio == pFixture );
	if ( strcmp( szPath, "snapshot:/Storm" ) != 0 ) {
		return -83;
	}
	*ppDescription = &pFixture->instances[7];
	return 0;
}

static SIRFMODSnapshotNativeOps testSnapshotOps( SIRFMODVoiceFixture *pFixture ) noexcept
{
	return { 1, pFixture, testSnapshotResolve, testCreateInstance, testStart, testStop, testRelease };
}

static void testPortableMixerAndSnapshotRouting( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );

	SIRFMODMixerBackend mixer;
	checkVoice( mixer.configure( &context, pAllocator, testMixerOps( &fixture ), 2 ) == AudioOk );
	checkVoice( mixer.initialize() == AudioOk );
	checkVoice( mixer.registerBus( 42, "bus:/Master" ) == AudioOk );
	checkVoice( mixer.registerVCA( 43, "vca:/Music" ) == AudioOk );
	SIRFMODSnapshotBackend snapshots;
	checkVoice( snapshots.configure( &context, pAllocator, testSnapshotOps( &fixture ), 1 ) == AudioOk );
	checkVoice( snapshots.initialize() == AudioOk );
	checkVoice( snapshots.registerSnapshot( 77, "snapshot:/Storm" ) == AudioOk );

	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, makeVoiceOps( &fixture ), 1 ) == AudioOk );
	SIRFMODSnapshotBackend uninitializedSnapshots;
	checkVoice( backend.bindControllers( &mixer, &uninitializedSnapshots ) == AudioInvalidArgument );
	checkVoice( backend.bindControllers( &mixer, &snapshots ) == AudioOk );

	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 0, 16, 4, 4, 0 };
	checkVoice( audio.setBusVolume( 42, 0.5f ) == AudioNotInitialized );
	checkVoice( audio.startSnapshot( 77 ) == AudioNotInitialized );
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	checkVoice( backend.bindControllers( &mixer, &snapshots ) == AudioBusy );

	checkVoice( audio.setBusVolume( 0, 0.5f ) == AudioInvalidArgument );
	checkVoice( audio.setBusVolume( 42, -0.5f ) == AudioInvalidArgument );
	checkVoice( audio.setBusVolume( 42, std::numeric_limits<float>::quiet_NaN() ) == AudioInvalidArgument );
	checkVoice( audio.setVCAVolume( 43, 1.5f ) == AudioInvalidArgument );
	checkVoice( audio.setBusMute( 0, true ) == AudioInvalidArgument );
	checkVoice( audio.startSnapshot( 0 ) == AudioInvalidArgument );
	checkVoice( audio.stopSnapshot( 77, ( sirAudioStopMode_t )9 ) == AudioInvalidArgument );

	checkVoice( audio.setBusVolume( 42, 0.5f ) == AudioPending );
	checkVoice( audio.setBusMute( 42, true ) == AudioPending );
	checkVoice( audio.setVCAVolume( 43, 0.25f ) == AudioPending );
	checkVoice( audio.startSnapshot( 77 ) == AudioPending );
	checkVoice( audio.update() == 4 );
	checkVoice( fixture.nBusVolumeCalls == 1 && fixture.fBusVolume == 0.5f );
	checkVoice( fixture.nBusMuteCalls == 1 && fixture.bBusMuted == 1 );
	checkVoice( fixture.nVCAVolumeCalls == 1 && fixture.fVCAVolume == 0.25f );
	checkVoice( snapshots.getActiveInstanceCount() == 1 );

	fixture.nFailStop = 1;
	checkVoice( audio.stopSnapshot( 77, AudioStopAllowFade ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( snapshots.getActiveInstanceCount() == 1 );
	checkVoice( backend.getLastNativeResult() == -46 );
	checkVoice( audio.stopSnapshot( 77, AudioStopImmediate ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( snapshots.getActiveInstanceCount() == 0 );

	fixture.nFailMixerVolume = 1;
	checkVoice( audio.setBusVolume( 42, 0.75f ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( fixture.fBusVolume == 0.5f && backend.getLastNativeResult() == -85 );
	checkVoice( audio.setBusVolume( 42, 0.75f ) == AudioPending );
	checkVoice( audio.update() == 1 && fixture.fBusVolume == 0.75f );

	checkVoice( audio.startSnapshot( 77 ) == AudioPending );
	checkVoice( audio.stopSnapshot( 77, AudioStopAllowFade ) == AudioPending );
	checkVoice( audio.update() == 2 );
	checkVoice( snapshots.getActiveInstanceCount() == 0 );
	audio.shutdown();
	checkVoice( snapshots.shutdown() == AudioOk );
	mixer.shutdown();
	checkVoice( context.shutdown() == FmodOk );
}

static void testVoiceLifecycle( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, makeVoiceOps( &fixture ), 2 ) == AudioOk );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 0, 8, 4, 4, 0 };
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	checkVoice( backend.registerEvent( 5, "event:/B" ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioInvalidArgument );
	checkVoice( backend.registerEvent( 20, "event:/A" ) == AudioCapacity );
	checkVoice( backend.unregisterEvent( 888 ) == AudioInvalidArgument );
	checkVoice( backend.unregisterEvent( 5 ) == AudioOk );
	checkVoice( backend.registerEvent( 5, "event:/B" ) == AudioOk );
	SIRAudioPlayingHandle first = {};
	checkVoice( audio.playEvent( 10, {}, first ) == AudioPending );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( audio.update() == 1 );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	checkVoice( audio.getPlaybackState( first, eState ) == AudioOk && eState == AudioPlaybackPlaying );
	checkVoice( backend.unregisterEvent( 10 ) == AudioBusy );
	fixture.instances[0].bStopped = true;
	checkVoice( audio.update() == 0 );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( audio.getPlaybackState( first, eState ) == AudioOk && eState == AudioPlaybackFinished );
	checkVoice( backend.unregisterEvent( 10 ) == AudioOk );
	SIRAudioPlayingHandle missing = {};
	checkVoice( audio.playEvent( 10, {}, missing ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( audio.getPlaybackState( missing, eState ) == AudioOk && eState == AudioPlaybackFailed );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	SIRAudioPlayingHandle next = {};
	checkVoice( audio.playEvent( 5, {}, next ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( backend.unregisterEvent( 5 ) == AudioBusy );
	fixture.nFailStop = 1;
	checkVoice( audio.stopEvent( next, AudioStopImmediate ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( audio.getPlaybackState( next, eState ) == AudioOk && eState == AudioPlaybackPlaying );
	fixture.nFailRelease = 1;
	checkVoice( audio.stopEvent( next, AudioStopImmediate ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	checkVoice( audio.getPlaybackState( next, eState ) == AudioOk && eState == AudioPlaybackStopping );
	checkVoice( audio.update() == 0 );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( audio.getPlaybackState( next, eState ) == AudioOk && eState == AudioPlaybackFinished );
	checkVoice( backend.unregisterEvent( 5 ) == AudioOk );
	checkVoice( fixture.nCreateCalls == 2 );
	checkVoice( fixture.nStartCalls == 2 );
	audio.shutdown();
	checkVoice( context.shutdown() == FmodOk );
	checkVoice( !fixture.bStudioOwned );
}

static void testVoiceFailures( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, makeVoiceOps( &fixture ), 2 ) == AudioOk );
	SIRAudioSystem audio;
	const SIRAudioSystemConfig config = { 2, 0, 8, 4, 4, 0 };
	checkVoice( audio.initialize( config, pAllocator, SIRFMODVoiceBackend::getBackendOps(), &backend ) == AudioOk );
	fixture.nFailResolve = 1;
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioBackendError );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	fixture.nFailCreate = 1;
	SIRAudioPlayingHandle playing = {};
	sirAudioPlaybackState_t eState = AudioPlaybackFree;
	checkVoice( audio.playEvent( 10, {}, playing ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( audio.getPlaybackState( playing, eState ) == AudioOk && eState == AudioPlaybackFailed );
	fixture.nFailStart = 1;
	checkVoice( audio.playEvent( 10, {}, playing ) == AudioPending );
	checkVoice( audio.update() == 1 );
	checkVoice( audio.getPlaybackState( playing, eState ) == AudioOk && eState == AudioPlaybackFailed );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( audio.playEvent( 10, {}, playing ) == AudioPending );
	checkVoice( audio.update() == 1 );
	fixture.nFailPoll = 1;
	fixture.instances[0].bStopped = true;
	checkVoice( audio.update() == 0 );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	checkVoice( audio.update() == 0 );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( audio.getPlaybackState( playing, eState ) == AudioOk && eState == AudioPlaybackFinished );
	audio.shutdown();
	checkVoice( context.shutdown() == FmodOk );
}

static void testCompletionReservations( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, makeVoiceOps( &fixture ), 2 ) == AudioOk );
	const SIRAudioBackendOps ops = SIRFMODVoiceBackend::getBackendOps();
	const SIRAudioBackendConfig backendConfig = { 2, 4 };
	checkVoice( ops.initialize( &backend, &backendConfig ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	SIRAudioCommand first = {};
	first.eType = AudioCommandPlay;
	first.hPlaying = { 0, 1, 7 };
	first.nEventId = 10;
	first.nSequence = 1;
	checkVoice( ops.submit( &backend, &first, 1 ) == AudioOk );
	SIRAudioCommand second = first;
	second.hPlaying = { 1, 1, 7 };
	second.nSequence = 2;
	checkVoice( ops.submit( &backend, &second, 1 ) == AudioOk );
	SIRAudioCompletion pending[4] = {};
	checkVoice( ops.drainCompletions( &backend, pending, 4 ) == 2 );
	checkVoice( pending[0].eType == AudioCompletionStarted );
	checkVoice( pending[1].eType == AudioCompletionStarted );
	fixture.instances[0].bStopped = true;
	fixture.instances[1].bStopped = true;
	ops.update( &backend );
	checkVoice( ops.drainCompletions( &backend, pending, 4 ) == 2 );
	checkVoice( pending[0].eType == AudioCompletionFinished );
	checkVoice( pending[1].eType == AudioCompletionFinished );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( ops.submit( &backend, &second, 2 ) == AudioInvalidArgument );
	ops.shutdown( &backend );
	checkVoice( context.shutdown() == FmodOk );
}

static void testStartFailureCleanupRetry( const SIRContainerAllocator *pAllocator )
{
	SIRFMODVoiceFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig contextConfig = { 16, -1, 1, 1, 0, 0 };
	checkVoice( context.initialize( contextConfig, makeContextOps( &fixture ) ) == FmodOk );
	SIRFMODVoiceBackend backend;
	checkVoice( backend.configure( &context, pAllocator, makeVoiceOps( &fixture ), 1 ) == AudioOk );
	const SIRAudioBackendOps ops = SIRFMODVoiceBackend::getBackendOps();
	const SIRAudioBackendConfig backendConfig = { 1, 2 };
	checkVoice( ops.initialize( &backend, &backendConfig ) == AudioOk );
	checkVoice( backend.registerEvent( 10, "event:/A" ) == AudioOk );
	SIRAudioCommand command = {};
	command.eType = AudioCommandPlay;
	command.hPlaying = { 0, 1, 7 };
	command.nEventId = 10;
	command.nSequence = 1;
	fixture.nFailStart = 1;
	fixture.nFailRelease = 2;
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioBackendError );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioCapacity );
	ops.update( &backend );
	checkVoice( backend.getActiveVoiceCount() == 1 );
	ops.update( &backend );
	checkVoice( backend.getActiveVoiceCount() == 0 );
	checkVoice( ops.submit( &backend, &command, 1 ) == AudioOk );
	SIRAudioCompletion completion = {};
	checkVoice( ops.drainCompletions( &backend, &completion, 1 ) == 1 );
	checkVoice( completion.eType == AudioCompletionStarted );
	fixture.instances[0].bStopped = true;
	ops.update( &backend );
	checkVoice( ops.drainCompletions( &backend, &completion, 1 ) == 1 );
	checkVoice( completion.eType == AudioCompletionFinished );
	ops.shutdown( &backend );
	checkVoice( context.shutdown() == FmodOk );
}

int main( void )
{
	const SIRContainerAllocator allocator = { nullptr, testVoiceAllocate, testVoiceDeallocate, 0, 0 };
	testVoiceLifecycle( &allocator );
	testParameterDispatch( &allocator );
	testAdvancedInstanceControls( &allocator );
	testSpatialDriver( &allocator );
	testEmitterParameterDispatch( &allocator );
	testPortableMixerAndSnapshotRouting( &allocator );
	testVoiceFailures( &allocator );
	testCompletionReservations( &allocator );
	testStartFailureCleanupRetry( &allocator );
	checkVoice( s_nAllocations == 0 );
	return 0;
}
