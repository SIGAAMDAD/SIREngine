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

#ifndef __SIR_CRASH_CONTEXT_H__
#define __SIR_CRASH_CONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Strings/SIRStringView.h>
enum class SIRCrashReason : uint8_t
{
	NativeCrash,
	Assertion,
	Ensure,
	FatalError,
	OutOfMemory,
	DeviceLost,
	ThreadHang,
	AbnormalShutdown
};

// File records are versioned and self-sized. PC/register values use 64-bit
// storage even on 32-bit targets. Native register ordering is architecture-specific.
struct SIRCrashRecordHeader
{
	uint32_t nMagic{ 0x43524953u }; // SIRC
	uint16_t nVersion{ 2 };
	uint16_t nKind{};
	uint32_t nBytes{};
};

struct SIRCrashBreadcrumb
{
	uint64_t nTimestampNs{};
	uint64_t nEvent{};
	uint64_t nArgument{};
};

struct SIRCrashLogRecord
{
	uint64_t nTimestampNs{};
	uint32_t nCategory{};
	uint8_t nSeverity{};
	char szMessage[192]{};
};

struct SIRCrashContext
{
	SIRCrashRecordHeader header{};
	SIRCrashReason eReason{};
	uint8_t bContinuable{};
	uint8_t nPointerBytes{ sizeof( uintptr_t ) };
	uint8_t nArchitecture{}; // 1=x86, 2=x64, 3=ARM64, 4=ARM32
	uint32_t nProcessId{};
	uint64_t nThreadId{};
	uint64_t nFaultAddress{};
	uint64_t nProgramCounter{};
	uint64_t nStackPointer{};
	uint64_t nNativeCode{};
	uint64_t nCommittedBytes{};
	uint64_t nBudgetBytes{};
	uint32_t nLine{};
	uint32_t nFrameCount{};
	uint32_t nRegisterCount{};
	uint32_t nBreadcrumbCount{};
	uint32_t nRecentLogCount{};
	SIRCrashLogRecord szRecentLogs[8]{};
	uint64_t szFrames[48]{};
	uint64_t szRegisters[32]{};
	SIRCrashBreadcrumb szBreadcrumbs[32]{};
	char szBuild[96]{};
	char szFile[192]{};
	char szFunction[96]{};
	char szExpression[160]{};
	char szMessage[384]{};
};

struct SIRCrashModuleRecord
{
	SIRCrashRecordHeader header{};
	uint64_t nBase{};
	uint64_t nEnd{};
	uint8_t nBuildIdBytes{};
	uint8_t szBuildId[32]{};
	char szPath[512]{};
};

struct SIRCrashConfig
{
	SIRStringView ReportPath{};
	SIRStringView DumpPath{};
	SIRStringView BuildIdentity{};
	bool bGenerateCoreDump{};
};

#endif // __SIR_CRASH_CONTEXT_H__
