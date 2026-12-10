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

#include <Core/Diagnostics/Debugging/SIRDiagnosticBreadcrumbs.h>

// Only the originating thread accesses its ring; never read it from a signal handler.
static thread_local SIRCrashBreadcrumb g_szBreadcrumbs[32]{};
static thread_local uint64_t g_nBreadcrumbPosition{};

void SIRDiagnosticBreadcrumbs::record( uint64_t nEvent, uint64_t nArgument ) noexcept
{
	const uint64_t nTime =
		static_cast<uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count() );
	g_szBreadcrumbs[g_nBreadcrumbPosition++ % 32] = { nTime, nEvent, nArgument };
}

uint32_t SIRDiagnosticBreadcrumbs::capture( SIRSpan<SIRCrashBreadcrumb, uint32_t> output ) noexcept
{
	const uint32_t nCount = static_cast<uint32_t>( std::min( std::min( g_nBreadcrumbPosition, uint64_t( 32 ) ), uint64_t( output.size() ) ) );
	for ( uint32_t i = 0; i < nCount; ++i ) {
		output.data()[i] = g_szBreadcrumbs[( g_nBreadcrumbPosition - nCount + i ) % 32];
	}
	return nCount;
}
