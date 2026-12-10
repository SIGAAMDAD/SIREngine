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

#ifndef __SIR_TERRAIN_3D_CUTOUT_READER_H__
#define __SIR_TERRAIN_3D_CUTOUT_READER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Copyright 2026 Terrain3D contributors.

#include "rendering/rd/vt/cutout/terrain_3d_cutout_contract.h"
#include <stddef.h>
#include <stdint.h>
#include <vector>

// Validated borrowed immutable region. Caller keeps sidecar bytes alive while
// this view and a publication using its pointers exist.
class Terrain3DCutoutRegionView
{
	const uint8_t *m_pPayload = nullptr;
	SIRStCutoutEntry m_entries[T3D_ST_CUTOUT_PAGES_PER_REGION] = {};
	uint32_t m_nGeneration = 0u;
	uint32_t m_nRegionIndex = T3D_ST_CUTOUT_INVALID;
	uint32_t m_nPinnedWords = 0u;

public:
	bool open( const uint8_t *pData, size_t nBytes, uint32_t nRegion, uint32_t nGeneration, uint64_t nSourceSignature, uint64_t nRecipeSignature );
	bool sample( uint32_t nX, uint32_t nY, uint32_t nGeneration, uint8_t& rValue ) const;

	bool valid( void ) const
	{
		return m_pPayload != nullptr;
	}

	uint32_t getPinnedWordCount( void ) const
	{
		return m_nPinnedWords;
	}

	uint32_t getRootIndex( void ) const
	{
		return m_nRegionIndex * T3D_ST_CUTOUT_PAGES_PER_REGION;
	}

	const SIRStCutoutEntry& getEntry( uint32_t nPage ) const
	{
		return m_entries[nPage];
	}

	// Cold upload preparation: offsets relocated into a *single* shared pinned
	// bitplane buffer, with no second page residency owner. ST05 binds the SSBO.
	bool appendGpuPayload( std::vector<uint32_t>& rWords, SIRStCutoutEntry *pFourEntries, uint32_t nMaximumWords ) const;
};

#endif // __SIR_TERRAIN_3D_CUTOUT_READER_H__
