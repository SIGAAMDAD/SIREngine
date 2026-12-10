#include <Core/Console/SIRConsoleSystem.h>

#include <cassert>

struct SIRConsoleTestCommandOwner
{
	uint32_t nCalls{};

	SIRConsoleResult execute( SIRSpan<const SIRStringViewData> arguments ) noexcept
	{
		++nCalls;
		return arguments.getSize() == 1 ? SIRConsoleResult::ConsoleOk : SIRConsoleResult::ConsoleInvalid;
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

	SIRConsoleTestCommandOwner owner{};
	SIRCommandHandle command{};
	const SIRConsoleResult eCommand = console.registerCommand<SIRConsoleTestCommandOwner, &SIRConsoleTestCommandOwner::execute>( SIRStringAtom( 2 ), owner, command );
	assert( eCommand == SIRConsoleResult::ConsoleOk );
	assert( console.unregisterCVar( handle ) == SIRConsoleResult::ConsoleOk );
	assert( console.getCVar<uint32_t>( handle, nValue ) == SIRConsoleResult::ConsoleStaleHandle );
	assert( console.shutdown() == SIRSystemResult::SystemOk );
	return 0;
}
