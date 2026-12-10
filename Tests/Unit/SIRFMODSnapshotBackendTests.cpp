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

#include <Audio/FMOD/SIRFMODSnapshotBackend.h>

#include <stdlib.h>
#include <string.h>

struct SIRFMODSnapshotFixtureInstance
{
	uint8_t bAllocated;
	uint8_t bPlaying;
};
struct SIRFMODSnapshotFixture
{
	SIRFMODSnapshotFixtureInstance instances[4] = {};
	uint32_t nDescription = 7;
	uint32_t nResolves = 0;
	uint32_t nCreates = 0;
	uint32_t nStarts = 0;
	uint32_t nStops = 0;
	uint32_t nReleases = 0;
	uint32_t nFailResolve = 0;
	uint32_t nFailCreate = 0;
	uint32_t nFailStart = 0;
	uint32_t nFailStop = 0;
	uint32_t nFailRelease = 0;
	sirAudioStopMode_t eLastStop = AudioStopImmediate;
	bool bStudioAlive = false;
};
static uint32_t s_nSnapshotAllocations = 0;
static bool s_bSnapshotRejectAllocation = false;

static void checkSnapshot( bool bValue ) noexcept
{
	if ( !bValue ) {
		abort();
	}
}

static void *snapshotAllocate( void *, size_t nBytes, size_t ) noexcept
{
	if ( s_bSnapshotRejectAllocation ) {
		return nullptr;
	}
	void *pMemory = malloc( nBytes );
	if ( pMemory != nullptr ) {
		++s_nSnapshotAllocations;
	}
	return pMemory;
}

static void snapshotDeallocate( void *, void *pMemory, size_t, size_t ) noexcept
{
	if ( pMemory != nullptr ) {
		--s_nSnapshotAllocations;
		free( pMemory );
	}
}

static int32_t snapshotStudioCreate( void *pData, void **ppStudio ) noexcept
{
	SIRFMODSnapshotFixture *pFixture = ( SIRFMODSnapshotFixture * )pData;
	pFixture->bStudioAlive = true;
	*ppStudio = pFixture;
	return 0;
}

static int32_t snapshotGetCore( void *pData, void *pStudio, void **ppCore ) noexcept
{
	checkSnapshot( pData == pStudio );
	*ppCore = pData;
	return 0;
}

static int32_t snapshotGetVersion( void *, void *, uint32_t *pVersion ) noexcept
{
	*pVersion = 0x00020400;
	return 0;
}

static int32_t snapshotGetDriverCount( void *, void *, int32_t *pCount ) noexcept
{
	*pCount = 1;
	return 0;
}

static int32_t snapshotSetDriver( void *, void *, int32_t ) noexcept
{
	return 0;
}

static int32_t snapshotSetNoSound( void *, void * ) noexcept
{
	return 0;
}

static int32_t snapshotStudioInitialize( void *, void *, const SIRFMODContextConfig * ) noexcept
{
	return 0;
}

static int32_t snapshotStudioUpdate( void *, void * ) noexcept
{
	return 0;
}

static int32_t snapshotStudioRelease( void *pData, void *pStudio ) noexcept
{
	checkSnapshot( pData == pStudio );
	( ( SIRFMODSnapshotFixture * )pData )->bStudioAlive = false;
	return 0;
}

static int32_t snapshotRegisterDeviceLoss( void *, void *, void *, void ( * )( void * ) noexcept ) noexcept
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

static SIRFMODNativeOps makeSnapshotContextOps( SIRFMODSnapshotFixture *pFixture ) noexcept
{
	return { 3,
	         0x00020400,
	         pFixture,
	         snapshotStudioCreate,
	         snapshotGetCore,
	         snapshotGetVersion,
	         snapshotGetDriverCount,
	         snapshotSetDriver,
	         fakeQueryOutputDevice,
	         snapshotSetNoSound,
	         snapshotStudioInitialize,
	         snapshotStudioUpdate,
	         snapshotStudioRelease,
	         snapshotRegisterDeviceLoss };
}

