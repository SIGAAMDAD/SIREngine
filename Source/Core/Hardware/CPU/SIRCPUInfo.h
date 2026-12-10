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

#ifndef __SIR_CPU_INFO_H__
#define __SIR_CPU_INFO_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

enum class SIRCPUArchitecture : uint8_t
{
	ArchUnknown = 0,
	ArchX64 = 1,
	ArchArm64 = 2
};

enum class SIRCPUFeature : uint16_t
{
	CpuFeatureSse2 = 1ULL << 0,
	CpuFeatureSse41 = 1ULL << 1,
	CpuFeatureSse42 = 1ULL << 2,
	CpuFeaturePopcnt = 1ULL << 3,
	CpuFeatureAes = 1ULL << 4,
	CpuFeatureAvx = 1ULL << 5,
	CpuFeatureAvx2 = 1ULL << 6,
	CpuFeatureFma = 1ULL << 7,
	CpuFeatureBmi1 = 1ULL << 8,
	CpuFeatureBmi2 = 1ULL << 9,
	CpuFeatureAvx512f = 1ULL << 10,
	CpuFeatureNeon = 1ULL << 11,
	CpuFeatureSse3 = 1ULL << 12,
	CpuFeatureSsse3 = 1ULL << 13,
	CpuFeatureAvx512Vpopcntdq = 1ULL << 14
};

struct SIRCPUInfoData
{
	char szVendor[16];
	char szBrand[64];
	uint64_t nFeatures;
	uint64_t nL1DataCacheBytes;
	uint64_t nL2CacheBytes;
	uint64_t nL3CacheBytes;
	uint32_t nLogicalProcessorCount;
	uint32_t nPhysicalCoreCount; // zero if unavailable; never inferred from SMT ratio
	uint32_t nCacheLineBytes;
	uint32_t nFamily;
	uint32_t nModel;
	uint32_t nStepping;
	uint32_t nPageBytes;
	uint64_t nL1InstructionCacheBytes;
	uint32_t nL1DataWays;
	uint32_t nL2Ways;
	uint32_t nL3Ways;
	// CPUID maximum addressable logical processors sharing the cache.
	// Zero denotes unavailable information; not the scheduler's affinity mask.
	uint32_t nL1DataSharing;
	uint32_t nL2Sharing;
	uint32_t nL3Sharing;
};

class SIRCPUInfo
{
public:
	static constexpr uint32_t L1_DATA_BUDGET_BYTES = sizeof( void * ) == 4 ? 8192 : 16384;
	static constexpr uint32_t L1_WORKING_SET_BYTES = L1_DATA_BUDGET_BYTES / 2;
	static constexpr uint32_t L2_BUDGET_BYTES = 256 * 1024;
	static constexpr uint32_t L2_WORKING_SET_BYTES = L2_BUDGET_BYTES / 2;
	static constexpr uint32_t CACHE_LINE_BUDGET_BYTES = 64;

	explicit SIRCPUInfo( void ) = delete;
	explicit SIRCPUInfo( const SIRCPUInfo& ) = delete;
	explicit SIRCPUInfo( SIRCPUInfo&& ) = delete;
	~SIRCPUInfo() = delete;

	SIRCPUInfo& operator=( const SIRCPUInfo& ) = delete;
	SIRCPUInfo& operator=( SIRCPUInfo&& ) = delete;

	static bool query( SIRCPUInfoData *pInfo, void *pScratch = nullptr, size_t nScratchBytes = 0 ) noexcept;
	static bool queryFeatures( SIRCPUInfoData *pInfo ) noexcept;
	static uint32_t getLogicalProcessorCount( void ) noexcept;

private:
	static void queryInstructionSet( SIRCPUInfoData *pInfo ) noexcept;
	static bool queryTopology( SIRCPUInfoData *pInfo, void *pScratch, size_t nScratchBytes ) noexcept;
};

#endif // __SIR_CPU_INFO_H__
