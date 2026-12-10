#include <Editor/Host/SIREditorApplication.h>
#include <assert.h>
#include <stdio.h>

struct SIREditorAppTestContext
{
	SIREditorApplication *pApp;
	uint32_t nCalls;
	bool bFail;
	bool bQuit;
};
static bool sirTestEditorFrame( uint64_t nFrame, void *pContext ) noexcept
{
	SIREditorAppTestContext *pState = ( SIREditorAppTestContext * )pContext;
	assert( nFrame == pState->nCalls );
	assert( pState->pApp->getCoreState() == AppReady );
	++pState->nCalls;
	if ( pState->bQuit && pState->nCalls == 3 ) {
		pState->pApp->requestQuit();
	}
	return !pState->bFail;
}

int main( void )
{
	SIREditorApplication app;
	assert( app.getCoreState() == AppUninitialized );
	assert( app.tick() == EditorAppNotInitialized );
	assert( app.initialize( nullptr, nullptr ) == EditorAppInvalidArgument );
	assert( app.getCoreState() == AppUninitialized );

	SIREditorAppTestContext state = { &app, 0, false, true };
	assert( app.initialize( sirTestEditorFrame, &state ) == EditorAppOk );
	assert( app.getCoreState() == AppReady && app.getFrameCount() == 0 && app.isRunning() );
	assert( app.initialize( sirTestEditorFrame, &state ) == EditorAppAlreadyInitialized );
	assert( app.run( 0 ) == EditorAppInvalidArgument );
	assert( app.run( 20 ) == EditorAppOk );
	assert( state.nCalls == 3 && app.getFrameCount() == 3 && !app.isRunning() );
	assert( app.getCoreState() == AppReady );
	assert( app.tick() == EditorAppOk && state.nCalls == 3 && app.getFrameCount() == 3 );
	app.shutdown();
	assert( app.getCoreState() == AppStopped );
	assert( app.run( 1 ) == EditorAppNotInitialized );
	// A fully shut-down editor can launch again using the same storage.
	state.nCalls = 0;
	state.bFail = true;
	state.bQuit = false;
	assert( app.initialize( sirTestEditorFrame, &state ) == EditorAppOk );
	assert( app.getCoreState() == AppReady && app.getFrameCount() == 0 );
	assert( app.run( 5 ) == EditorAppCallbackFailed );
	assert( state.nCalls == 1 && app.getFrameCount() == 1 );
	assert( app.getCoreState() == AppReady && !app.isRunning() );
	assert( app.tick() == EditorAppOk && state.nCalls == 1 );
	app.shutdown();
	assert( app.getCoreState() == AppStopped );

	SIREditorApplication boundedApp;
	SIREditorAppTestContext boundedState = { &boundedApp, 0, false, false };
	assert( boundedApp.initialize( sirTestEditorFrame, &boundedState ) == EditorAppOk );
	assert( boundedApp.run( 4 ) == EditorAppOk );
	assert( boundedState.nCalls == 4 && boundedApp.getFrameCount() == 4 && boundedApp.isRunning() );
	boundedApp.requestQuit();
	assert( boundedApp.run( 4 ) == EditorAppOk && boundedState.nCalls == 4 );
	boundedApp.shutdown();
	puts( "PASS: editor frames follow core application lifecycle" );
	return 0;
}
