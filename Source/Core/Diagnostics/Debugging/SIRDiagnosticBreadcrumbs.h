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

#ifndef __SIR_DIAGNOSTIC_BREADCRUMBS_H__
#define __SIR_DIAGNOSTIC_BREADCRUMBS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRHashOps.h>

#include <Core/Diagnostics/Crash/SIRCrashContext.h>
#include <Core/Containers/Views/SIRSpan.h>

class SIRDiagnosticBreadcrumbs final
{
public:
	static void record( uint64_t nEvent, uint64_t nArgument = 0 ) noexcept;
	static uint32_t capture( SIRSpan<SIRCrashBreadcrumb, uint32_t> output ) noexcept;
};
#ifndef SIR_BREADCRUMBS_ENABLED
#define SIR_BREADCRUMBS_ENABLED 1
#endif
#if SIR_BREADCRUMBS_ENABLED
#define SIR_BREADCRUMB( text ) SIRDiagnosticBreadcrumbs::record( SIRHashOps::fnv64CString( text ) )
#define SIR_BREADCRUMB_VALUE( text, value ) SIRDiagnosticBreadcrumbs::record( SIRHashOps::fnv64CString( text ), value )
#else
#define SIR_BREADCRUMB( text ) static_cast<void>( 0 )
#define SIR_BREADCRUMB_VALUE( text, value ) static_cast<void>( 0 )
#endif
#endif // __SIR_DIAGNOSTIC_BREADCRUMBS_H__
