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

#ifndef __SIR_TERRAIN_3D_VT_VISIBILITY_BAKER_H__
#define __SIR_TERRAIN_3D_VT_VISIBILITY_BAKER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "authoring/vt/visibility/terrain_3d_vt_visibility_types.h"
#include <stdint.h>
#include <vector>

// T02: a cold-only local RenderingDevice raster bake. This output is per-probe
// *raw* visibility; T03 owns aggregation and publication into T3VD v1.
#define T3D_VT_VISIBILITY_MAX_MATERIALS 1024u
#define T3D_VT_VISIBILITY_MAX_PROBES 256u
#define T3D_VT_VISIBILITY_MAX_TRIANGLES_PER_PROBE 65536u

struct SIRVTVisibilityProbeResult
{
	int32_t m_nCellX = 0, m_nCellZ = 0;
	uint32_t m_nSourceRevision = 0u;
	uint32_t m_nMaterialCount = 0u;
	uint32_t m_nNominalTextureSize = 0u;
	uint32_t m_nNominalRenderSize = 0u;
	uint32_t m_nOpaqueTriangles = 0u;
	uint32_t m_nUncapturedTriangles = 0u;
	// material-major, 8 yaw bins, 16 mip bins (uint32 visible samples).
	std::vector<uint32_t> m_counts;
	bool m_bPartial = true;
	bool m_bHasVisibleSamples = false;
};

struct SIRVTVisibilityBakeStats
{
	uint64_t m_nGpuVisibleSamples = 0u;
	uint32_t m_nCapturedProbes = 0u;
	uint32_t m_nUncapturedTriangles = 0u;
	uint32_t m_nGpuPasses = 0u;
	uint32_t m_nOverflowedCounters = 0u;
	uint32_t m_nReadbackBytes = 0u;
};

class Terrain3DVTVisibilityBaker
{
public:
	// Cold authoring helper: pick a deterministic center/quarter-cell sample
	// where an opaque near-horizontal authored triangle supplies a valid ground
	// height. Returns false and no probes if the footprint is unrepresented.
	static bool selectCellProbes(
		const SIRVTVisibilityStaticVertex *pVertices,
		uint32_t nVertexCount,
		const SIRVTVisibilityStaticTriangle *pTriangles,
		uint32_t nFirstTriangle,
		uint32_t nTriangleCount,
		int32_t nCellX,
		int32_t nCellZ,
		uint32_t nSourceRevision,
		uint32_t nNominalRenderSize,
		std::vector<SIRVTVisibilityProbeInput>& rProbes
	);

	// Synchronous *offline* bake. Requires a Vulkan-capable local RD; returns
	// false without publishing partial results on any GPU/resource failure.
	// Caller supplies immutable scene buffers with lifetimes covering the call.
	bool bake(
		const SIRVTVisibilityStaticSceneView& rScene,
		const SIRVTDemandVisibilityCookConfig& rConfig,
		std::vector<SIRVTVisibilityProbeResult>& rResults,
		SIRVTVisibilityBakeStats& rStats
	) const;
};

#endif // __SIR_TERRAIN_3D_VT_VISIBILITY_BAKER_H__
