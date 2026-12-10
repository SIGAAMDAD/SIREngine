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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_CUTOVER_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_CUTOVER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// BR15: fail-closed, source-authoritative composed material cutover policy.
// Not a mutable GPU ABI. Evaluated at a cold publication boundary only.

#include <stdint.h>
#include "rendering/rd/vt/core/terrain_3d_composed_surface_contract.h"

struct SIRComposedSurfaceCutoverProof
{
	uint64_t m_nSourceFingerprint = 0u;
	uint64_t m_nControlsRevision = 0u;
	uint64_t m_nMaterialRevision = 0u;
	uint64_t m_nTopologyRevision = 0u;
	uint64_t m_nFilterIdentity = 0u;
	uint32_t m_nDeviceGeneration = 0u;
	bool m_bStaticMaterialParity = false;
	bool m_bDnrParity = false;
	bool m_bAlphaParity = false;
	bool m_bNoPendingEdits = false;
	// An authoring pipeline that bakes static decals must explicitly
	// prove decal-source revision and parity. Defaults preserve terrain-only pages.
	uint64_t m_nStaticDecalRevision = 0u;
	bool m_bStaticDecalsBaked = false;
	bool m_bStaticDecalParity = false;
};

inline bool t3d_comp_surf_cutover_proof_current(
	const SIRComposedSurfaceCutoverProof& rAccepted,
	const SIRComposedSurfaceCutoverProof& rCurrent,
	const uint64_t nSidecarSourceFingerprint,
	const uint32_t nDeviceGeneration
)
{
	// Decal-containing cache pages require a matching immutable decal revision
	// and a separately accepted result. A terrain-only page retains old rules.
	if ( rAccepted.m_bStaticDecalsBaked != rCurrent.m_bStaticDecalsBaked )
		return false;
	if ( rAccepted.m_bStaticDecalsBaked && ( !rAccepted.m_bStaticDecalParity || !rCurrent.m_bStaticDecalParity || !rAccepted.m_nStaticDecalRevision ||
											   rAccepted.m_nStaticDecalRevision != rCurrent.m_nStaticDecalRevision ) )
		return false;
	if ( !nSidecarSourceFingerprint || !nDeviceGeneration || rAccepted.m_nSourceFingerprint != nSidecarSourceFingerprint ||
		 rCurrent.m_nSourceFingerprint != nSidecarSourceFingerprint || !rCurrent.m_bStaticMaterialParity || !rCurrent.m_bDnrParity ||
		 !rCurrent.m_bAlphaParity || !rCurrent.m_bNoPendingEdits || !rCurrent.m_nControlsRevision || !rCurrent.m_nMaterialRevision ||
		 !rCurrent.m_nTopologyRevision || !rCurrent.m_nFilterIdentity || rAccepted.m_nDeviceGeneration != nDeviceGeneration ||
		 rCurrent.m_nDeviceGeneration != nDeviceGeneration )
		return false;
	return rAccepted.m_nControlsRevision == rCurrent.m_nControlsRevision && rAccepted.m_nMaterialRevision == rCurrent.m_nMaterialRevision &&
		   rAccepted.m_nTopologyRevision == rCurrent.m_nTopologyRevision && rAccepted.m_nFilterIdentity == rCurrent.m_nFilterIdentity &&
		   rAccepted.m_bStaticMaterialParity && rAccepted.m_bDnrParity && rAccepted.m_bAlphaParity && rAccepted.m_bNoPendingEdits;
}

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_CUTOVER_H__
