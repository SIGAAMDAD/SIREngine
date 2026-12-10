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

#ifndef __SIR_ANIMATION_TYPES_H__
#define __SIR_ANIMATION_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Resources/SIRResourceTypes.h>

// This header specifies the animation-owned contract, not a cooked SIRPack layout.
// Resource keys/revisions belong to GRDG; entity generations belong to World.
// No native driver or physics-provider type is permitted in this interface.

// Version negotiation is independent of cooked skeleton/clip schema versions.
// A reader accepts same-major contracts up to its implemented minor version.
static constexpr uint16_t SIR_ANIMATION_CONTRACT_MAJOR = 1;
static constexpr uint16_t SIR_ANIMATION_CONTRACT_MINOR = 0;

struct SIRAnimationContractVersion
{
	uint32_t nStructSize;
	uint16_t nMajor;
	uint16_t nMinor;
	uint32_t nReserved;
};

// Memory is preallocated/accounted by SIRMemory, without allocation in an
// animation update. Only the animation publisher owner mutates ticket tables;
// concurrent clients retain immutable views until owner-affine release.
struct SIRAnimationCapacityContract
{
	uint64_t nCpuScratchBudgetBytes;
	uint64_t nPoseStorageBudgetBytes;
	uint64_t nGpuDerivedBudgetBytes;
	uint32_t nMaximumInstances;
	uint32_t nMaximumBonesPerInstance;
	uint32_t nMaximumPoseSlots;
	uint32_t nMaximumConcurrentReaders;
};
enum class SIRAnimationResult : uint8_t
{
	AnimationSuccess = 0,
	AnimationAccepted,
	AnimationPending,
	AnimationInvalidArgument,
	AnimationInvalidHandle,
	AnimationStaleEntity,
	AnimationStaleAsset,
	AnimationStalePose,
	AnimationVersionMismatch,
	AnimationNotResident,
	AnimationOutOfCapacity,
	AnimationAuthorityConflict,
	AnimationUnsupported,
	AnimationBusy,
	AnimationCancelled,
	AnimationFailed
};

enum class SIRAnimationAssetKind : uint8_t
{
	AnimationAssetSkeleton = 0,
	AnimationAssetClip,
	AnimationAssetGraph,
	AnimationAssetMorph,
	AnimationAssetRetarget
};

enum class SIRAnimationAuthority : uint8_t
{
	AnimationAuthorityAnimation = 0,
	AnimationAuthorityPhysics
};

enum class SIRAnimationDeformationMode : uint8_t
{
	AnimationDeformCpu = 0,
	AnimationDeformVertex,
	AnimationDeformCompute
};

enum class SIRAnimationResidency : uint8_t
{
	AnimationResidencyFull = 0,
	AnimationResidencyReduced,
	AnimationResidencyCoarse,
	AnimationResidencyDormant
};

struct SIRAnimationAssetRef
{
	SIRResourceKey keyResource;
	uint64_t nRevision;
	uint32_t nCookedFormatId;
	uint16_t nSchemaVersion;
	SIRAnimationAssetKind eKind;
	uint8_t nReserved;
};

// An instance is process-local and never serialized as a cooked source ID.
struct SIRAnimationInstance
{
	uint64_t nEntityId;
	uint32_t nEntityGeneration;
	uint32_t nWorldGeneration;
	uint32_t nSlot;
	uint32_t nSlotGeneration;
};

struct SIRAnimationTick
{
	uint64_t nFixedTick;
	uint64_t nWorldEpoch;
	uint32_t nSubstep;
	uint32_t nCancellationGeneration;
};

struct SIRAnimationTransform
{
	float fTranslation[3];
	float fRotation[4];
	float fScale[3];
};

struct SIRAnimationBounds
{
	float fMinimum[3];
	float fMaximum[3];
};

// Caller-owned, borrowed selection; an empty selection means the full rig.
struct SIRAnimationBoneSelection
{
	const uint32_t *pBoneIndices;
	uint32_t nBoneCount;
	uint32_t nSelectionRevision;
};

struct SIRAnimationInstanceDesc
{
	SIRAnimationInstance identity;
	SIRAnimationAssetRef rig;
	SIRAnimationAssetRef graph;
	uint32_t nInitialVisualLod;
	uint32_t nRequiredGameplayBoneCount;
};

