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

#ifndef __SIR_PLATFORM_MEMORY_H__
#define __SIR_PLATFORM_MEMORY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

// Optional process fields are described by nValidFields; unavailable values are zero.
enum class SIRProcessMemoryField : uint32_t
{
	ProcessMemoryResident = 1U << 0,
	ProcessMemoryPeakResident = 1U << 1,
	ProcessMemoryPrivateCommitted = 1U << 2,
	ProcessMemoryVirtualAddress = 1U << 3,
	ProcessMemoryPageFaults = 1U << 4,
	ProcessMemoryAnonymousResident = 1U << 5
};

enum class SIRSystemMemoryField : uint32_t
{
	SystemMemoryCommit = 1U << 0,
	SystemMemoryGroupLimit = 1U << 1,
	SystemMemoryGroupUsage = 1U << 2,
	SystemMemorySwap = 1U << 3
};

struct SIRSystemMemoryStats
{
	uint64_t nTotalPhysicalBytes;
	uint64_t nAvailablePhysicalBytes;
	uint64_t nTotalSwapBytes;
	uint64_t nAvailableSwapBytes;
	uint64_t nCommitLimitBytes;
	uint64_t nCommittedBytes;
	uint64_t nGroupMemoryLimitBytes;
	uint64_t nGroupMemoryUsageBytes;
	uint32_t nValidFields;
};

struct SIRProcessMemoryStats
{
	uint64_t nResidentBytes;
	uint64_t nPeakResidentBytes;
	uint64_t nPrivateCommittedBytes;
	uint64_t nVirtualAddressBytes;
	uint64_t nPageFaultCount;
	uint64_t nAnonymousResidentBytes;
	uint32_t nValidFields;
};

// OS snapshots are observations, not the SIR allocation manager's accounting.
// Group limits/usage describe a cgroup or job; other processes may share them.
class SIRPlatformMemory
{
public:
	explicit SIRPlatformMemory( void ) = delete;
	explicit SIRPlatformMemory( const SIRPlatformMemory& ) = delete;
	explicit SIRPlatformMemory( SIRPlatformMemory&& ) = delete;
	~SIRPlatformMemory() = delete;

	SIRPlatformMemory& operator=( const SIRPlatformMemory& ) = delete;
	SIRPlatformMemory& operator=( SIRPlatformMemory&& ) = delete;

	static bool querySystem( SIRSystemMemoryStats *pStats ) noexcept;
	static bool queryProcess( SIRProcessMemoryStats *pStats ) noexcept;
};

#endif // __SIR_PLATFORM_MEMORY_H__
