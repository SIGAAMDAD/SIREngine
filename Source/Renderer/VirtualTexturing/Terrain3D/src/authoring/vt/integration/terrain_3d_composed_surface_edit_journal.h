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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_EDIT_JOURNAL_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_EDIT_JOURNAL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// CS07: editor-owner only composed-surface invalidation; no render-thread RID access.

#include <math.h>
#include <stdint.h>

#define T3D_COMP_SURF_EDITOR_REGION_COUNT 1024u
#define T3D_COMP_SURF_EDITOR_REGION_SIZE 128.0f
#define T3D_COMP_SURF_EDITOR_CONTROL_HALO_TEXELS 2.0f
#define T3D_COMP_SURF_EDITOR_GUTTER_TEXELS 4.0f

struct SIRComposedSurfaceEditBounds
{
	float m_fMinX, m_fMinZ, m_fMaxX, m_fMaxZ;
};

struct SIRComposedSurfaceEditRegion
{
	uint32_t m_nIndex = 0u;
	int32_t m_nRegionX = 0, m_nRegionZ = 0;
	uint16_t m_nWidth = 0u, m_nHeight = 0u, m_nMips = 0u;
	bool m_bPresent = false;
};

struct SIRComposedSurfaceEditRecord
{
	uint64_t m_nRevision = 0u;
	uint64_t m_nClaimRevision = 0u;
	uint64_t m_nSourceFingerprint = 0u;
	uint64_t m_nTopologyGeneration = 0u;
	uint32_t m_nDirtyMip0Mask = 0u;
	uint32_t m_nDirtyClosure = 0u;
	bool m_bInFlight = false;
};

struct SIRComposedSurfaceEditTicket
{
	uint64_t m_nRevision = 0u;
	uint64_t m_nSourceFingerprint = 0u;
	uint64_t m_nTopologyGeneration = 0u;
	uint32_t m_nRegionIndex = 0u;
	uint32_t m_nDirtyMip0Mask = 0u;
	uint32_t m_nDirtyClosure = 0u;
};

struct SIRComposedSurfaceEditStats
{
	uint64_t m_nEditEvents = 0u;
	uint64_t m_nSourceInvalidations = 0u;
	uint64_t m_nStaleCompletions = 0u;
	uint64_t m_nAcceptedCompletions = 0u;
	uint64_t m_nRemovedRegions = 0u;
	uint32_t m_nDirtyRegions = 0u;
};

// No heap allocations, no timer, no second MegaVT cook claim. This state
// must not clear merely because the independent source MegaVT job completed.
class Terrain3DComposedSurfaceEditJournal
{
public:
	void resetCold();
	bool dirtyRegionCold(
		const SIRComposedSurfaceEditRegion& region,
		const SIRComposedSurfaceEditBounds& bounds,
		uint32_t nTexelsPerMeter,
		uint64_t nFingerprint,
		uint64_t nTopologyGeneration
	);
	bool invalidateRegionCold( const SIRComposedSurfaceEditRegion& region, uint64_t nFingerprint, uint64_t nTopologyGeneration );
	bool forgetRegionCold( uint32_t nIndex, uint64_t nTopologyGeneration );
	bool claimCold( uint32_t nIndex, SIRComposedSurfaceEditTicket& rTicket );
	bool completionCurrentCold( const SIRComposedSurfaceEditTicket& ticket, uint64_t nFingerprint, uint64_t nTopologyGeneration ) const;
	bool acceptCold( const SIRComposedSurfaceEditTicket& ticket, uint64_t nFingerprint, uint64_t nTopologyGeneration );
	void cancelCold( const SIRComposedSurfaceEditTicket& ticket );
	const SIRComposedSurfaceEditRecord *regionCold( uint32_t nIndex ) const;

	const SIRComposedSurfaceEditStats& statsCold() const
	{
		return m_stats;
	}

private:
	static uint32_t closure( uint32_t nWidth, uint32_t nHeight, uint32_t nMips, uint32_t nMask );
	bool invalidateCold( const SIRComposedSurfaceEditRegion& region, uint32_t nMip0Mask, uint64_t nFingerprint, uint64_t nTopologyGeneration );
	SIRComposedSurfaceEditRecord m_records[T3D_COMP_SURF_EDITOR_REGION_COUNT]{};
	SIRComposedSurfaceEditStats m_stats{};
};

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_EDIT_JOURNAL_H__
