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

#ifndef __SIR_VISIBILITY_FOUNDATION_H__
#define __SIR_VISIBILITY_FOUNDATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/SIRGraphicsTypes.h>

// The reference implementation is reverse-Z and conservative. GPU pipelines
// consume these same contracts; FrameGraph owns scheduling in a later phase.
enum class SIRVisibilityMode : uint8_t {
	VisibilityDisabled = 0,
	VisibilityHizTemporal = 1,
	VisibilityHizTwoPhase = 2,
	VisibilityHierarchical = 3,
	VisibilityAuto = 4
};

enum class SIRVisibilityDepthConvention : uint8_t {
	VisibilityReverseZ = 0,
	VisibilityForwardZ = 1
};

struct SIRVisibilityMethodDesc
{
	SIRVisibilityMode eMode;
	SIRVisibilityDepthConvention eDepthConvention;
	SIRGraphicsFormat eDepthFormat;
	uint32_t nMaximumCandidates;
	uint32_t nMaximumDraws;
};
struct SIRVisibilityView
{
	uint64_t nViewId;
	uint64_t nFrameIndex;
	uint64_t nProjectionRevision;
	uint64_t nWorldOriginRevision;
	uint64_t nDepthProducerRevision;
	uint64_t nSceneResetRevision;
	uint32_t nDeviceGeneration;
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nSampleCount;
	SIRGraphicsFormat eDepthFormat;
	SIRVisibilityDepthConvention eDepthConvention;
	bool bCameraCut;
};
struct SIRHiZMip
{
	uint64_t nOffset;
	uint32_t nWidth;
	uint32_t nHeight;
};
struct SIRHiZLayout
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nMipCount;
	uint64_t nTexelCount;
	SIRHiZMip szMips[32];
};
struct SIRHiZSource
{
	const float *pDepth;
	uint64_t nTexelCapacity;
	uint32_t nRowStride;
};
struct SIRHiZTest
{
	uint32_t nMinX;
	uint32_t nMinY;
	uint32_t nMaxX;
	uint32_t nMaxY;
	float fNearestDepth;
	float fBias;
	bool bOccluded;
	uint32_t nSelectedMip;
};
struct SIRVisibilityCandidate
{
	uint32_t nInstanceId;
	SIRHiZTest bounds;
	bool bForceVisible;
};
struct SIRVisibilityCullDesc
{
	const SIRHiZLayout *pLayout;
	const float *pPyramid;
	uint64_t nPyramidTexels;
	const SIRVisibilityCandidate *pCandidates;
	uint32_t nCandidateCount;
	bool bHistoryValid;
};
struct SIRVisibilityOutput
{
	uint32_t *pVisibleIds;
	uint32_t nVisibleCapacity;
	uint32_t nVisibleCount;
	uint32_t *pRejectedIds;
	uint32_t nRejectedCapacity;
	uint32_t nRejectedCount;
};
// Requires COMPUTE | SHADER_STORAGE | INDIRECT_DRAW for GPU modes.
// AUTO is resolved to an explicit mode before validation and execution.
SIRGraphicsResult sirVisibilityValidateMethod( const SIRVisibilityMethodDesc& method,
                                                 const sirGraphicsCapabilities_t& capabilities ) noexcept;
bool sirVisibilityCanReuseHistory( const SIRVisibilityView& previous, const SIRVisibilityView& current ) noexcept;

// Contiguous mip storage, including mip 0. The caller owns all memory.
SIRGraphicsResult sirHiZCalculateLayout( uint32_t nWidth, uint32_t nHeight, SIRHiZLayout *pLayout ) noexcept;
SIRGraphicsResult sirHiZBuildReference( const SIRHiZLayout& layout, const SIRHiZSource& source, float *pOutput,
                                          uint64_t nOutputTexels ) noexcept;

// Rectangle uses half-open mip-0 pixel bounds. Any out-of-view rectangle
// fails open. A result is occluded only when every covered pyramid texel
// conclusively hides the candidate. This is a CPU correctness oracle.
SIRGraphicsResult sirHiZTestRectangle( const SIRHiZLayout& layout, const float *pPyramid, uint64_t nPyramidTexels,
                                         SIRHiZTest *pTest ) noexcept;

// CPU reference for a complete culling/compaction cycle. Validates and counts
// before publishing results; does not allocate or partially update the output.
SIRGraphicsResult sirVisibilityCullReference( const SIRVisibilityCullDesc& desc, SIRVisibilityOutput *pOutput ) noexcept;

// HIZ-00 v1: fixed-width modes, mip/index layout and shared CPU/GPU ABI.
// SIRDevice residency, synchronization and serialized resource identity are
// represented by later system contracts, not hidden in these reference PODs.
static_assert( sizeof( SIRVisibilityMode ) == 1, "visibility mode must be 8-bit" );
static_assert( sizeof( SIRVisibilityDepthConvention ) == 1, "visibility depth convention must be 8-bit" );
static_assert( sizeof( SIRVisibilityMethodDesc ) == 16, "visibility method ABI changed" );
static_assert( sizeof( SIRHiZMip ) == 16, "Hi-Z mip ABI changed" );
static_assert( offsetof( SIRHiZMip, nOffset ) == 0, "Hi-Z mip offset ABI changed" );
static_assert( offsetof( SIRHiZMip, nWidth ) == 8, "Hi-Z mip width ABI changed" );
static_assert( sizeof( SIRHiZLayout ) == 536, "Hi-Z layout ABI changed" );
static_assert( offsetof( SIRHiZLayout, szMips ) == 24, "Hi-Z mip array ABI changed" );
static_assert( sizeof( SIRHiZTest ) == 32, "Hi-Z rectangle query ABI changed" );
static_assert( offsetof( SIRHiZTest, nSelectedMip ) == 28, "Hi-Z mip selection ABI changed" );
#if UINTPTR_MAX == UINT64_MAX
static_assert( sizeof( SIRVisibilityView ) == 72, "64-bit visibility view ABI changed" );
static_assert( sizeof( SIRVisibilityCandidate ) == 40, "64-bit visibility candidate ABI changed" );
static_assert( sizeof( SIRVisibilityCullDesc ) == 40, "64-bit visibility cull ABI changed" );
static_assert( sizeof( SIRVisibilityOutput ) == 32, "64-bit visibility output ABI changed" );
#endif

#endif // __SIR_VISIBILITY_FOUNDATION_H__
