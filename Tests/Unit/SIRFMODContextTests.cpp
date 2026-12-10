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

#include <Audio/FMOD/SIRFMODContext.h>
#include <stdlib.h>

enum class SIRFMODFixtureFailure : uint8_t {
	None = 0,
	Create = 1,
	Core = 2,
	Version = 3,
	DriverCount = 4,
	Driver = 5,
	NoSound = 6,
	Initialize = 7,
	Update = 8,
	Release = 9
};

struct SIRFMODFixture
{
	uint32_t nVersion = 0x00020400;
	int32_t nDriverCount = 4;
	int32_t iSelectedDriver = -1;
	int32_t nCreateCalls = 0;
	int32_t nCoreCalls = 0;
	int32_t nReleaseCalls = 0;
	int32_t nUpdateCalls = 0;
	int32_t nInitializeCalls = 0;
	int32_t nNoSoundCalls = 0;
	bool bStudioAlive = false;
	bool bNoPhysicalGuid = false;
	bool bQueryFails = false;
	bool bFireDeviceLoss = false;
	void *pDeviceOwner = nullptr;
	void ( *pfnDeviceSignal )( void * ) noexcept = nullptr;
	bool bCoreAlive = false;
	SIRFMODFixtureFailure eFailure = SIRFMODFixtureFailure::None;
};
static void checkFMOD( bool bCondition ) noexcept
{
	if ( !bCondition ) {
		abort();
	}
}

static int32_t failOnce( SIRFMODFixture *pFixture, SIRFMODFixtureFailure eFailure ) noexcept
{
	if ( pFixture->eFailure == eFailure ) {
		pFixture->eFailure = SIRFMODFixtureFailure::None;
		return -42;
	}
	return 0;
}

static int32_t fakeCreate( void *pUserData, void **ppStudio ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	++pFixture->nCreateCalls;
	pFixture->bStudioAlive = true;
	*ppStudio = pFixture;
	return failOnce( pFixture, SIRFMODFixtureFailure::Create );
}

static int32_t fakeGetCore( void *pUserData, void *pStudio, void **ppCore ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pStudio == pFixture );
	++pFixture->nCoreCalls;
	const int32_t nResult = failOnce( pFixture, SIRFMODFixtureFailure::Core );
	if ( nResult == 0 ) {
		pFixture->bCoreAlive = true;
		*ppCore = &pFixture->nVersion;
	}
	return nResult;
}

static int32_t fakeGetVersion( void *pUserData, void *pCore, uint32_t *pVersion ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pCore == &pFixture->nVersion );
	*pVersion = pFixture->nVersion;
	return failOnce( pFixture, SIRFMODFixtureFailure::Version );
}

static int32_t fakeGetDriverCount( void *pUserData, void *pCore, int32_t *pCount ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pCore == &pFixture->nVersion );
	*pCount = pFixture->nDriverCount;
	return failOnce( pFixture, SIRFMODFixtureFailure::DriverCount );
}

static int32_t fakeSetDriver( void *pUserData, void *pCore, int32_t iDriver ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pCore == &pFixture->nVersion );
	const int32_t nResult = failOnce( pFixture, SIRFMODFixtureFailure::Driver );
	if ( nResult == 0 ) {
		pFixture->iSelectedDriver = iDriver;
	}
	return nResult;
}

static int32_t fakeSetNoSound( void *pUserData, void *pCore ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pCore == &pFixture->nVersion );
	++pFixture->nNoSoundCalls;
	return failOnce( pFixture, SIRFMODFixtureFailure::NoSound );
}

static int32_t fakeInitialize( void *pUserData, void *pStudio, const SIRFMODContextConfig *pConfig ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pStudio == pFixture );
	checkFMOD( pConfig->nMaxChannels > 0 );
	++pFixture->nInitializeCalls;
	return failOnce( pFixture, SIRFMODFixtureFailure::Initialize );
}

static int32_t fakeUpdate( void *pUserData, void *pStudio ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pStudio == pFixture );
	++pFixture->nUpdateCalls;
	if ( pFixture->bFireDeviceLoss && pFixture->pfnDeviceSignal != nullptr ) {
		pFixture->bFireDeviceLoss = false;
		pFixture->pfnDeviceSignal( pFixture->pDeviceOwner );
	}
	return failOnce( pFixture, SIRFMODFixtureFailure::Update );
}

