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

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Diagnostics/SIREmergencyDiagnostics.h>
#include <Core/Diagnostics/SIRDiagnosticSourceLocation.h>
#include <Core/Diagnostics/Backtrace/SIRBacktrace.h>
#include <Core/Strings/SIRStringBuilder.h>
#include <Core/Platform/Shared/SIRPlatformContext.h>
#include <Core/Platform/Shared/Diagnostics/SIRPlatformDebug.h>

static SIREmergencyRecord sirMakeAssertRecord( const SIRAssertContext& context, SIREmergencySeverity eSeverity, SIRStringView message ) noexcept
{
	SIREmergencyRecord data{};
	data.eSeverity = eSeverity;
	data.nLine = context.nLine;
	SIRPlatformContextData native{};
	if ( SIRPlatformContext::capture( &native ) ) {
		data.nProcessId = native.nProcessId;
		data.nThreadId = native.nThreadId;
	}
	SIRStringBuilder{ data.szFile, sizeof( data.szFile ) }.appendTruncated(
		SIRDiagnosticFileIdentity::canonical( SIRStringView::fromCString( context.pszFile ) )
	);
	SIRStringBuilder{ data.szFunction, sizeof( data.szFunction ) }.appendTruncated( SIRStringView::fromCString( context.pszFunction ) );
	SIRStringBuilder{ data.szExpression, sizeof( data.szExpression ) }.appendTruncated( SIRStringView::fromCString( context.pszExpression ) );
	SIRStringBuilder{ data.szMessage, sizeof( data.szMessage ) }.appendTruncated( message );
	data.nFrameCount = SIRBacktrace::capture( SIRSpan<uintptr_t, uint32_t>( data.szFrames, 48 ), 2 );
	if ( data.nFrameCount != 0 ) {
		data.nReturnAddress = data.szFrames[0];
	}
	return data;
}

void SIRAssert::beginFailure() noexcept
{
	SIREmergencyDiagnostics::beginTermination();
}

void SIRAssert::fail( const SIRAssertContext& context ) noexcept
{
	beginFailure();
	finishFailure( context, nullptr, 0 );
}

void SIRAssert::finishFailure( const SIRAssertContext& context, const char *pMessage, uint32_t nBytes ) noexcept
{
	const SIREmergencyRecord data = sirMakeAssertRecord(
		context, context.bFatalLog ? SIREmergencySeverity::EmergencyFatalLog : SIREmergencySeverity::EmergencyFatal, { pMessage, nBytes }
	);
	SIREmergencyDiagnostics::finishTermination( data );
}

bool SIRAssert::reportEnsure( const SIRAssertContext& context, const char *pMessage, uint32_t nBytes ) noexcept
{
	const SIREmergencyRecord data = sirMakeAssertRecord( context, SIREmergencySeverity::EmergencyEnsure, { pMessage, nBytes } );
	static_cast<void>( SIREmergencyDiagnostics::record( data ) );
	return false;
}

bool SIRAssert::claimEnsure( std::atomic<uint32_t>& nClaim ) noexcept
{
	uint32_t nExpected = 0;
	return nClaim.compare_exchange_strong( nExpected, 1, std::memory_order_relaxed );
}