static int32_t snapshotResolve( void *pData, void *pStudio, const char *szPath, void **ppDescription ) noexcept
{
	SIRFMODSnapshotFixture *pFixture = ( SIRFMODSnapshotFixture * )pData;
	checkSnapshot( pStudio == pFixture );
	++pFixture->nResolves;
	if ( pFixture->nFailResolve != 0 ) {
		--pFixture->nFailResolve;
		return -21;
	}
	if ( strcmp( szPath, "snapshot:/Storm" ) != 0 && strcmp( szPath, "snapshot:/Combat" ) != 0 ) {
		return -22;
	}
	*ppDescription = &pFixture->nDescription;
	return 0;
}

static int32_t snapshotCreate( void *pData, void *pDescription, void **ppInstance ) noexcept
{
	SIRFMODSnapshotFixture *pFixture = ( SIRFMODSnapshotFixture * )pData;
	checkSnapshot( pDescription == &pFixture->nDescription );
	++pFixture->nCreates;
	for ( uint32_t iInstance = 0; iInstance < 4; ++iInstance ) {
		SIRFMODSnapshotFixtureInstance& instance = pFixture->instances[iInstance];
		if ( instance.bAllocated != 0 ) {
			continue;
		}
		instance.bAllocated = 1;
		instance.bPlaying = 0;
		*ppInstance = &instance;
		if ( pFixture->nFailCreate != 0 ) {
			--pFixture->nFailCreate;
			return -31;
		}
		return 0;
	}
	return -32;
}

static int32_t snapshotStart( void *pData, void *pInstance ) noexcept
{
	SIRFMODSnapshotFixture *pFixture = ( SIRFMODSnapshotFixture * )pData;
	SIRFMODSnapshotFixtureInstance *pSlot = ( SIRFMODSnapshotFixtureInstance * )pInstance;
	checkSnapshot( pSlot->bAllocated != 0 );
	++pFixture->nStarts;
	if ( pFixture->nFailStart != 0 ) {
		--pFixture->nFailStart;
		return -41;
	}
	pSlot->bPlaying = 1;
	return 0;
}

static int32_t snapshotStop( void *pData, void *pInstance, sirAudioStopMode_t eMode ) noexcept
{
	SIRFMODSnapshotFixture *pFixture = ( SIRFMODSnapshotFixture * )pData;
	SIRFMODSnapshotFixtureInstance *pSlot = ( SIRFMODSnapshotFixtureInstance * )pInstance;
	checkSnapshot( pSlot->bAllocated != 0 && pSlot->bPlaying != 0 );
	++pFixture->nStops;
	pFixture->eLastStop = eMode;
	if ( pFixture->nFailStop != 0 ) {
		--pFixture->nFailStop;
		return -51;
	}
	pSlot->bPlaying = 0;
	return 0;
}

static int32_t snapshotRelease( void *pData, void *pInstance ) noexcept
{
	SIRFMODSnapshotFixture *pFixture = ( SIRFMODSnapshotFixture * )pData;
	SIRFMODSnapshotFixtureInstance *pSlot = ( SIRFMODSnapshotFixtureInstance * )pInstance;
	checkSnapshot( pSlot->bAllocated != 0 );
	++pFixture->nReleases;
	if ( pFixture->nFailRelease != 0 ) {
		--pFixture->nFailRelease;
		return -61;
	}
	pSlot->bAllocated = 0;
	pSlot->bPlaying = 0;
	return 0;
}

static SIRFMODSnapshotNativeOps makeSnapshotOps( SIRFMODSnapshotFixture *pFixture ) noexcept
{
	return { 1, pFixture, snapshotResolve, snapshotCreate, snapshotStart, snapshotStop, snapshotRelease };
}

