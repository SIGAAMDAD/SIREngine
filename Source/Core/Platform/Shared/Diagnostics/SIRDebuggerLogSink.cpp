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

#include <Core/Platform/Shared/Diagnostics/SIRDebuggerLogSink.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformDebug.h>
#include <Core/Strings/Formatting/SIRStringFormatter.h>

SIRLogSinkResult SIRDebuggerLogSink::write( const SIRLogRecord& record ) noexcept
{
	if ( !SIRPlatformDebug::isDebuggerAttached() ) {
		return SIRLogSinkResult::LogSinkOk;
	}
	char szOutput[1024];
	const SIRStringFormatResult result =
		SIRStringFormatter::write( szOutput, FMT_STRING( "[{}][{}] {}\n" ), record.Category, sirLogSeverityName( record.eSeverity ), record.Message );
	if ( result.bFailed ) {
		return SIRLogSinkResult::LogSinkError;
	}
#if SIR_PLATFORM_WIN32
	OutputDebugStringA( szOutput );
	return SIRLogSinkResult::LogSinkOk;
#else
	return SIRPlatformDebug::writeEmergency( { szOutput, result.nBytes } ) == SIRDiagnosticResult::DiagnosticOk ? SIRLogSinkResult::LogSinkOk
																												: SIRLogSinkResult::LogSinkError;
#endif
}
