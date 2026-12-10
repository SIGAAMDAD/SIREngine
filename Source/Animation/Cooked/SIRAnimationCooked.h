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

#ifndef __SIR_ANIMATION_COOKED_H__
#define __SIR_ANIMATION_COOKED_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Animation/Contracts/SIRAnimationTypes.h>

// Encoded assets are little-endian, offset-based and strictly versioned.
// All byte spans are caller-owned. No process pointers or native handles are serialized.
static constexpr uint32_t SIR_ANIM_COOK_MAGIC = 0x4d494e41U;
static constexpr uint16_t SIR_ANIM_COOK_VERSION = 1;
static constexpr uint32_t SIR_ANIM_COOK_MAX_BONES = 4096;
static constexpr uint32_t SIR_ANIM_COOK_MAX_TRACKS = 4096;
static constexpr uint32_t SIR_ANIM_COOK_MAX_SAMPLES = 65536;
static constexpr uint32_t SIR_ANIM_COOK_MAX_METADATA = 65536;

enum class SIRAnimationCookResult : uint8_t
{
	AnimCookOk = 0,
	AnimCookInvalid,
	AnimCookVersionError,
	AnimCookLimit,
	AnimCookCapacity,
	AnimCookCorrupt,
	AnimCookMissing,
	AnimCookUnsupported
};

enum class SIRAnimationCookKind : uint8_t
{
	AnimCookSkeleton = 1,
	AnimCookClip = 2
};

enum class SIRAnimationTrackEncoding : uint8_t
{
	AnimTrackConstant = 0,
	AnimTrackQuant16 = 1,
	AnimTrackRaw32 = 2
};

struct SIRAnimationCookSpan
{
	const uint8_t *pBytes;
	uint64_t nBytes;
};

struct SIRAnimationCookOutput
{
	uint8_t *pBytes;
	uint64_t nCapacity;
	uint64_t nWritten;
};

struct SIRAnimationCookBone
{
	int32_t iParent;
	SIRAnimationTransform localBind;
	SIRAnimationTransform inverseBind;
	float fConservativeRadius;
	uint32_t nStableId;
};

struct SIRAnimationCookLodMapping
{
	uint32_t nLodLevel;
	uint32_t nSourceBoneIndex;
};

struct SIRAnimationCookSkeletonInput
{
	const SIRAnimationCookBone *pBones;
	uint32_t nBoneCount;
	const SIRAnimationCookLodMapping *pLodMappings;
	uint32_t nLodMappingCount;
	const uint32_t *pInfluenceBoneIndices;
	uint32_t nInfluenceCount;
	const SIRResourceKey *pDependencies;
	uint32_t nDependencyCount;
	uint64_t nRevision;
};

struct SIRAnimationCookKey
{
	uint32_t nTime;
	float fComponents[10]; // translation xyz, rotation xyzw, scale xyz
};

struct SIRAnimationCookTrack
{
	uint32_t nBoneIndex;
	const SIRAnimationCookKey *pKeys;
	uint32_t nKeyCount;
	uint8_t bCoarse;
	uint8_t nExecutionMask; // 0 selects CPU+GPU; 1 CPU, 2 GPU, 3 both
	uint8_t nReserved[2];
};

struct SIRAnimationCookEvent
{
	uint32_t nTime;
	uint32_t nEventId;
	uint32_t nPayloadId;
};

struct SIRAnimationCookCurve
{
	uint32_t nCurveId;
	uint32_t nTrackIndex;
};

struct SIRAnimationCookMorph
{
	uint32_t nMorphId;
	uint32_t nTrackIndex;
};

struct SIRAnimationCookClipInput
{
	const SIRAnimationCookTrack *pTracks;
	uint32_t nTrackCount;
	const SIRAnimationCookEvent *pEvents;
	uint32_t nEventCount;
	const SIRAnimationCookCurve *pCurves;
	uint32_t nCurveCount;
	const SIRAnimationCookMorph *pMorphs;
	uint32_t nMorphCount;
	const SIRResourceKey *pDependencies;
	uint32_t nDependencyCount;
	uint32_t nDuration;
	float fMaximumQuantError;
	float fBoneRadius;
	uint32_t nRootBoneIndex;
	uint64_t nRevision;
};

struct SIRAnimationCookTrackOutput
{
	SIRAnimationCookKey *pKeys;
	uint32_t nCapacity;
	uint32_t nWritten;
	bool bUsedCoarse;
	uint8_t nExecutionMask;
};

struct SIRAnimationCookAssetInfo
{
	uint64_t nRevision;
	uint64_t nTotalBytes;
	uint32_t nItemCount;
	uint32_t nLodCount;
	uint32_t nInfluenceCount;
	uint32_t nEventCount;
	uint32_t nCurveCount;
	uint32_t nMorphCount;
	uint32_t nDependencyCount;
	uint32_t nDuration;
	uint32_t nRootBoneIndex;
	SIRAnimationBounds bounds;
	SIRAnimationCookKind eKind;
};

class SIRAnimationCooked
{
public:
	SIRAnimationCooked( void ) noexcept = delete;

	static SIRAnimationCookResult inspect( SIRAnimationCookSpan source, SIRAnimationCookAssetInfo *pInfo ) noexcept;
	static SIRAnimationCookResult readBone( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookBone *pBone ) noexcept;
	static SIRAnimationCookResult readLodMapping( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookLodMapping *pMapping ) noexcept;
	static SIRAnimationCookResult readInfluence( SIRAnimationCookSpan source, uint32_t nIndex, uint32_t *pBoneIndex ) noexcept;
	static SIRAnimationCookResult readDependency( SIRAnimationCookSpan source, uint32_t nIndex, SIRResourceKey *pKey ) noexcept;
	static SIRAnimationCookResult readTrack(
		SIRAnimationCookSpan source,
		uint32_t nBoneIndex,
		bool bPreferFine,
		SIRAnimationCookTrackOutput *pOutput
	) noexcept;
	static SIRAnimationCookResult getTrackCount( SIRAnimationCookSpan source, uint32_t nBoneIndex, bool bPreferFine, uint32_t *pCount ) noexcept;
	static SIRAnimationCookResult readEvent( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookEvent *pEvent ) noexcept;
	static SIRAnimationCookResult readCurve( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookCurve *pCurve ) noexcept;
	static SIRAnimationCookResult readMorph( SIRAnimationCookSpan source, uint32_t nIndex, SIRAnimationCookMorph *pMorph ) noexcept;

protected:
private:
};

#endif // __SIR_ANIMATION_COOKED_H__