// SIRSnapshot of SoA state, never a second mutable owner or a serialized memory image.
struct SIRAnimationStateSnapshot
{
	SIRAnimationInstance instance;
	SIRAnimationAssetRef graph;
	SIRAnimationTick tick;
	uint64_t nStateRevision;
	uint64_t nGraphNode;
	uint64_t nClipPhaseTick;
	uint64_t nEventCursor;
	uint64_t nRootMotionCursor;
};

struct SIRAnimationGraphLayer
{
	SIRAnimationAssetRef clip;
	uint64_t nSampleTick;
	uint32_t nMaskId;
	float fWeight;
	uint8_t bAdditive;
	uint8_t nReserved[3];
};

struct SIRAnimationEvent
{
	uint64_t nEventId;
	uint64_t nEventTick;
	uint32_t nEventType;
	uint32_t nPayloadId;
};

// Layer/event spans are borrowed from caller-supplied bounded work memory.
struct SIRAnimationGraphOutput
{
	const SIRAnimationGraphLayer *pLayers;
	const SIRAnimationEvent *pEvents;
	uint32_t nLayerCount;
	uint32_t nEventCount;
	uint64_t nNextEventCursor;
	SIRAnimationTransform rootMotionDelta;
};

// Bounded graph output storage is supplied by the evaluating caller.
struct SIRAnimationGraphScratch
{
	SIRAnimationGraphLayer *pLayers;
	SIRAnimationEvent *pEvents;
	uint32_t nLayerCapacity;
	uint32_t nEventCapacity;
};

struct SIRAnimationGraphRequest
{
	SIRAnimationStateSnapshot state;
	SIRAnimationTick targetTick;
	uint32_t nMaximumLayers;
	uint32_t nMaximumEvents;
};

struct SIRAnimationClipSampleRequest
{
	SIRAnimationAssetRef clip;
	uint64_t nSampleTick;
	SIRAnimationBoneSelection requiredBones;
	uint32_t nInterpolationMode;
};

struct SIRAnimationMutablePose
{
	SIRAnimationTransform *pLocalTransforms;
	uint32_t nTransformCapacity;
	uint32_t nTransformCount;
};

struct SIRAnimationRetargetRequest
{
	SIRAnimationAssetRef sourceRig;
	SIRAnimationAssetRef targetRig;
	SIRAnimationTick tick;
	SIRAnimationBoneSelection requiredBones;
	uint32_t nProfileId;
};

struct SIRAnimationPoseEvaluation
{
	SIRAnimationInstance instance;
	SIRAnimationAssetRef rig;
	SIRAnimationTick tick;
	SIRAnimationBoneSelection requiredBones;
	uint32_t nVisualLod;
	uint32_t nMaximumScratchBytes;
};

struct SIRAnimationPoseHandle
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

struct SIRAnimationPoseLease
{
	SIRAnimationPoseHandle pose;
	uint64_t nReaderEpoch;
	uint32_t nLeaseGeneration;
	uint32_t nReserved;
};

// Only a completed, single-writer pose may be published. The publisher copies
// into its owned bounded pose slots before returning success.
struct SIRAnimationPosePublication
{
	SIRAnimationInstance instance;
	SIRAnimationAssetRef rig;
	SIRAnimationTick tick;
	const SIRAnimationTransform *pModelTransforms;
	uint32_t nTransformCount;
	uint32_t nMaskRevision;
	SIRAnimationBounds conservativeBounds;
};

// Immutable and valid only until releasePose of this exact lease; all render
// passes and physics/attachment readers must retain the same coherent version.
struct SIRAnimationPoseView
{
	SIRAnimationPoseLease lease;
	SIRAnimationInstance instance;
	SIRAnimationAssetRef rig;
	SIRAnimationTick tick;
	const SIRAnimationTransform *pModelTransforms;
	uint32_t nTransformCount;
	uint32_t nMaskRevision;
	SIRAnimationBounds conservativeBounds;
};

