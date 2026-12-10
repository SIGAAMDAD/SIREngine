#include <Core/Platform/Shared/Process/SIRPlatformPipe.h>

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <thread>

#define SIR_REQUIRE( condition )                                                                                                           \
	do {                                                                                                                                   \
		if ( !( condition ) ) {                                                                                                            \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition );                                                              \
			abort();                                                                                                                       \
		}                                                                                                                                  \
	} while ( 0 )

static void sirTestPipeLifecycle( void )
{
	SIRPlatformPipe pipe;
	char szBuffer[32] = {};
	uint64_t nTransferred = 123;
	SIR_REQUIRE( pipe.read( szBuffer, sizeof( szBuffer ), &nTransferred ) == SIRPipeResult::PipeClosed && nTransferred == 0 );
	SIR_REQUIRE( pipe.write( szBuffer, sizeof( szBuffer ), &nTransferred ) == SIRPipeResult::PipeClosed );
	SIR_REQUIRE( pipe.create() == SIRPipeResult::PipeOk );
	SIR_REQUIRE( pipe.create() == SIRPipeResult::PipeInvalidArgument );
	SIR_REQUIRE( pipe.read( nullptr, 1, &nTransferred ) == SIRPipeResult::PipeInvalidArgument );
	SIR_REQUIRE( pipe.write( nullptr, 1, &nTransferred ) == SIRPipeResult::PipeInvalidArgument );
	SIR_REQUIRE( pipe.read( nullptr, 0, &nTransferred ) == SIRPipeResult::PipeOk && nTransferred == 0 );
	SIR_REQUIRE( pipe.write( nullptr, 0, &nTransferred ) == SIRPipeResult::PipeOk && nTransferred == 0 );
	const char szMessage[] = "GRDG pipe test";
	SIR_REQUIRE( pipe.write( szMessage, sizeof( szMessage ), &nTransferred ) == SIRPipeResult::PipeOk );
	SIR_REQUIRE( nTransferred == sizeof( szMessage ) );
	SIR_REQUIRE( pipe.closeWrite() == SIRPipeResult::PipeOk );
	SIR_REQUIRE( pipe.read( szBuffer, sizeof( szBuffer ), &nTransferred ) == SIRPipeResult::PipeOk );
	SIR_REQUIRE( nTransferred == sizeof( szMessage ) && memcmp( szBuffer, szMessage, nTransferred ) == 0 );
	SIR_REQUIRE( pipe.read( szBuffer, 1, &nTransferred ) == SIRPipeResult::PipeEndOfStream && nTransferred == 0 );
	SIR_REQUIRE( pipe.closeRead() == SIRPipeResult::PipeOk );
	SIR_REQUIRE( pipe.close() == SIRPipeResult::PipeOk );
	SIR_REQUIRE( pipe.create() == SIRPipeResult::PipeOk );
	SIR_REQUIRE( pipe.closeRead() == SIRPipeResult::PipeOk );
	// Linux must not terminate the process with SIGPIPE on a broken pipe.
	SIR_REQUIRE( pipe.write( szMessage, sizeof( szMessage ), &nTransferred ) == SIRPipeResult::PipeBroken );
	SIR_REQUIRE( nTransferred == 0 );
	SIR_REQUIRE( pipe.close() == SIRPipeResult::PipeOk );
	for ( uint32_t i = 0; i < 512; ++i ) {
		SIR_REQUIRE( pipe.create() == SIRPipeResult::PipeOk );
		SIR_REQUIRE( pipe.close() == SIRPipeResult::PipeOk );
	}
}

static void sirTestConcurrentPipe( void )
{
	SIRPlatformPipe pipe;
	SIR_REQUIRE( pipe.create() == SIRPipeResult::PipeOk );
	constexpr uint32_t nTotal = 1024 * 1024;
	static uint8_t s_szInput[nTotal];
	static uint8_t s_szOutput[nTotal];
	for ( uint32_t i = 0; i < nTotal; ++i ) {
		s_szInput[i] = ( uint8_t )( i * 19 + ( i >> 7 ) );
	}
	bool bWriteOk = false;
	std::thread producer( [&]() {
		uint64_t nWritten = 0;
		bWriteOk = pipe.write( s_szInput, nTotal, &nWritten ) == SIRPipeResult::PipeOk && nWritten == nTotal;
		pipe.closeWrite();
	} );
	uint64_t nConsumed = 0;
	while ( nConsumed < nTotal ) {
		uint64_t nRead = 0;
		SIRPipeResult eResult = pipe.read( s_szOutput + nConsumed, nTotal - nConsumed, &nRead );
		SIR_REQUIRE( eResult == SIRPipeResult::PipeOk && nRead > 0 );
		nConsumed += nRead;
	}
	producer.join();
	SIR_REQUIRE( bWriteOk && nConsumed == nTotal );
	SIR_REQUIRE( memcmp( s_szInput, s_szOutput, nTotal ) == 0 );
	uint64_t nRead = 0;
	SIR_REQUIRE( pipe.read( s_szOutput, 1, &nRead ) == SIRPipeResult::PipeEndOfStream );
	SIR_REQUIRE( pipe.close() == SIRPipeResult::PipeOk );
}

static void sirTestMoveConstruction( void )
{
	SIRPlatformPipe source;
	SIR_REQUIRE( source.create() == SIRPipeResult::PipeOk );
	SIRPlatformPipe destination( static_cast<SIRPlatformPipe&&>( source ) );
	SIR_REQUIRE( !source.isReadOpen() && !source.isWriteOpen() );
	SIR_REQUIRE( source.close() == SIRPipeResult::PipeOk );
	const char nInput = 'M';
	char nOutput = 0;
	uint64_t nTransferred = 0;
	SIR_REQUIRE( destination.write( &nInput, 1, &nTransferred ) == SIRPipeResult::PipeOk && nTransferred == 1 );
	SIR_REQUIRE( destination.read( &nOutput, 1, &nTransferred ) == SIRPipeResult::PipeOk && nOutput == nInput );
	SIR_REQUIRE( destination.close() == SIRPipeResult::PipeOk );
}

int main( void )
{
	sirTestPipeLifecycle();
	sirTestMoveConstruction();
	sirTestConcurrentPipe();
	return 0;
}
