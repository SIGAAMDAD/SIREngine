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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_RESIDENT_BRIDGE_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_RESIDENT_BRIDGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// CS09: match editor dirtied composed pages to old resident .t3sc records.

#include "authoring/vt/build/terrain_3d_composed_surface_cooker.h"
#include "rendering/rd/vt/runtime/terrain_3d_composed_surface_cache.h"

// Called by the editor/render owner before committing changed sidecar pages.
// Cancels non-submitted reads, and yields explicit GPU retirement jobs for
// residents. Uploading and already-retiring pages defer the entire operation.
// The caller must run the GPU owner retirement protocol before slot reuse.
// Caller supplies fixed retirement storage; no allocation occurs here.
bool t3d_comp_surf_begin_dirty_page_retirements_hot(
	Terrain3DComposedSurfaceCache& rCache,
	const t3dComposedSurfaceCookPage_t *pNewPages,
	const uint8_t *pDirtyFlags,
	uint32_t nPages,
	SIRComposedSurfaceJob *pRetirements,
	uint32_t nRetirementCapacity,
	uint32_t& rRetirementCount
);

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_RESIDENT_BRIDGE_H__
