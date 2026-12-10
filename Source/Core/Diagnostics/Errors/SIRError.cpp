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

#include <Core/Diagnostics/Errors/SIRError.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>

void SIRError::report( const SIRErrorContext& context ) noexcept
{
	if ( context.eDisposition == SIRErrorDisposition::Fatal ) {
		SIR_LOG_FATAL(
			LogDiagnostics, "{}: error {} (native {}) on {}: {}", context.Subsystem, context.nErrorCode, context.nNativeCode, context.Resource, context.Message
		);
	}
	const SIRLogSeverity eSeverity = context.eDisposition == SIRErrorDisposition::Recovered || context.eDisposition == SIRErrorDisposition::Retry
										 ? SIRLogSeverity::LogWarning
										 : SIRLogSeverity::LogError;
	if ( !LogDiagnostics.isSuppressed( eSeverity ) ) {
		SIRLogger::log(
			LogDiagnostics,
			SIRLogSite( context.source, eSeverity ),
			FMT_STRING( "{}: error {} (native {}) on {}: {}" ),
			context.Subsystem,
			context.nErrorCode,
			context.nNativeCode,
			context.Resource,
			context.Message
		);
	}
}