static int32_t fakeRelease( void *pUserData, void *pStudio ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pStudio == pFixture );
	++pFixture->nReleaseCalls;
	const int32_t nResult = failOnce( pFixture, SIRFMODFixtureFailure::Release );
	if ( nResult == 0 ) {
		pFixture->bStudioAlive = false;
		pFixture->bCoreAlive = false;
	}
	return nResult;
}

static int32_t fakeRegisterDeviceLoss( void *pUserData, void *pCore, void *pOwner, void ( *pfnSignal )( void * ) noexcept ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	checkFMOD( pCore == &pFixture->nVersion && pOwner != nullptr && pfnSignal != nullptr );
	pFixture->pDeviceOwner = pOwner;
	pFixture->pfnDeviceSignal = pfnSignal;
	return 0;
}

static int32_t fakeQueryOutputDevice( void *pUserData, void *, int32_t *pDriver, uint64_t *pPhysicalId ) noexcept
{
	SIRFMODFixture *pFixture = ( SIRFMODFixture * )pUserData;
	if ( pFixture->bQueryFails ) {
		return -45;
	}
	*pDriver = pFixture->iSelectedDriver < 0 ? 0 : pFixture->iSelectedDriver;
	*pPhysicalId = pFixture->bNoPhysicalGuid ? 0 : UINT64_C( 0xA000 ) + ( uint64_t )*pDriver;
	return 0;
}

static SIRFMODNativeOps fakeOps( SIRFMODFixture& fixture ) noexcept
{
	return { 3,
	         0x00020400,
	         &fixture,
	         fakeCreate,
	         fakeGetCore,
	         fakeGetVersion,
	         fakeGetDriverCount,
	         fakeSetDriver,
	         fakeQueryOutputDevice,
	         fakeSetNoSound,
	         fakeInitialize,
	         fakeUpdate,
	         fakeRelease,
	         fakeRegisterDeviceLoss };
}

static void testContextLifecycle( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 256, -1, 0, 0, 1, 0 };
	checkFMOD( context.getState() == FmodContextEmpty );
	checkFMOD( context.update() == FmodBadState );
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	const SIRPlatformDeviceIdentity defaultDevice = context.getOutputDeviceIdentity();
	checkFMOD( defaultDevice.nBackendId == SIRPlatformDeviceBackend::PlatformDeviceFmod && defaultDevice.nNativeId == 1 && defaultDevice.nGeneration != 0 &&
	           defaultDevice.nPhysicalId == UINT64_C( 0xA000 ) );
	const uint64_t nFirstEpoch = context.getEpoch();
	checkFMOD( nFirstEpoch != 0 && context.isReady() );
	checkFMOD( fixture.nCreateCalls == 1 && fixture.nCoreCalls == 1 );
	checkFMOD( fixture.nInitializeCalls == 1 && fixture.nReleaseCalls == 0 );
	checkFMOD( context.getRuntimeVersion() == 0x00020400 );
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodBadState );
	checkFMOD( context.update() == FmodOk && fixture.nUpdateCalls == 1 );
	int32_t nDrivers = -1;
	checkFMOD( context.getDriverCount( nDrivers ) == FmodOk && nDrivers == 4 );
	checkFMOD( context.changeDriver( 4 ) == FmodInvalidDriver );
	checkFMOD( context.changeDriver( -1 ) == FmodInvalidDriver );
	checkFMOD( context.changeDriver( 2 ) == FmodOk && fixture.iSelectedDriver == 2 );
	const SIRPlatformDeviceIdentity selected = context.getOutputDeviceIdentity();
	checkFMOD( selected.nBackendId == SIRPlatformDeviceBackend::PlatformDeviceFmod && selected.nNativeId == 3 &&
	           selected.nGeneration != defaultDevice.nGeneration && selected.nPhysicalId == UINT64_C( 0xA002 ) );
	checkFMOD( context.shutdown() == FmodOk );
	checkFMOD( context.getOutputDeviceIdentity().nBackendId == SIRPlatformDeviceBackend::PlatformDeviceNone );
	checkFMOD( !fixture.bStudioAlive && !fixture.bCoreAlive );
	checkFMOD( context.shutdown() == FmodOk && fixture.nReleaseCalls == 1 );
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	checkFMOD( context.getEpoch() != nFirstEpoch );
	checkFMOD( context.shutdown() == FmodOk && fixture.nReleaseCalls == 2 );
}

