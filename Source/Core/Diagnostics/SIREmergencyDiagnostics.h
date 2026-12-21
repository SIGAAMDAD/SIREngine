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

#ifndef __SIR_EMERGENCYDIAGNOSTICS_H__
#define __SIR_EMERGENCYDIAGNOSTICS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if defined( SIR_PRAGMA_ONCE_SUPPORTED ) && SIR_PRAGMA_ONCE_SUPPORTED
#endif

enum class SIREmergencySeverity : uint8_t
{
	EmergencyEnsure,
	EmergencyFatal,
	EmergencyFatalLog
};

// Owned, bounded data. Full text arrays need not be NUL-terminated.
struct SIREmergencyRecord
{
	SIREmergencySeverity eSeverity;
	uint32_t nLine;
	uint32_t nProcessId;
	uint64_t nThreadId;
	uintptr_t nReturnAddress;
	uint32_t nFrameCount;
	uintptr_t szFrames[48];
	char szFile[192];
	char szFunction[96];
	char szExpression[160];
	char szMessage[384];
};

class SIREmergencyDiagnostics final
{
public:
	explicit SIREmergencyDiagnostics( void ) = delete;
	explicit SIREmergencyDiagnostics( const SIREmergencyDiagnostics& ) = delete;
	explicit SIREmergencyDiagnostics( SIREmergencyDiagnostics&& ) = delete;

	SIREmergencyDiagnostics& operator=( const SIREmergencyDiagnostics& ) = delete;
	SIREmergencyDiagnostics& operator=( SIREmergencyDiagnostics&& ) = delete;

	// Synchronous, best-effort submission on a normal thread. No setup needed.
	[[nodiscard]] static bool record( const SIREmergencyRecord& data ) noexcept;
	[[noreturn]] static void terminate( const SIREmergencyRecord& data ) noexcept;

private:
	friend class SIRAssert;
	friend class SIRLoggerSystem;

	using PanicSink = void ( * )( const SIREmergencyRecord& ) noexcept;
	// The optional sink must be a process-lifetime function; it owns no record storage.
	static void setPanicSink( PanicSink pfnSink ) noexcept;
	static std::atomic<PanicSink> s_pfnPanicSink;

	static void beginTermination( void ) noexcept;
	[[noreturn]] static void finishTermination( const SIREmergencyRecord& data ) noexcept;
	[[nodiscard]] static bool writeRecord( const SIREmergencyRecord& data ) noexcept;

	static std::atomic<uint32_t> s_nTerminating;
};

#endif // __SIR_EMERGENCYDIAGNOSTICS_H__
