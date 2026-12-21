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

#ifndef __SIR_IO_TYPES_H__
#define __SIR_IO_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Files/SIRPlatformFile.h>

struct SIRIOHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRIOBufferHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};
enum class SIRIOResult : uint8_t
{
	Ok = 0,
	InvalidArgument,
	OutOfCapacity,
	NotReady,
	StaleHandle,
	Cancelled,
	Truncated,
	Failed,
	Busy
};

struct SIRIOBytes
{
	uint8_t *pData;
	uint64_t nSize;
};

struct SIRIOBufferLease
{
	SIRIOBufferHandle handle;
	SIRIOBytes bytes;
};

typedef SIRIOResult ( *sirIOReadAtCallback_t )( void *pSource, uint64_t nOffset, SIRIOBytes destination, uint64_t *pTransferred ) noexcept;

struct SIRIORequest
{
	void *pSource;
	sirIOReadAtCallback_t pReadAt;
	SIRIOBytes destination;
	uint64_t nOffset;
	uint64_t nBytes;
	uint64_t nDeadlineTick;
	uint8_t nPriority;
	uint32_t nSchedulingDomain;
	uint64_t nFileGeneration;
};

struct SIRIOCompletion
{
	SIRIOHandle handle;
	SIRIOResult eResult;
	uint64_t nTransferred;
	SIRFileResult eFileResult;
	bool bFileResultValid;
};

struct SIRIOBatch
{
	const SIRIORequest *pRequests;
	uint32_t nCount;

	SIR_FORCEINLINE constexpr bool isValid( void ) const noexcept
	{
		return pRequests != nullptr && nCount > 0;
	}
};

struct SIRIOBufferPoolConfig
{
	void *pStorage;
	uint64_t nStorageBytes;
	SIRIOBufferLease *pLeaseStorage;
	uint32_t nLeaseCapacity;
	uint32_t nMaxAlignment;
};

struct SIRIOPlanInput
{
	const void *pSource;
	uint64_t nWorkId;
	uint64_t nOffset;
	uint64_t nBytes;
	uint64_t nDeadlineTick;
	uint8_t nPriority;
	uint32_t nSchedulingDomain;
	uint64_t nFileGeneration;
};

struct SIRIOPlannerConfig
{
	SIRIOPlanInput *pPending;
	uint32_t nPendingCapacity;
	uint32_t nMaxMergeGap;
	uint64_t nMaxMergedBytes;
};

struct SIRIOBatchBudget
{
	uint64_t nBytes;
	uint32_t nRequests;
	uint64_t nTick;
};

struct SIRIOPhysicalRange
{
	const void *pSource;
	uint64_t nOffset;
	uint64_t nBytes;
	uint64_t nWorkId;
	uint32_t nSchedulingDomain;
};

struct SIRIOPlannedBatch
{
	SIRIOPhysicalRange *pRanges;
	uint32_t nCapacity;
	uint32_t nCount;
	SIRIOHandle handle;
};

struct SIRStoragePolicy
{
	uint32_t nPreferredReadBytes;
	uint32_t nReadAheadBytes;
	uint32_t nMaxInFlight;
	uint64_t nMaxInFlightBytes;
};

#endif // __SIR_IO_TYPES_H__