struct SIRAnimationEventBatch
{
	SIRAnimationInstance instance;
	SIRAnimationTick tick;
	const SIRAnimationEvent *pEvents;
	uint32_t nEventCount;
	uint64_t nExpectedCursor;
	uint64_t nNextCursor;
	SIRAnimationTransform rootMotionDelta;
};

struct SIRAnimationCostHint
{
	SIRAnimationInstance instance;
	SIRAnimationTick tick;
	uint64_t nDeadlineTick;
	uint32_t nRequiredBoneCount;
	uint32_t nVisibleBoneCount;
	uint32_t nEstimatedCpuMicroseconds;
	uint32_t nEstimatedGpuMicroseconds;
	uint64_t nEstimatedScratchBytes;
	float fProjectedVisualError;
};

struct SIRAnimationBudgetGrant
{
	uint32_t nAdmittedCpuMicroseconds;
	uint32_t nAdmittedGpuMicroseconds;
	uint64_t nAdmittedScratchBytes;
	uint32_t nMaximumVisualLod;
	uint32_t nMinimumGameplayUpdateHz;
};

struct SIRAnimationQualityDecision
{
	SIRAnimationDeformationMode eDeformation;
	uint32_t nVisualLod;
	uint32_t nVisualUpdateIntervalTicks;
	uint32_t nPoseSharingClass;
	uint8_t bInterpolateVisualPose;
	uint8_t nReserved[3];
};

struct SIRAnimationSkinRequest
{
	SIRAnimationPoseHandle pose;
	SIRAnimationAssetRef rig;
	SIRResourceKey keyBindMesh;
	uint64_t nBindMeshRevision;
	SIRAnimationTick tick;
	SIRAnimationDeformationMode eMode;
	uint32_t nMeshLod;
	uint32_t nDeviceGeneration;
};

struct SIRAnimationSkinTicket
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint32_t nDeviceGeneration;
	uint32_t nReserved;
};

struct SIRAnimationAuthorityRequest
{
	SIRAnimationInstance instance;
	SIRAnimationTick effectiveTick;
	SIRAnimationBoneSelection bones;
	SIRAnimationAuthority eNewOwner;
	uint64_t nExpectedAuthorityGeneration;
};

// Physics-owned asynchronous safe-point transaction. A nonterminal ticket
// cannot be interpreted as exclusive bone ownership.
struct SIRAnimationAuthorityTicket
{
	uint32_t nSlot;
	uint32_t nGeneration;
	uint32_t nWorldGeneration;
	uint32_t nReserved;
};

struct SIRAnimationAuthorityAck
{
	SIRAnimationTick effectiveTick;
	SIRAnimationAuthority eOwner;
	uint64_t nAuthorityGeneration;
};

// Physics provider owns the source and retains its own snapshot lease until
// animation finishes ingesting the completed fixed-tick transforms.
struct SIRAnimationPhysicsPoseView
{
	const uint32_t *pBoneIndices;
	const SIRAnimationTransform *pModelTransforms;
	uint32_t nBoneCount;
	uint64_t nPhysicsRevision;
	uint64_t nProviderLease;
	uint32_t nProviderLeaseGeneration;
	uint32_t nReserved;
	SIRAnimationAuthorityAck authority;
};

struct SIRAnimationResidencyChange
{
	SIRAnimationInstance instance;
	SIRAnimationResidency eWorldResidency;
	SIRAnimationTick tick;
	uint32_t nWorldGeneration;
};

struct SIRAnimationStats
{
	uint64_t nEvaluatedPoses;
	uint64_t nSharedPoses;
	uint64_t nRejectedStaleTasks;
	uint64_t nPublishedEvents;
	uint64_t nCpuScratchHighWaterBytes;
	uint64_t nSkinningDerivedBytes;
};

static_assert( sizeof( SIRAnimationContractVersion ) == 12, "Animation contract version ABI layout" );
static_assert( sizeof( SIRResourceKey ) == 16, "Animation asset keys use canonical GRDG layout" );
static_assert( sizeof( SIRAnimationAssetRef ) == 32, "Animation assets carry a canonical 16-byte GRDG key and revision" );
static_assert( sizeof( SIRAnimationPoseHandle ) == 8, "Pose handles are generation tagged" );

#endif // __SIR_ANIMATION_TYPES_H__
