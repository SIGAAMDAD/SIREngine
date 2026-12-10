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

#ifndef __SIR_SYSTEM_INFO_H__
#define __SIR_SYSTEM_INFO_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#include <Core/Hardware/CPU/SIRCPUInfo.h>

enum class SIROperatingSystem : uint8_t
{
	OsUnknown = 0,
	OsWindows = 1,
	OsLinux = 2
};

struct SIRSystemInfoData
{
	char szOSName[32];
	char szOSRelease[128];
	char szHostName[256];
	uint64_t nUptimeSeconds;
	uint64_t nProcessId;
	uint32_t nOSMajor;
	uint32_t nOSMinor;
	uint32_t nOSBuild;
	uint32_t nPageSize;
	uint32_t nAllocationGranularity;
	SIROperatingSystem eOS;
	SIRCPUArchitecture eArchitecture;
};

// UTF-8 strings and a best-effort OS version snapshot. nOSMajor/Minor/Build
// are Windows-specific; Linux reports its kernel release as szOSRelease.
class SIRSystemInfo
{
public:
	explicit SIRSystemInfo( void ) = delete;
	explicit SIRSystemInfo( const SIRSystemInfo& ) = delete;
	explicit SIRSystemInfo( SIRSystemInfo&& ) = delete;
	~SIRSystemInfo() = delete;

	SIRSystemInfo& operator=( const SIRSystemInfo& ) = delete;
	SIRSystemInfo& operator=( SIRSystemInfo&& ) = delete;

	static bool query( SIRSystemInfoData *pInfo ) noexcept;
};

#endif // __SIR_SYSTEM_INFO_H__
