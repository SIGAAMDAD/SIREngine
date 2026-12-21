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

#ifndef __SIR_LOGGERSINK_H__
#define __SIR_LOGGERSINK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Logging/SIRLogTypes.h>

enum class SIRLogSinkResult : uint8_t
{
	LogSinkOk,
	LogSinkFull,
	LogSinkBusy,
	LogSinkError,
	LogSinkInvalid,
	LogSinkUnsupported
};

struct SIREmergencyRecord;

class SIRLoggerSink
{
public:
	SIRLoggerSink( void ) noexcept = default;
	SIRLoggerSink( const SIRLoggerSink& ) = delete;
	SIRLoggerSink( SIRLoggerSink&& ) = delete;
	virtual ~SIRLoggerSink( void ) noexcept = default;

	SIRLoggerSink& operator=( const SIRLoggerSink& ) = delete;
	SIRLoggerSink& operator=( SIRLoggerSink&& ) = delete;

	SIR_NODISCARD virtual SIRLogSinkResult write( const SIRLogRecord& record ) noexcept = 0;
	SIR_NODISCARD virtual SIRLogSinkResult flush( void ) noexcept = 0;

	// Cached on attachment. Opt in only if panicWrite never waits, allocates,
	// enters the logger, or calls a subsystem that can be held by a failed thread.
	SIR_NODISCARD virtual bool canBeUsedOnPanicThread( void ) const noexcept;
	virtual void panicWrite( const SIREmergencyRecord& ) noexcept;
};

SIR_FORCEINLINE bool SIRLoggerSink::canBeUsedOnPanicThread( void ) const noexcept
{
	return false;
}

SIR_FORCEINLINE void SIRLoggerSink::panicWrite( const SIREmergencyRecord& ) noexcept
{
}

#endif // __SIR_LOGGERSINK_H__
