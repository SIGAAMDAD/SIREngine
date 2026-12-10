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

#ifndef __SIR_HARDWARE_STORAGE_TYPES_H__
#define __SIR_HARDWARE_STORAGE_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformStorageQuery.h>
#include <Core/Strings/SIRStringView.h>

enum class SIRStorageTransport : uint8_t
{
	StorageTransportUnknown,
	StorageTransportSata,
	StorageTransportSas,
	StorageTransportNvme,
	StorageTransportUsb,
	StorageTransportEmmc,
	StorageTransportUfs,
	StorageTransportVirtual,
	StorageTransportNetwork,
	StorageTransportOther
};

enum class SIRStorageMedia : uint8_t
{
	StorageMediaUnknown,
	StorageMediaRotational,
	StorageMediaSolidState,
	StorageMediaHybrid,
	StorageMediaMemory,
	StorageMediaOther
};

enum class SIRStorageDeviceField : uint32_t
{
	StorageDeviceCapacity = 1U << 0,
	StorageDeviceLogicalSector = 1U << 1,
	StorageDevicePhysicalSector = 1U << 2,
	StorageDeviceTransport = 1U << 3,
	StorageDeviceMedia = 1U << 4
};

struct SIRStorageDeviceDescriptor
{
	uint64_t nCapacityBytes;
	uint32_t nLogicalSectorBytes;
	uint32_t nPhysicalSectorBytes;
	uint32_t nValidFields;
	SIRStorageTransport eTransport;
	SIRStorageMedia eMedia;
};

struct SIRStorageDescriptor
{
	SIRPlatformStorageObservation volume;
	// This slice publishes volume observations only. Backing device fields are invalid.
	SIRStorageDeviceDescriptor device;
	uint32_t nGeneration;
};

struct SIRStorageQuery
{
	SIRStringView Path;
	uint32_t nGeneration;
};
#endif // __SIR_HARDWARE_STORAGE_TYPES_H__