static void testSnapshotLifecycle( const SIRContainerAllocator *pAllocator )
{
	SIRFMODSnapshotFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 16, -1, 1, 1, 0, 0 };
	checkSnapshot( context.initialize( config, makeSnapshotContextOps( &fixture ) ) == FmodOk );
	SIRFMODSnapshotBackend snapshots;
	SIRFMODSnapshotNativeOps ops = makeSnapshotOps( &fixture );
	ops.nAbiVersion = 2;
	checkSnapshot( snapshots.configure( &context, pAllocator, ops, 2 ) == AudioInvalidArgument );
	checkSnapshot( snapshots.configure( &context, pAllocator, makeSnapshotOps( &fixture ), 0 ) == AudioInvalidArgument );
	checkSnapshot( snapshots.configure( &context, pAllocator, makeSnapshotOps( &fixture ), 2 ) == AudioOk );
	checkSnapshot( snapshots.initialize() == AudioOk );
	checkSnapshot( snapshots.initialize() == AudioNotInitialized );
	checkSnapshot( snapshots.registerSnapshot( 0, "snapshot:/Storm" ) == AudioInvalidArgument );
	checkSnapshot( snapshots.registerSnapshot( 30, nullptr ) == AudioInvalidArgument );
	checkSnapshot( snapshots.registerSnapshot( 30, "event:/Noise" ) == AudioInvalidArgument );
	checkSnapshot( snapshots.registerSnapshot( 30, "snapshot:/" ) == AudioInvalidArgument );
	fixture.nFailResolve = 1;
	checkSnapshot( snapshots.registerSnapshot( 30, "snapshot:/Storm" ) == AudioBackendError );
	checkSnapshot( snapshots.getLastNativeResult() == -21 && snapshots.getSnapshotCount() == 0 );
	checkSnapshot( snapshots.registerSnapshot( 30, "snapshot:/Storm" ) == AudioOk );
	checkSnapshot( snapshots.registerSnapshot( 10, "snapshot:/Combat" ) == AudioOk );
	checkSnapshot( context.getBorrowedBankObjectCount() == 2 );
	checkSnapshot( snapshots.registerSnapshot( 30, "snapshot:/Storm" ) == AudioInvalidArgument );
	checkSnapshot( snapshots.registerSnapshot( 40, "snapshot:/Storm" ) == AudioCapacity );

	checkSnapshot( snapshots.startSnapshot( 30 ) == AudioOk );
	checkSnapshot( snapshots.getActiveInstanceCount() == 1 );
	checkSnapshot( snapshots.startSnapshot( 30 ) == AudioBusy );
	checkSnapshot( snapshots.unregisterSnapshot( 30 ) == AudioBusy );
	checkSnapshot( snapshots.stopSnapshot( 30, ( sirAudioStopMode_t )7 ) == AudioInvalidArgument );
	fixture.nFailStop = 1;
	checkSnapshot( snapshots.stopSnapshot( 30, AudioStopAllowFade ) == AudioBackendError );
	checkSnapshot( snapshots.getLastNativeResult() == -51 && snapshots.getActiveInstanceCount() == 1 );
	fixture.nFailRelease = 1;
	checkSnapshot( snapshots.stopSnapshot( 30, AudioStopAllowFade ) == AudioBackendError );
	checkSnapshot( snapshots.getLastNativeResult() == -61 && snapshots.getActiveInstanceCount() == 1 );
	const uint32_t nStopped = fixture.nStops;
	checkSnapshot( snapshots.stopSnapshot( 30, AudioStopAllowFade ) == AudioOk );
	checkSnapshot( fixture.nStops == nStopped && fixture.eLastStop == AudioStopAllowFade );
	checkSnapshot( snapshots.getActiveInstanceCount() == 0 );
	checkSnapshot( snapshots.stopSnapshot( 30, AudioStopImmediate ) == AudioInvalidHandle );

	fixture.nFailStart = 1;
	checkSnapshot( snapshots.startSnapshot( 10 ) == AudioBackendError );
	checkSnapshot( snapshots.getLastNativeResult() == -41 && snapshots.getActiveInstanceCount() == 0 );
	fixture.nFailCreate = 1;
	fixture.nFailRelease = 1;
	checkSnapshot( snapshots.startSnapshot( 10 ) == AudioBackendError );
	checkSnapshot( snapshots.getLastNativeResult() == -61 && snapshots.getActiveInstanceCount() == 1 );
	checkSnapshot( snapshots.startSnapshot( 10 ) == AudioBusy );
	checkSnapshot( snapshots.stopSnapshot( 10, AudioStopImmediate ) == AudioOk );
	checkSnapshot( snapshots.getActiveInstanceCount() == 0 );
	checkSnapshot( snapshots.unregisterSnapshot( 10 ) == AudioOk );
	checkSnapshot( context.getBorrowedBankObjectCount() == 1 );
	checkSnapshot( snapshots.registerSnapshot( 5, "snapshot:/Combat" ) == AudioOk );
	checkSnapshot( snapshots.startSnapshot( 5 ) == AudioOk );
	checkSnapshot( snapshots.stopSnapshot( 5, AudioStopImmediate ) == AudioOk );
	checkSnapshot( fixture.eLastStop == AudioStopImmediate );
	checkSnapshot( snapshots.unregisterSnapshot( 30 ) == AudioOk );
	checkSnapshot( snapshots.unregisterSnapshot( 5 ) == AudioOk );
	checkSnapshot( snapshots.getSnapshotCount() == 0 );
	checkSnapshot( context.getBorrowedBankObjectCount() == 0 );
	checkSnapshot( snapshots.shutdown() == AudioOk );
	checkSnapshot( context.shutdown() == FmodOk );
}

