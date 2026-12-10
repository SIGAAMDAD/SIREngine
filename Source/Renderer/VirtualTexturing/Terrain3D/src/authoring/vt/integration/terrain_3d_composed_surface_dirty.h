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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_DIRTY_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_DIRTY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// CS03 incremental planner follows MegaVT's existing dirty-bound expansion,
// mip0 closure and generation authority; no parallel scan or painter hook.

#include "rendering/rd/vt/runtime/terrain_3d_terrain_megavt.h"
#include "authoring/vt/build/terrain_3d_composed_surface_cooker.h"

struct SIRComposedSurfaceDirtyRegion
{
	uint32_t m_nRegionIndex;
	uint32_t m_nSourceGeneration;
	uint32_t m_nDirtyMip0Mask;
	uint32_t m_nDirtyClosure;
	uint64_t m_nSourceFingerprint;
};

inline bool t3d_comp_surf_capture_dirty_region_cold(
	const Terrain3DTerrainMegaVT& megavt,
	const uint32_t nRegionIndex,
	const uint64_t nSourceFingerprint,
	SIRComposedSurfaceDirtyRegion& out
)
{
	const t3dTerrainMegaVTRegion_t *region = megavt.getRegion( nRegionIndex );
	uint32_t generation = 0u, mask = 0u;
	if ( !region || !nSourceFingerprint || !megavt.getPersistentEditorState( nRegionIndex, generation, mask ) || mask == 0u )
		return false;
	const uint32_t closure =
		Terrain3DTerrainMegaVT::computeDirtyPageClosure( region->m_nMip0WidthPages, region->m_nMip0HeightPages, region->m_nMipCount, mask );
	if ( !closure )
		return false;
	out = { nRegionIndex, generation, mask, closure, nSourceFingerprint };
	return true;
}

inline bool t3d_comp_surf_dirty_region_still_current(
	const Terrain3DTerrainMegaVT& megavt,
	const SIRComposedSurfaceDirtyRegion& ticket,
	const uint64_t nCurrentSourceFingerprint
)
{
	uint32_t generation = 0u, mask = 0u;
	return nCurrentSourceFingerprint == ticket.m_nSourceFingerprint && megavt.getPersistentEditorState( ticket.m_nRegionIndex, generation, mask ) &&
		   generation == ticket.m_nSourceGeneration && mask == ticket.m_nDirtyMip0Mask;
}

// CS07 will wire this independent sidecar capture to editor publication. No
// second call to claimIncrementalCookHot(): that claim belongs to MegaVT.

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_DIRTY_H__