static void testFailedCreationAndRollback( void )
{
	const SIRFMODFixtureFailure failures[] = { SIRFMODFixtureFailure::Create,       SIRFMODFixtureFailure::Core,   SIRFMODFixtureFailure::Version,
	                                             SIRFMODFixtureFailure::DriverCount, SIRFMODFixtureFailure::Driver, SIRFMODFixtureFailure::Initialize };
	for ( uint32_t iIndex = 0; iIndex < sizeof( failures ) / sizeof( failures[0] ); ++iIndex ) {
		SIRFMODFixture fixture = {};
		fixture.eFailure = failures[iIndex];
		SIRFMODContext context;
		const SIRFMODContextConfig config = { 128, 1, 0, 0, 0, 0 };
		checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodNativeError );
		checkFMOD( context.getState() == FmodContextEmpty );
		checkFMOD( context.getLastNativeResult() == -42 );
		checkFMOD( !fixture.bStudioAlive && fixture.nReleaseCalls == 1 );
		checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
		checkFMOD( context.shutdown() == FmodOk );
	}
}

static void testMismatchAndNoSound( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 64, -1, 1, 1, 0, 0 };
	fixture.nVersion = 0x00020300;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodVersionMismatch );
	checkFMOD( fixture.nReleaseCalls == 1 && !fixture.bStudioAlive );
	fixture.nVersion = 0x00020400;
	fixture.eFailure = SIRFMODFixtureFailure::NoSound;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodNativeError );
	checkFMOD( fixture.nReleaseCalls == 2 );
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	checkFMOD( fixture.nNoSoundCalls == 2 );
	checkFMOD( context.shutdown() == FmodOk );
}

static void testReleaseFailure( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 128, -1, 0, 0, 0, 0 };
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	fixture.eFailure = SIRFMODFixtureFailure::Release;
	checkFMOD( context.shutdown() == FmodReleaseError );
	checkFMOD( context.getState() == FmodContextReleaseFailed );
	checkFMOD( fixture.bStudioAlive );
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodBadState );
	checkFMOD( context.shutdown() == FmodOk );
	checkFMOD( fixture.nReleaseCalls == 2 );
}

static void testUpdateFailures( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 128, -1, 0, 0, 0, 0 };
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	fixture.eFailure = SIRFMODFixtureFailure::Update;
	checkFMOD( context.update() == FmodNativeError );
	checkFMOD( context.getLastNativeResult() == -42 );
	checkFMOD( context.isReady() );
	checkFMOD( context.update() == FmodOk );
	fixture.eFailure = SIRFMODFixtureFailure::DriverCount;
	checkFMOD( context.changeDriver( 1 ) == FmodNativeError );
	fixture.eFailure = SIRFMODFixtureFailure::Driver;
	checkFMOD( context.changeDriver( 1 ) == FmodNativeError );
	checkFMOD( context.shutdown() == FmodOk );
}

