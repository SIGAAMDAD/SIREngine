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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_EDITOR_SOURCE_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_EDITOR_SOURCE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Editor-only, non-authoritative V1 composed candidate bake from real terrain data.

#include "Terrain3DTypes.h"
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <stdint.h>

class Terrain3DData;
class Terrain3DAssets;
class Terrain3DMaterial;
class Terrain3DTerrainMegaVT;
class Terrain3DComposedSurfaceEditJournal;

struct SIRCompSurfEditorCandidateResult
{
	bool m_bSaved = false;
	uint32_t m_nPages = 0u;
	uint32_t m_nDecodedTiles = 0u;
	uint32_t m_nReusedPages = 0u;
	// SIRReference-preview metadata, never accepted as canonical seam parity.
	uint32_t m_nBoundaryClampedPages = 0u;
	uint64_t m_nWrittenBytes = 0u;
	uint64_t m_nSourceFingerprint = 0u;
	godot::String m_error;
	godot::String m_path;
};

// Produces .t3sc.candidate, which is NEVER used for live GPU residency.
// Explicit editor bake only; all buffers and Godot source samples are cold-owned.
bool t3d_comp_surf_cook_editor_candidate_cold(
	const godot::PackedByteArray& rSourcePack,
	Terrain3DData& rData,
	const godot::Ref<Terrain3DAssets>& rAssets,
	const godot::Ref<Terrain3DMaterial>& rMaterial,
	const Terrain3DTerrainMegaVT& rMegaVT,
	const Terrain3DComposedSurfaceEditJournal& rEdits,
	const godot::String& rDataDirectory,
	SIRCompSurfEditorCandidateResult& rResult
);

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_EDITOR_SOURCE_H__