static void testShutdownFailureRetry( const SIRContainerAllocator *pAllocator )
{
	SIRFMODSnapshotFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 16, -1, 1, 1, 0, 0 };
	checkSnapshot( context.initialize( config, makeSnapshotContextOps( &fixture ) ) == FmodOk );
	SIRFMODSnapshotBackend snapshots;
	checkSnapshot( snapshots.configure( &context, pAllocator, makeSnapshotOps( &fixture ), 2 ) == AudioOk );
	checkSnapshot( snapshots.initialize() == AudioOk );
	checkSnapshot( snapshots.registerSnapshot( 4, "snapshot:/Storm" ) == AudioOk );
	checkSnapshot( snapshots.startSnapshot( 4 ) == AudioOk );
	fixture.nFailStop = 1;
	checkSnapshot( snapshots.shutdown() == AudioBackendError );
	checkSnapshot( snapshots.getActiveInstanceCount() == 1 );
	fixture.nFailRelease = 1;
	checkSnapshot( snapshots.shutdown() == AudioBackendError );
	checkSnapshot( snapshots.getActiveInstanceCount() == 1 );
	checkSnapshot( snapshots.shutdown() == AudioOk );
	checkSnapshot( snapshots.getActiveInstanceCount() == 0 );
	checkSnapshot( context.shutdown() == FmodOk );
}

static void testAllocationAndEpoch( const SIRContainerAllocator *pAllocator )
{
	SIRFMODSnapshotFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 16, -1, 1, 1, 0, 0 };
	checkSnapshot( context.initialize( config, makeSnapshotContextOps( &fixture ) ) == FmodOk );
	SIRFMODSnapshotBackend snapshots;
	checkSnapshot( snapshots.configure( &context, pAllocator, makeSnapshotOps( &fixture ), 1 ) == AudioOk );
	s_bSnapshotRejectAllocation = true;
	checkSnapshot( snapshots.initialize() == AudioCapacity );
	s_bSnapshotRejectAllocation = false;
	checkSnapshot( snapshots.initialize() == AudioOk );
	checkSnapshot( snapshots.registerSnapshot( 1, "snapshot:/Storm" ) == AudioOk );
	checkSnapshot( context.getBorrowedBankObjectCount() == 1 );
	checkSnapshot( context.shutdown() == FmodBadState );
	checkSnapshot( snapshots.startSnapshot( 1 ) == AudioOk );
	checkSnapshot( context.shutdown() == FmodBadState );
	checkSnapshot( snapshots.shutdown() == AudioOk );
	checkSnapshot( context.getBorrowedBankObjectCount() == 0 );
	checkSnapshot( context.shutdown() == FmodOk );
	checkSnapshot( context.initialize( config, makeSnapshotContextOps( &fixture ) ) == FmodOk );
	checkSnapshot( snapshots.startSnapshot( 1 ) == AudioNotInitialized );
	checkSnapshot( context.shutdown() == FmodOk );
}

int main( void )
{
	const SIRContainerAllocator allocator = { nullptr, snapshotAllocate, snapshotDeallocate, 0, 0 };
	testSnapshotLifecycle( &allocator );
	testShutdownFailureRetry( &allocator );
	testAllocationAndEpoch( &allocator );
	checkSnapshot( s_nSnapshotAllocations == 0 );
	return 0;
}
