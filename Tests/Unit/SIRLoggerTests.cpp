#include <Core/Diagnostics/Logging/SIRLoggerSystem.h>
#include <Core/Console/SIRConsoleLogSink.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static void check( bool bValue, const char *pszMessage ) { if ( !bValue ) { std::fprintf( stderr, "%s\n", pszMessage ); std::abort(); } }
int main( void )
{
	SIRLoggerSystemConfig config{}; config.nQueueCapacity = 8; config.bEnableConsole = false;
	SIRLoggerSystem logger( config ); SIRConsoleLogSink console;
	check( logger.initialize() == SIRSystemResult::SystemOk, "logger initialize" );
	check( logger.attachSink( logger ) == SIRLogSinkResult::LogSinkInvalid, "reject self attach" );
	check( console.initialize( 8 ), "console initialize" );
	check( logger.attachSink( console ) == SIRLogSinkResult::LogSinkOk, "attach console" );
	SIRLogRecord record{}; record.eSeverity = SIRLogSeverity::LogInfo; std::snprintf( record.szMessage, sizeof( record.szMessage ), "hello" ); record.nMessageBytes = 5;
	check( logger.write( record ) == SIRLogSinkResult::LogSinkOk, "admit record" );
	SIRLogRecord received{}; for ( uint32_t i = 0; i < 100 && console.drain( &received, 1 ) == 0; ++i ) SIRThread::yieldThread();
	check( std::strcmp( received.szMessage, "hello" ) == 0, "deliver record" );
	check( logger.detachSink( console ) == SIRLogSinkResult::LogSinkOk, "detach console" );
	check( logger.shutdown() == SIRSystemResult::SystemOk, "logger shutdown" ); return 0;
}
