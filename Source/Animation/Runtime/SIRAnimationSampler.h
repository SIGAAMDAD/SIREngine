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

#ifndef __SIR_ANIMATION_SAMPLER_H__
#define __SIR_ANIMATION_SAMPLER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Animation/Cooked/SIRAnimationCooked.h>

enum class SIRAnimationPlaybackMode : uint8_t
{
	AnimationPlayClamp = 0,
	AnimationPlayLoop = 1,
	AnimationPlayPingpong = 2
};

enum class SIRAnimationInterpolation : uint8_t
{
	AnimationInterpolationStep = 0,
	AnimationInterpolationLinear = 1
};

struct SIRAnimationSampleOptions
{
	int64_t iTick;
	int64_t iStartTick;
	uint32_t nBoneCount;
	SIRAnimationPlaybackMode ePlayback;
	SIRAnimationInterpolation eInterpolation;
	bool bReverse;
	bool bPreferFine;
	const SIRAnimationTransform *pDefaultTransforms;
};

struct SIRAnimationSampleScratch
{
	SIRAnimationCookKey *pKeys;
	uint32_t nKeyCapacity;
	uint32_t *pCursorByBone;
	uint32_t nCursorCapacity;
	uint64_t nLastSampleTime;
	bool bCursorValid;
};

struct SIRAnimationBlendOptions
{
	const SIRAnimationTransform *pSource;
	float fWeight;
	const uint8_t *pMask;
	uint32_t nBoneCount;
	bool bAdditive;
};

struct SIRAnimationHierarchyOptions
{
	const int32_t *pParents;
	const SIRAnimationTransform *pLocal;
	SIRAnimationTransform *pModel;
	uint32_t nBoneCount;
};

class SIRAnimationSampler
{
public:
	SIRAnimationSampler( void ) noexcept = delete;

	static SIRAnimationCookResult sample(
		SIRAnimationCookSpan clip,
		const SIRAnimationSampleOptions& options,
		SIRAnimationSampleScratch *pScratch,
		SIRAnimationMutablePose *pPose
	) noexcept;
	static SIRAnimationCookResult sampleBone(
		SIRAnimationCookSpan clip,
		uint32_t nBoneIndex,
		uint32_t nTime,
		SIRAnimationSampleScratch *pScratch,
		SIRAnimationTransform *pTransform
	) noexcept;
	static SIRAnimationCookResult blend( SIRAnimationMutablePose *pDestination, const SIRAnimationBlendOptions& options ) noexcept;
	static SIRAnimationCookResult evaluateHierarchy( const SIRAnimationHierarchyOptions& options ) noexcept;
	static uint32_t normalizeTick( int64_t iTick, int64_t iStartTick, uint32_t nDuration, SIRAnimationPlaybackMode ePlayback ) noexcept;

protected:
private:
};

#endif // __SIR_ANIMATION_SAMPLER_H__
