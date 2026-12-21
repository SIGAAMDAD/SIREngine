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

#ifndef __SIR_CRASHHANDLER_H__
#define __SIR_CRASHHANDLER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Crash/SIRCrashContext.h>
struct SIREmergencyRecord;
struct SIRLogRecord;

class SIRCrashHandler final
{
public:
	// Initialize on the startup thread before creating engine worker threads.
	// No engine allocator is required.
	static bool initialize( const SIRCrashConfig& config ) noexcept;
	// Join or unregister all other registered threads before shutdown.
	static bool shutdown() noexcept;
	// Idempotent for the calling thread; external threads must register explicitly.
	static bool registerCurrentThread() noexcept;
	static void unregisterCurrentThread() noexcept;
	static void setMemorySnapshot( uint64_t nCommitted, uint64_t nBudget ) noexcept;
	static void recordLog( const SIRLogRecord& record ) noexcept;
	static void report( const SIREmergencyRecord& record ) noexcept;
	static bool reportIncident( SIRCrashReason eReason, SIRStringView message, uint64_t nThreadId = 0 ) noexcept;

private:
	static void recordLogFields( uint64_t nTimestampNs, uint32_t nCategory, uint8_t nSeverity, SIRStringView message ) noexcept;
};

#endif // __SIR_CRASHHANDLER_H__
