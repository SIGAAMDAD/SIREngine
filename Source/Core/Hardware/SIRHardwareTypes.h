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

#ifndef __SIR_HARDWARE_TYPES_H__
#define __SIR_HARDWARE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hardware/CPU/SIRCPUInfo.h>
#include <Core/Platform/Shared/Memory/SIRPlatformMemory.h>
#include <Core/Hardware/Storage/SIRStorageTypes.h>

enum class SIRHardwareResult : uint8_t
{
	HardwareOk,
	HardwarePartial,
	HardwareUnknown,
	HardwareUnsupported,
	HardwareAccessDenied,
	HardwareStale,
	HardwareOutOfCapacity,
	HardwareInvalid,
	HardwareOsError
};

enum class SIRCPUDescriptorField : uint32_t
{
	CpuDescriptorLogicalCount = 1U << 0,
	CpuDescriptorPhysicalCount = 1U << 1,
	CpuDescriptorVendor = 1U << 2,
	CpuDescriptorBrand = 1U << 3,
	CpuDescriptorFeatures = 1U << 4,
	CpuDescriptorCacheLine = 1U << 5,
	CpuDescriptorL1DataCache = 1U << 6,
	CpuDescriptorL2Cache = 1U << 7,
	CpuDescriptorL3Cache = 1U << 8
};

struct SIRCPUDescriptor
{
	SIRCPUInfoData info;
	uint32_t nValidFields;
};
enum class SIRMemoryDescriptorField : uint32_t
{
	MemoryDescriptorTotalPhysical = 1U << 0,
	MemoryDescriptorAvailablePhysical = 1U << 1
};

struct SIRMemoryDescriptor
{
	// The raw records retain their own validity masks for optional fields.
	SIRSystemMemoryStats system;
	SIRProcessMemoryStats process;
	uint32_t nValidFields;
};

struct SIRHardwareSnapshot
{
	SIRCPUDescriptor cpu;
	SIRMemoryDescriptor memory;
	uint32_t nGeneration;
};

#endif // __SIR_HARDWARE_TYPES_H__
