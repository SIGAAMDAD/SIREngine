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

#ifndef __SIR_CONTAINERVALIDATION_H__
#define __SIR_CONTAINERVALIDATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// One setting for every translation unit in the program. Override through
// the build configuration, never from an individual consumer source file.
#ifndef SIR_CONTAINER_VALIDATE
#ifdef NDEBUG
#define SIR_CONTAINER_VALIDATE 0
#else
#define SIR_CONTAINER_VALIDATE 1
#endif
#endif

#if SIR_CONTAINER_VALIDATE != 0 && SIR_CONTAINER_VALIDATE != 1
#error SIR_CONTAINER_VALIDATE must be 0 or 1
#endif

// Recoverable operation checks are retained in every build configuration.
#define SIR_CONTAINER_TRY_REQUIRE( condition, failure ) \
	do { \
		if ( SIR_UNLIKELY( !( condition ) ) ) { \
			return ( failure ); \
		} \
	} while ( 0 )

// Preconditions only. Do not use for allocation failures, membership,
// overflow, state transitions, or expressions with required side effects.
#if SIR_CONTAINER_VALIDATE == 1
#define SIR_CONTAINER_REQUIRE( condition, failure ) \
	do { \
		if ( SIR_UNLIKELY( !( condition ) ) ) { \
			return ( failure ); \
		} \
	} while ( 0 )
#define SIR_CONTAINER_REQUIRE_EXPENSIVE( condition, failure ) SIR_CONTAINER_REQUIRE( condition, failure )
#else
// Materialize the Boolean once; Clang may discard expressions with side
// effects passed directly to __builtin_assume. False promises are UB.
#define SIR_CONTAINER_REQUIRE( condition, failure ) \
	do { \
		const bool bSIRCondition = !!( condition ); \
		SIR_ASSUME( bSIRCondition ); \
	} while ( 0 )
#define SIR_CONTAINER_REQUIRE_EXPENSIVE( condition, failure ) ( ( void )0 )
#endif

#endif // __SIR_CONTAINERVALIDATION_H__
