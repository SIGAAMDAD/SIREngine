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

#ifndef __SIR_ANIMATION_SYSTEM_H__
#define __SIR_ANIMATION_SYSTEM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRAnimationCore.h"
#include "SIRAnimationPose.h"
#include "SIRAnimationIntegration.h"
#include <Core/Jobs/SIRTaskTypes.h>

class SIRMemoryManager;
class SIRResourceGraph;
class SIRTaskScheduler;
class SIRTaskGraph;

// These pointers are borrowed engine dependencies, not subsystem-owned
// schedulers, resource catalogs, native devices or memory allocators.
struct SIRAnimationSystemConfig
{
	SIRMemoryManager *pMemory;
	SIRResourceGraph *pResources;
	SIRTaskScheduler *pTasks;
	SIRTaskGraph *pTaskGraph;
	SIRAnimationEventSink *pEvents;
	SIRAnimationSkinningBridge *pSkinning;
	SIRAnimationPhysicsBridge *pPhysics;
	SIRAnimationResidencyBridge *pResidency;
	SIRAnimationAttachmentBridge *pAttachments;
	uint32_t nMaximumInstances;
	uint32_t nMaximumBonesPerInstance;
	uint32_t nMaximumPublishedPoseSlots;
	uint64_t nCpuScratchBudgetBytes;
};

struct SIRAnimationTickRequest
{
	SIRAnimationTick tick;
	SIRAnimationBudgetGrant admittedBudget;
	uint32_t nMaximumScheduledInstances;
	uint32_t nMandatoryPhysicsBoneCount;
};

// An accepted tick schedules work through existing Core Jobs. The task handle
// proves only CPU/provider task completion, not native graphics fence retirement.
struct SIRAnimationTickReceipt
{
	SIRTaskHandle completionTask;
	SIRAnimationTick tick;
	uint32_t nScheduledInstances;
	uint32_t nRejectedInstances;
};

// Public subsystem entry point. Concrete service implementation owns the
// private SoA registry and pose buffers; interfaces above describe cross-owner
// seams and may be provided by separate animation subsystem implementations.
class SIRAnimationSystem
{
public:
	SIRAnimationSystem( void ) noexcept = default;
	virtual ~SIRAnimationSystem( void ) noexcept = default;

	virtual SIRAnimationResult getPosePublisher( SIRAnimationPosePublisher **ppPublisher ) noexcept = 0;
	virtual SIRAnimationResult getInstanceRegistry( SIRAnimationInstanceRegistry **ppRegistry ) noexcept = 0;

	virtual SIRAnimationResult initialize( const SIRAnimationSystemConfig& config ) noexcept = 0;
	virtual SIRAnimationResult scheduleTick( const SIRAnimationTickRequest& request, SIRAnimationTickReceipt *pReceipt ) noexcept = 0;
	virtual SIRAnimationResult cancelWorldEpoch( uint64_t nWorldEpoch, uint32_t nCancellationGeneration ) noexcept = 0;
	virtual SIRAnimationResult shutdown( void ) noexcept = 0;

protected:
private:
};

#endif // __SIR_ANIMATION_SYSTEM_H__
