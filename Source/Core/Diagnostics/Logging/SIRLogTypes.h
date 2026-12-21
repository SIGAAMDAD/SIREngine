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

#ifndef __SIR_LOGTYPES_H__
#define __SIR_LOGTYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRStringView.h>
#include <Core/Diagnostics/SIRDiagnosticSourceLocation.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
enum class SIRLogSeverity : uint8_t
{
	LogTrace,
	LogDebug,
	LogInfo,
	LogWarning,
	LogError,
	LogFatal,
	LogOff
};

#ifndef SIR_LOG_COMPILED_MINIMUM
#define SIR_LOG_COMPILED_MINIMUM SIRLogSeverity::LogTrace
#endif

static_assert( SIR_LOG_COMPILED_MINIMUM <= SIRLogSeverity::LogOff, "Invalid global logging severity" );

// Immutable call-site metadata. Ordinary log macros instantiate this once per site.
// Dynamically sourced error reports can construct the same record on the stack.
struct SIRLogSite
{
	SIRDiagnosticSourceLocation source;
	uint64_t nSourceId;
	SIRLogSeverity eSeverity;
	SIRStringView Format;

	constexpr SIRLogSite( const SIRDiagnosticSourceLocation& rSource, SIRLogSeverity eLevel, SIRStringView format = {} ) noexcept
		: source( rSource ),
		  nSourceId( SIRDiagnosticFileIdentity::hash( rSource.File ) ),
		  eSeverity( eLevel ),
		  Format( format )
	{
	}
};

enum class SIRLogResult : uint8_t
{
	LogOk,
	LogAccepted,
	LogFiltered,
	LogDroppedFull,
	LogUnregistered,
	LogStale,
	LogClosing,
	LogInvalid,
	LogUnsupported,
	LogLimit,
	LogBusy,
	LogWrongThread,
	LogReentrant,
	LogFormatError
};

enum class SIRLogRecordFlag : uint8_t
{
	LogTruncated = 1,
	LogInvalidText = 2,
	LogFormattingFailed = 4
};

// Borrowed record: sinks may read only until write() returns.
struct SIRLogRecord
{
	uint64_t nTimestampNs{};
	uint64_t nThreadId{};
	uint64_t nProducerGeneration{};
	uint64_t nProducerSequence{};
	uint64_t nDeliverySequence{};
	uint64_t nSourceId{};
	uint32_t iProducer{};
	uint32_t nCategory{};
	uint32_t nSourceLine{};
	SIRLogSeverity eSeverity{};
	uint8_t nFlags{};
	SIRStringView Category{};
	SIRStringView Source{};
	SIRStringView Function{};
	SIRStringView Message{};
};

struct SIRLogWriteSlot
{
	SIRLogRecord *pRecord{};
	SIRSpan<char, uint32_t> message{};
};

struct SIRIniEntry;

struct SIRLoggerSystemConfig
{
	const SIRContainerAllocator *pMetadataAllocator{};
	uint32_t nProducerLanes{ 4 };
	uint32_t nRingCapacity{ 32 };
	uint32_t nHighSeverityReserve{ 4 };
	uint32_t nMessageBytes{ 512 };
	uint32_t nSourceBytes{ 256 };
	uint32_t nFunctionBytes{ 128 };
	uint32_t nCategoryCapacity{ 32 };
	uint32_t nFlushTimeoutMilliseconds{ 2000 };
	uint32_t nSinkCapacity{ 4 };
	SIRStringView FilePath{};
	bool bEnableFile{ false };
	bool bEnableConsole{ true };
	bool bEnableDebugger{ false };
	// Zero disables history. Nonzero retains the most recent delivered records.
	uint32_t nBacklogCapacity{};
	// Borrowed startup inputs; INI defaults are applied before command overrides.
	SIRSpan<const SIRIniEntry> BootIni{};
	SIRStringView BootCommands{};
};

struct SIRLogStats
{
	uint64_t nAccepted{};
	uint64_t nFiltered{};
	uint64_t nDroppedFull{};
	uint64_t nUnregistered{};
	uint64_t nRejectedRegistration{};
	uint64_t nTruncated{};
	uint64_t nFormatErrors{};
	uint64_t nReentrant{};
	uint64_t nSinkLost{};
	uint64_t nSinkErrors{};
};

inline SIRStringView sirLogSeverityName( SIRLogSeverity eSeverity ) noexcept
{
	switch ( eSeverity ) {
	case SIRLogSeverity::LogTrace:
		return "Trace";
	case SIRLogSeverity::LogDebug:
		return "Debug";
	case SIRLogSeverity::LogInfo:
		return "Info";
	case SIRLogSeverity::LogWarning:
		return "Warning";
	case SIRLogSeverity::LogError:
		return "Error";
	case SIRLogSeverity::LogFatal:
		return "Fatal";
	default:
		return "Off";
	}
}
#endif // __SIR_LOGTYPES_H__
