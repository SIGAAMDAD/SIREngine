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

#ifndef __SIR_STREAMING_TYPES_H__
#define __SIR_STREAMING_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// These identify demand units, not GRDG resource IDs or physical allocations.
// The GRDG resource owner resolves units through the cooked manifest.
enum class SIRStreamingUnitKind : uint8_t
{
	StreamingUnitWorldCell = 0,
	StreamingUnitTerrainRegion = 1,
	StreamingUnitHlod = 2,
	StreamingUnitVirtualTexture = 3,
	StreamingUnitResourceBundle = 4,
	StreamingUnitNavigation = 5,
	StreamingUnitAudio = 6,
	StreamingUnitEntity = 7,
	StreamingUnitCount = 8
};

enum class SIRStreamingTarget : uint8_t
{
	StreamingTargetPrepared = 1,
	StreamingTargetActive = 2
};

enum class SIRStreamingStage : uint8_t
{
	StreamingStageEmpty = 0,
	StreamingStageQueued = 1,
	StreamingStagePreparing = 2,
	StreamingStagePrepared = 3,
	StreamingStageActive = 4,
	StreamingStageRetiring = 5,
	StreamingStageFailed = 6
};

enum class SIRStreamingResult : uint8_t
{
	StreamingOk = 0,
	StreamingInvalidArgument = 1,
	StreamingNotReady = 2,
	StreamingOutOfCapacity = 3,
	StreamingDuplicate = 4,
	StreamingStaleTicket = 5,
	StreamingInvalidTransition = 6,
	StreamingBusy = 7
};
typedef SIRStreamingResult sirStreamingResult_t;

struct SIRStreamingUnitKey
{
	uint64_t nContainerId;
	uint64_t nUnitId;
	uint32_t nManifestGeneration;
	uint16_t nVariant;
	SIRStreamingUnitKind eKind;
	uint8_t nReserved;
};

struct SIRStreamingDemand
{
	SIRStreamingUnitKey keyUnit;
	uint64_t nConsumerId;
	uint64_t nDeadlineTick;
	uint32_t nConsumerGeneration;
	uint32_t nRequestEpoch;
	SIRStreamingTarget eTarget;
	uint8_t nPriority;
	uint16_t nReserved;
};

struct SIRStreamingTicket
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRStreamingSnapshot
{
	SIRStreamingDemand demand;
	SIRStreamingStage eStage;
	bool bCancellationRequested;
};

struct SIRStreamingStats
{
	uint32_t nCapacity;
	uint32_t nOccupied;
	uint32_t nQueued;
	uint32_t nPreparing;
	uint32_t nPrepared;
	uint32_t nActive;
	uint32_t nRetiring;
	uint32_t nFailed;
	uint32_t nCancellationPending;
};

static_assert( sizeof( SIRStreamingTicket ) == 8, "streaming tickets require slot and generation" );

#endif // __SIR_STREAMING_TYPES_H__
