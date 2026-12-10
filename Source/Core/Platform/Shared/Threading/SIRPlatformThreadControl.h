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

#ifndef __SIR_PLATFORM_THREAD_CONTROL_H__
#define __SIR_PLATFORM_THREAD_CONTROL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

enum class SIRThreadControlResult : uint8_t
{
	ThreadControlOk = 0,
	ThreadControlInvalidArgument = 1,
	ThreadControlAccessDenied = 2,
	ThreadControlUnsupported = 3,
	ThreadControlOsError = 4
};

enum class SIRThreadPriority : uint8_t
{
	ThreadPriorityBackground = 0,
	ThreadPriorityNormal = 1,
	ThreadPriorityHigh = 2
};

struct SIRThreadAffinity
{
	uint64_t nMask;
	uint16_t nGroup;
};

// Controls the calling thread only. Windows supports explicit processor groups;
// Linux requires nGroup == 0 and a mask over CPU indices 0..63.
// Priority is an OS scheduling hint and may require extra privileges.
class SIRPlatformThreadControl
{
public:
	explicit SIRPlatformThreadControl( void ) = delete;
	explicit SIRPlatformThreadControl( const SIRPlatformThreadControl& ) = delete;
	explicit SIRPlatformThreadControl( SIRPlatformThreadControl&& ) = delete;
	~SIRPlatformThreadControl() = delete;

	SIRPlatformThreadControl& operator=( const SIRPlatformThreadControl& ) = delete;
	SIRPlatformThreadControl& operator=( SIRPlatformThreadControl&& ) = delete;

	// Opaque OS thread identity, stable for the lifetime of the calling thread.
	static uint64_t getCurrentThreadId( void ) noexcept;
	[[nodiscard]] static SIRThreadControlResult setCurrentName( const char *pszName ) noexcept;
	[[nodiscard]] static SIRThreadControlResult getCurrentName( char *pszName, uint32_t nCapacity ) noexcept;
	[[nodiscard]] static SIRThreadControlResult setCurrentAffinity( const SIRThreadAffinity& rAffinity ) noexcept;
	[[nodiscard]] static SIRThreadControlResult getCurrentAffinity( SIRThreadAffinity *pAffinity ) noexcept;
	[[nodiscard]] static SIRThreadControlResult setCurrentPriority( SIRThreadPriority ePriority ) noexcept;
};

#endif // __SIR_PLATFORM_THREAD_CONTROL_H__
