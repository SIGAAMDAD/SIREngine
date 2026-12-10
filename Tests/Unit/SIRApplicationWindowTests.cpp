#include <Core/SIRApplication.h>
#include <Core/Input/SIRInputService.h>
#include <Core/Input/SIRInputBackend.h>
#include <stdio.h>

class SIRWindowAppTestInput final : public SIRInputBackend
{
public:
	sirInputBackendId_t id( void ) const noexcept override;
	void sample( SIRInputService& input ) noexcept override;
	void resynchronize( SIRInputService& input ) noexcept override;
	bool vibrate( SIRInputDeviceId device, uint16_t nStrong, uint16_t nWeak ) noexcept override;
	void stop( SIRInputService& input ) noexcept override;
	uint32_t m_nSamples = 0;
};

sirInputBackendId_t SIRWindowAppTestInput::id( void ) const noexcept
{
	return InputTest;
}

void SIRWindowAppTestInput::sample( SIRInputService& input ) noexcept
{
	( void )input;
	++m_nSamples;
}

void SIRWindowAppTestInput::resynchronize( SIRInputService& input ) noexcept
{
	( void )input;
}

bool SIRWindowAppTestInput::vibrate( SIRInputDeviceId device, uint16_t nStrong, uint16_t nWeak ) noexcept
{
	( void )device;
	( void )nStrong;
	( void )nWeak;
	return false;
}

void SIRWindowAppTestInput::stop( SIRInputService& input ) noexcept
{
	( void )input;
}

class SIRWindowAppTestSystem final : public SIREngineSystem
{
public:
	sirSystemResult_t initialize( void ) noexcept override;
	sirSystemResult_t shutdown( void ) noexcept override;
	void update( float fDeltaSeconds ) noexcept override;
	uint32_t m_nUpdates = 0;
};

sirSystemResult_t SIRWindowAppTestSystem::initialize( void ) noexcept
{
	return SystemOk;
}

sirSystemResult_t SIRWindowAppTestSystem::shutdown( void ) noexcept
{
	return SystemOk;
}

void SIRWindowAppTestSystem::update( float fDeltaSeconds ) noexcept
{
	( void )fDeltaSeconds;
	++m_nUpdates;
}

struct SIRWindowPumpTestContext
{
	SIRApplication *pApplication;
	SIRInputService *pInput;
	uint32_t nPumps;
	uint32_t nStopAt;
	bool bInputCollecting;
	bool bReentrantRejected;
	bool bShutdownBusy;
	bool bError;
};
static sirAppWindowPumpResult_t sirWindowTestPump( void *pContext )
{
	SIRWindowPumpTestContext *pPump = ( SIRWindowPumpTestContext * )pContext;
	++pPump->nPumps;
	if ( pPump->pInput != nullptr ) {
		SIRInputDeviceId hDevice = {};
		pPump->bInputCollecting = pPump->pInput->connect( { 101, 101, InputTest, InputKeyboard }, &hDevice );
		pPump->pInput = nullptr;
	}
	pPump->bReentrantRejected = !pPump->pApplication->tick() && pPump->bReentrantRejected;
	pPump->bShutdownBusy = pPump->pApplication->shutdown() == SystemBusy && pPump->bShutdownBusy;
	if ( pPump->bError ) {
		return AppWindowError;
	}
	return pPump->nPumps >= pPump->nStopAt ? AppWindowStop : AppWindowContinue;
}

static bool sirTestNoInputWindowLifecycle( void )
{
	SIRApplication application;
	SIRWindowAppTestSystem system;
	SIRWindowPumpTestContext context = { &application, nullptr, 0, 3, true, true, true, false };
	if ( !application.registerSystem( &system ) || !application.attachWindowPump( sirWindowTestPump, &context ) ||
	     application.attachWindowPump( sirWindowTestPump, &context ) || !application.initialize() ) {
		return false;
	}
	if ( application.run() != AppRunStopped || application.getWindowPumpResult() != AppWindowStop ||
	     application.getTickCount() != 3 || system.m_nUpdates != 2 || context.nPumps != 3 || !context.bReentrantRejected ||
	     !context.bShutdownBusy || application.shutdown() != SystemOk ) {
		return false;
	}
	return true;
}

static bool sirTestInputWindowOrdering( void )
{
	SIRApplication application;
	SIRInputService input;
	SIRWindowAppTestInput backend;
	SIRWindowPumpTestContext context = { &application, &input, 0, 2, false, true, true, false };
	if ( !input.attach( backend ) || !application.attachInput( input ) || !application.attachWindowPump( sirWindowTestPump, &context ) ||
	     !application.initialize() ) {
		return false;
	}
	if ( application.run() != AppRunStopped || !context.bInputCollecting || backend.m_nSamples != 2 ||
	     application.getInputFrame() == nullptr || application.getInputFrame()->nTick != 2 || application.shutdown() != SystemOk ) {
		return false;
	}
	return true;
}

static bool sirTestWindowFailure( void )
{
	SIRApplication application;
	SIRWindowPumpTestContext context = { &application, nullptr, 0, 100, true, true, true, true };
	if ( application.run( 4 ) != AppRunError || !application.attachWindowPump( sirWindowTestPump, &context ) ||
	     !application.initialize() ) {
		return false;
	}
	if ( application.run( 4 ) != AppRunError || application.getWindowPumpResult() != AppWindowError ||
	     application.getTickCount() != 1 || application.shutdown() != SystemOk ) {
		return false;
	}
	SIRApplication headless;
	return headless.initialize() && headless.run( 0 ) == AppRunError && headless.run( 4 ) == AppRunOk &&
	       headless.getTickCount() == 4 && headless.shutdown() == SystemOk;
}

int main( void )
{
	if ( !sirTestNoInputWindowLifecycle() || !sirTestInputWindowOrdering() || !sirTestWindowFailure() ) {
		fputs( "SIRApplicationWindowTests Failed\n", stderr );
		return 1;
	}
	puts( "SIRApplicationWindowTests PASS" );
	return 0;
}
