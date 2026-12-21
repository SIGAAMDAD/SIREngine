/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Core/Algorithms/SIRStringBuilder.h>
#include <Core/Diagnostics/SIREmergencyDiagnostics.h>
#include <Core/Diagnostics/Crash/SIRCrashHandler.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformDebug.h>

std::atomic<uint32_t> SIREmergencyDiagnostics::s_nTerminating{ 0 };
std::atomic<SIREmergencyDiagnostics::PanicSink> SIREmergencyDiagnostics::s_pfnPanicSink{ nullptr };

void SIREmergencyDiagnostics::setPanicSink( PanicSink pfnSink ) noexcept
{
	if constexpr ( std::atomic<PanicSink>::is_always_lock_free ) {
		s_pfnPanicSink.store( pfnSink, std::memory_order_release );
	}
}

bool SIREmergencyDiagnostics::writeRecord( const SIREmergencyRecord& data ) noexcept
{
	char szOutput[1024]{};
	SIRStringBuilder output{ szOutput, sizeof( szOutput ) };
	output.appendTruncated( SIRStringView::fromCString( data.eSeverity != SIREmergencySeverity::EmergencyEnsure ? "SIR fatal: " : "SIR ensure: " ) );
	output.appendTruncated( SIRStringView::fromCString( data.szFile, sizeof( data.szFile ) ) );
	output.appendRepeated( ':', 1 );
	output.appendNumber( data.nLine );
	output.appendTruncated( SIRStringView::fromCString( " in " ) );
	output.appendTruncated( SIRStringView::fromCString( data.szFunction, sizeof( data.szFunction ) ) );
	output.appendTruncated( SIRStringView::fromCString( ": " ) );
	output.appendTruncated( SIRStringView::fromCString( data.szExpression, sizeof( data.szExpression ) ) );
	if ( data.szMessage[0] != '\0' ) {
		output.appendTruncated( SIRStringView::fromCString( ": " ) );
		output.appendTruncated( SIRStringView::fromCString( data.szMessage, sizeof( data.szMessage ) ) );
	}
	if ( data.nProcessId != 0 ) {
		output.appendTruncated( SIRStringView::fromCString( " [pid=" ) );
		output.appendNumber( data.nProcessId );
		output.appendTruncated( SIRStringView::fromCString( " tid=" ) );
		output.appendNumber( data.nThreadId );
		output.appendRepeated( ']', 1 );
	}
	if ( data.nReturnAddress != 0 ) {
		output.appendTruncated( SIRStringView::fromCString( " [return=0x" ) );
		output.appendNumber( data.nReturnAddress, 16 );
		output.appendRepeated( ']', 1 );
	}
	output.appendRepeated( '\n', 1 );

	const SIRDiagnosticResult eResult = SIRPlatformDebug::writeEmergency( { output.getView().getData(), output.getView().getSize() } );
	for ( uint32_t i = 0; i < data.nFrameCount && i < 48; ++i ) {
		char szFrame[96]{};
		SIRStringBuilder frame{ szFrame, sizeof( szFrame ) };
		frame.appendTruncated( "  #" );
		frame.appendNumber( i );
		frame.appendTruncated( " 0x" );
		frame.appendNumber( data.szFrames[i], 16 );
		frame.appendRepeated( '\n', 1 );
		static_cast<void>( SIRPlatformDebug::writeEmergency( { frame.getView().getData(), frame.getView().getSize() } ) );
	}
	return eResult == SIRDiagnosticResult::DiagnosticOk || eResult == SIRDiagnosticResult::DiagnosticPartial;
}

bool SIREmergencyDiagnostics::record( const SIREmergencyRecord& data ) noexcept
{
	const bool bWritten = writeRecord( data );
	SIRCrashHandler::report( data );
	return bWritten;
}

void SIREmergencyDiagnostics::beginTermination( void ) noexcept
{
	// No payload is published through this flag. A recursive or competing
	// failure exits immediately, even when the owner is blocked in the sink.
	if constexpr ( std::atomic<uint32_t>::is_always_lock_free ) {
		uint32_t nExpected = 0;
		if ( s_nTerminating.compare_exchange_strong( nExpected, 1, std::memory_order_relaxed ) ) {
			return;
		}
	}
	SIRPlatformDebug::terminateImmediately();
}

void SIREmergencyDiagnostics::finishTermination( const SIREmergencyRecord& data ) noexcept
{
	static_cast<void>( writeRecord( data ) );
	SIRCrashHandler::report( data );
	if constexpr ( std::atomic<PanicSink>::is_always_lock_free ) {
		const PanicSink pfnSink = s_pfnPanicSink.load( std::memory_order_acquire );
		if ( pfnSink != nullptr ) {
			pfnSink( data );
		}
	}
	SIRPlatformDebug::breakIfAttached();
	SIRPlatformDebug::terminateImmediately();
}

void SIREmergencyDiagnostics::terminate( const SIREmergencyRecord& data ) noexcept
{
	beginTermination();
	finishTermination( data );
}
