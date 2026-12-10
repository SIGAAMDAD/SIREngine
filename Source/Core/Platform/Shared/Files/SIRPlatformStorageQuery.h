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

#ifndef __SIR_PLATFORM_STORAGE_QUERY_H__
#define __SIR_PLATFORM_STORAGE_QUERY_H__

#include <Core/SIRPCH.h>
#include <Core/Strings/SIRStringView.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#if SIR_PLATFORM_WIN32
#elif !PlatformLinux
#error "SIRPlatformStorageQuery currently supports Windows and Linux only"
#endif

#if defined( SIR_PRAGMA_ONCE_SUPPORTED ) && SIR_PRAGMA_ONCE_SUPPORTED
#endif

enum class SIRPlatformStorageResult : uint8_t
{
	PlatformStorageOk,
	PlatformStoragePartial,
	PlatformStorageUnknown,
	PlatformStorageUnsupported,
	PlatformStorageAccessDenied,
	PlatformStorageInvalid,
	PlatformStorageOsError
};

enum class SIRStorageMedium : uint8_t
{
	StorageMediumUnknown = 0,
	StorageMediumRotational = 1,
	StorageMediumSolidState = 2,
	StorageMediumOptical = 3,
	StorageMediumMemory = 4
};

enum class SIRStorageBus : uint8_t
{
	StorageBusUnknown = 0,
	StorageBusATA = 1,
	StorageBusSATA = 2,
	StorageBusSCSI = 3,
	StorageBusSAS = 4,
	StorageBusNVMe = 5,
	StorageBusUSB = 6,
	StorageBusVirtual = 7,
	StorageBusNetwork = 8
};

enum class SIRStorageAdvice : uint8_t
{
	StorageAdviceNormal = 0,
	StorageAdviceSequential = 1,
	StorageAdviceRandom = 2,
	StorageAdviceWillNeed = 3
};

enum class SIRStorageField : uint32_t
{
	StorageFileSystemDevice = 1U << 0,
	StorageMountId = 1U << 1,
	StorageFileSystemType = 1U << 2,
	StorageAllocationUnit = 1U << 3,
	StorageTotalBytes = 1U << 4,
	StorageFreeBytes = 1U << 5,
	StorageAvailableBytes = 1U << 6,
	StorageReadOnly = 1U << 7,
	StorageObservationTime = 1U << 8,
	StorageMedium = 1U << 9,
	StorageBus = 1U << 10,
	StorageSchedulingDomain = 1U << 11,
	StorageLogicalSectorSize = 1U << 12,
	StoragePhysicalSectorSize = 1U << 13,
	StorageOptimalTransferSize = 1U << 14,
	StorageMaximumTransferSize = 1U << 15
};

enum class SIRStorageSource : uint32_t
{
	StorageSourceAdvisoryPath = 1U << 0,
	StorageSourceOpenHandle = 1U << 1
};

enum class SIRStorageVolumeAttribute : uint32_t
{
	StorageVolumeReadOnly = 1U << 0
};

// SIRDevice major/minor identify a Linux filesystem, not a physical disk.
// The mount ID is local to the mount namespace and can be reused after unmount.
struct SIRPlatformStorageObservation
{
	uint64_t nMountId;
	uint64_t nAllocationUnitBytes;
	uint64_t nTotalBytes;
	uint64_t nFreeBytes;
	uint64_t nAvailableBytes;
	uint64_t nObservedMonotonicNanoseconds;
	uint32_t nDeviceMajor;
	uint32_t nDeviceMinor;
	uint32_t nValidFields;
	uint32_t nSourceFlags;
	uint32_t nVolumeAttributes;
	uint32_t nNativeError;
	uint32_t nSchedulingDomain;
	SIRStorageMedium eMedium;
	SIRStorageBus eBus;
	uint32_t nLogicalSectorSize;
	uint32_t nPhysicalSectorSize;
	uint32_t nOptimalTransferSize;
	uint32_t nMaximumTransferSize;
	char szFileSystemType[32];
};

class SIRPlatformStorageQuery final
{
public:
	explicit SIRPlatformStorageQuery( void ) = delete;
	explicit SIRPlatformStorageQuery( const SIRPlatformStorageQuery& ) = delete;
	explicit SIRPlatformStorageQuery( SIRPlatformStorageQuery&& ) = delete;
	~SIRPlatformStorageQuery() = delete;

	SIRPlatformStorageQuery& operator=( const SIRPlatformStorageQuery& ) = delete;
	SIRPlatformStorageQuery& operator=( SIRPlatformStorageQuery&& ) = delete;

	// Cold, read-only observation of an existing path. A later open may resolve to another volume.
	[[nodiscard]] static SIRPlatformStorageResult queryPath( const char *pszUtf8Path, SIRPlatformStorageObservation *pObservation ) noexcept;
	[[nodiscard]] static SIRPlatformStorageResult queryPath( SIRStringView path, SIRPlatformStorageObservation *pObservation ) noexcept;

	// Borrow a Linux descriptor or Windows HANDLE for the duration of the call.
	// The caller must keep it open and prevent concurrent replacement.
#if SIR_PLATFORM_WIN32
	[[nodiscard]] static SIRPlatformStorageResult queryNativeFile( HANDLE hFile, SIRPlatformStorageObservation *pObservation ) noexcept;
#elif PlatformLinux
	[[nodiscard]] static SIRPlatformStorageResult queryNativeFile( int nFile, SIRPlatformStorageObservation *pObservation ) noexcept;
#endif
};

#endif // __SIR_PLATFORM_STORAGE_QUERY_H__
