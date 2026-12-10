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

#ifndef __SIR_TERRAIN_3D_RENDER_AUTHORING_COMPANION_H__
#define __SIR_TERRAIN_3D_RENDER_AUTHORING_COMPANION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Editor-only owner for long-lived terrain VT cooking and export state.

#include "authoring/vt/build/terrain_3d_incremental_megavt_cooker.h"
#include "authoring/vt/integration/terrain_3d_composed_surface_editor_source.h"

class Terrain3DRenderAuthoringCompanion
{
public:
	Terrain3DIncrementalMegaVTCooker m_cooker;
	uint64_t m_nForceRebakeRequestSerial = 0u;
	uint64_t m_nForceRebakeActiveSerial = 0u;
	uint64_t m_nForceRebakeCompletionSerial = 0u;
	bool m_bForceRebakeQueued = false;
	bool m_bForceRebakeAll = true;
	bool m_bForceRebakeActive = false;
	bool m_bForceMaterialsStaged = false;
	String m_forceRebakeState = "idle";
	String m_forceRebakeError;
	String m_forceRebakeOutput;
	uint32_t m_nForceRegionCount = 0u;
	uint32_t m_nForceShippingGeneration = 0u;
	// Explicit VT bake follow-up: candidate-only static composed material cook.
	// No RD allocations; it cannot change the active raster material source.
	// Only a successful CS14 canonical parity transaction may populate this
	// fragment. It is composited into V1 with the regular source/region packs.
	PackedByteArray m_approvedComposedV1Fragment;
	uint64_t m_nApprovedComposedFingerprint = 0u;
	uint64_t m_nApprovedComposedSourceGeneration = 0u;
	uint64_t m_nApprovedComposedTopologyGeneration = 0u;
	uint64_t m_nApprovedComposedEditStamp = 0u;
	String m_approvedComposedStatus = "none";
	PackedByteArray m_composedCandidateSourcePack;
	SIRCompSurfEditorCandidateResult m_composedCandidate;
	bool m_bComposedCandidatePending = false;
	String m_composedCandidateState = "idle";
	uint64_t m_nComposedCandidateRequestSerial = 0u;
	uint64_t m_nComposedCandidateCompletionSerial = 0u;
	uint64_t m_nComposedCandidateEditStamp = 0u;
};

#endif // __SIR_TERRAIN_3D_RENDER_AUTHORING_COMPANION_H__
