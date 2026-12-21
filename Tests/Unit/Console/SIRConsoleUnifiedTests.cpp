#include <Core/Console/SIRConsoleSystem.h>

#include <cassert>

struct SIRConsoleTestCommandOwner
{
	uint32_t nCalls{};

	SIRConsoleResult execute( SIRSpan<const SIRStringView> arguments ) noexcept
	{
		++nCalls;
		return arguments.size() == 1 ? SIRConsoleResult::ConsoleOk : SIRConsoleResult::ConsoleInvalid;
	}
};

int main( void )
{
	SIRStringPool pool;
	SIRConsoleSystemConfig config{};
	config.pPool = &pool;
	config.nCVarCapacity = 8;
	config.nOverrideCapacity = 8;
	config.nCommandCapacity = 4;
	config.nCommandBytes = 64;
	SIRConsoleSystem console( config );
	assert( console.initialize() == SIRSystemResult::SystemOk );

	SIRCVarHandle handle{};
	assert( console.registerCVar<uint32_t>( SIRStringAtom( 1 ), 2U, SIR_CVAR_FLAG_ARCHIVE, handle ) == SIRConsoleResult::ConsoleOk );
	uint32_t nValue = 0;
	assert( console.getCVar<uint32_t>( handle, nValue ) == SIRConsoleResult::ConsoleOk );
	assert( nValue == 2 );
	assert( console.setCVar<uint32_t>( handle, 4U, SIRCVarSource::CvarSessionConsole, 1 ) == SIRConsoleResult::ConsoleOk );
	assert( console.getCVar<uint32_t>( handle, nValue ) == SIRConsoleResult::ConsoleOk );
	assert( nValue == 4 );
	assert( console.setCVar<uint32_t>( handle, 3U, SIRCVarSource::CvarDeviceProfile, 0 ) == SIRConsoleResult::ConsoleOk );
	assert( console.getCVar<uint32_t>( handle, nValue ) == SIRConsoleResult::ConsoleOk && nValue == 4 );
	assert( console.setCVar<uint32_t>( handle, 6U, SIRCVarSource::CvarCommandLine, 0 ) == SIRConsoleResult::ConsoleOk );
	assert( console.getCVar<uint32_t>( handle, nValue ) == SIRConsoleResult::ConsoleOk && nValue == 6 );
	assert( console.setStringCVar( handle, SIRStringView( "wrong", 5 ), SIRCVarSource::CvarSessionConsole, 1 ) == SIRConsoleResult::ConsoleTypeMismatch );

	SIRCVarHandle initOnly{};
	assert( console.registerCVar<uint32_t>( SIRStringAtom( 3 ), 8U, SIR_CVAR_FLAG_INIT_ONLY, initOnly ) == SIRConsoleResult::ConsoleOk );
	assert( console.setCVar<uint32_t>( initOnly, 10U, SIRCVarSource::CvarCommandLine, 0 ) == SIRConsoleResult::ConsoleOk );
	assert( console.getCVar<uint32_t>( initOnly, nValue ) == SIRConsoleResult::ConsoleOk && nValue == 10 );
	console.update( 0.0F );
	assert( console.setCVar<uint32_t>( initOnly, 11U, SIRCVarSource::CvarSessionConsole, 1 ) == SIRConsoleResult::ConsoleAccessDenied );
	assert( console.unregisterCVar( initOnly ) == SIRConsoleResult::ConsoleOk );
	SIRCVarHandle reused{};
	assert( console.registerCVar<uint32_t>( SIRStringAtom( 4 ), 12U, 0, reused ) == SIRConsoleResult::ConsoleOk );
	assert( reused.nSlot == initOnly.nSlot );
	assert( console.getCVar<uint32_t>( reused, nValue ) == SIRConsoleResult::ConsoleOk && nValue == 12 );

	SIRConsoleTestCommandOwner owner{};
	SIRCommandHandle command{};
	const SIRConsoleResult eCommand = console.registerCommand<SIRConsoleTestCommandOwner, &SIRConsoleTestCommandOwner::execute>(
		SIRStringAtom( 2 ),
		owner,
		command
	);
	assert( eCommand == SIRConsoleResult::ConsoleOk );
	assert( console.unregisterCVar( handle ) == SIRConsoleResult::ConsoleOk );
	assert( console.getCVar<uint32_t>( handle, nValue ) == SIRConsoleResult::ConsoleStaleHandle );
	assert( console.shutdown() == SIRSystemResult::SystemOk );
	return 0;
}
