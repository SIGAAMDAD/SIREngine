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

#ifndef __SIR_TERRAIN_3D_CUTOUT_COOKER_H__
#define __SIR_TERRAIN_3D_CUTOUT_COOKER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Copyright 2026 Terrain3D contributors.

#include <stdint.h>
#include <vector>
#include <stddef.h>

struct SIRStCutoutCookInput
{
	// Exact R16 height is not needed for masks. Control carries RF bit-pattern
	// as uint32 little-endian, not numerically converted float values.
	const uint8_t *m_pControlLe = nullptr; // 128x128x4
	const uint8_t *m_pColorRgba8 = nullptr; // 128x128x4
	uint32_t m_nRegionIndex = 0u;
	uint32_t m_nGeneration = 0u;
	uint64_t m_nSourceSignature = 0u;
	uint64_t m_nRecipeSignature = 0u;
};

class Terrain3DCutoutCooker
{
public:
	// Serialize full header and exact payload in a private candidate. Writes
	// rOutput only on success, leaving last-good output available on failure.
	static bool cookRegionCold( const SIRStCutoutCookInput& rSource, std::vector<uint8_t>& rOutput );
};

#endif // __SIR_TERRAIN_3D_CUTOUT_COOKER_H__