static void testDeviceRecovery( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 64, -1, 0, 1, 0, 0 };
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	fixture.bFireDeviceLoss = true;
	checkFMOD( context.update() == FmodOk && context.needsDeviceRecovery() );
	checkFMOD( context.getOutputDeviceIdentity().nBackendId == SIRPlatformDeviceBackend::PlatformDeviceNone );
	checkFMOD( context.getDeviceLossSignalCount() == 1 );
	checkFMOD( context.recoverOutput( 2, false ) == FmodOk );
	checkFMOD( fixture.iSelectedDriver == 2 && context.getSuccessfulRecoveryCount() == 1 );
	checkFMOD( context.getOutputDeviceIdentity().nNativeId == 3 && context.getOutputDeviceIdentity().nPhysicalId == UINT64_C( 0xA002 ) );
	checkFMOD( !context.needsDeviceRecovery() );
	fixture.bFireDeviceLoss = true;
	checkFMOD( context.update() == FmodOk && context.needsDeviceRecovery() );
	checkFMOD( context.recoverOutput( 99, false ) == FmodInvalidDriver );
	fixture.eFailure = SIRFMODFixtureFailure::Driver;
	checkFMOD( context.recoverOutput( 2, true ) == FmodOk );
	checkFMOD( fixture.iSelectedDriver == 0 && !context.needsDeviceRecovery() );
	checkFMOD( context.getOutputDeviceIdentity().nNativeId == 1 );
	checkFMOD( context.getSuccessfulRecoveryCount() == 2 );
	fixture.nDriverCount = 0;
	checkFMOD( context.recoverOutput( 0, true ) == FmodInvalidDriver );
	checkFMOD( context.shutdown() == FmodOk );
	const SIRFMODContextConfig noSound = { 64, -1, 1, 1, 0, 0 };
	checkFMOD( context.initialize( noSound, fakeOps( fixture ) ) == FmodOk );
	checkFMOD( context.recoverOutput( 0, true ) == FmodBadState );
	checkFMOD( context.shutdown() == FmodOk );
}

static void testPhysicalDeviceIdentityFailures( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	const SIRFMODContextConfig config = { 64, -1, 0, 0, 0, 0 };
	fixture.bQueryFails = true;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodNativeError );
	checkFMOD( context.getState() == FmodContextEmpty && fixture.nReleaseCalls == 1 );
	fixture.bQueryFails = false;
	fixture.bNoPhysicalGuid = true;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodOk );
	checkFMOD( context.getOutputDeviceIdentity().nPhysicalId == 0 );
	fixture.bNoPhysicalGuid = false;
	checkFMOD( context.changeDriver( 1 ) == FmodOk );
	const SIRPlatformDeviceIdentity identified = context.getOutputDeviceIdentity();
	checkFMOD( identified.nPhysicalId == UINT64_C( 0xA001 ) && identified.nNativeId == 2 );
	fixture.bQueryFails = true;
	checkFMOD( context.changeDriver( 2 ) == FmodNativeError );
	checkFMOD( context.getOutputDeviceIdentity().nPhysicalId == 0 );
	checkFMOD( context.getOutputDeviceIdentity().nGeneration != identified.nGeneration );
	fixture.bQueryFails = false;
	checkFMOD( context.changeDriver( 2 ) == FmodOk );
	checkFMOD( context.getOutputDeviceIdentity().nPhysicalId == UINT64_C( 0xA002 ) );
	checkFMOD( context.shutdown() == FmodOk );
}

static void testInvalidConfiguration( void )
{
	SIRFMODFixture fixture = {};
	SIRFMODContext context;
	SIRFMODContextConfig config = { 0, -1, 0, 0, 0, 0 };
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodInvalidArgument );
	config.nMaxChannels = 4096;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodInvalidArgument );
	config.nMaxChannels = 256;
	config.iOutputDriver = -2;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodInvalidArgument );
	config.iOutputDriver = 1;
	config.bNoSound = 1;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodInvalidArgument );
	config.iOutputDriver = 5;
	config.bNoSound = 0;
	checkFMOD( context.initialize( config, fakeOps( fixture ) ) == FmodInvalidDriver );
	checkFMOD( fixture.nReleaseCalls == 1 );
	config.iOutputDriver = -1;
	SIRFMODNativeOps ops = fakeOps( fixture );
	ops.nAbiVersion = 2;
	checkFMOD( context.initialize( config, ops ) == FmodInvalidArgument );
	ops.nAbiVersion = 99;
	checkFMOD( context.initialize( config, ops ) == FmodInvalidArgument );
	ops = fakeOps( fixture );
	ops.createStudio = nullptr;
	checkFMOD( context.initialize( config, ops ) == FmodInvalidArgument );
	checkFMOD( fixture.nCreateCalls == 1 );
}

int main( void )
{
	testContextLifecycle();
	testPhysicalDeviceIdentityFailures();
	testFailedCreationAndRollback();
	testMismatchAndNoSound();
	testReleaseFailure();
	testUpdateFailures();
	testDeviceRecovery();
	testInvalidConfiguration();
	return 0;
}
