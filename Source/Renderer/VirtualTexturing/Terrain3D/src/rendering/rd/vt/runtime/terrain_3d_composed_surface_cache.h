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

#ifndef __SIR_TERRAIN_3D_COMPOSED_SURFACE_CACHE_H__
#define __SIR_TERRAIN_3D_COMPOSED_SURFACE_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// CS04: bounded CPU-only composed page requests; no RD objects or workers.

#include "rendering/rd/vt/core/terrain_3d_composed_surface_contract.h"
#include <stddef.h>

#define T3D_COMP_SURF_SLOT_FREE 0u
#define T3D_COMP_SURF_SLOT_READING 1u
#define T3D_COMP_SURF_SLOT_READY 2u
#define T3D_COMP_SURF_SLOT_UPLOADING 3u
#define T3D_COMP_SURF_SLOT_RESIDENT 4u
#define T3D_COMP_SURF_SLOT_RETIRING 5u

struct SIRComposedSurfaceSidecarView
{
	const uint8_t *m_pFile = nullptr;
	uint64_t m_nFileBytes = 0u;
	t3dComposedSurfaceFileHeader_t m_header{};
};

struct SIRComposedSurfaceRequest
{
	uint32_t m_nPageIndex = 0u;
	uint32_t m_nPriority = 0u;
};

struct SIRComposedSurfaceSlot
{
	uint64_t m_nToken = 0u;
	uint64_t m_nLastTouch = 0u;
	uint32_t m_nPageIndex = T3D_COMP_SURF_INVALID_SLOT;
	uint32_t m_nDeviceGeneration = 0u;
	uint32_t m_nState = T3D_COMP_SURF_SLOT_FREE;
};

struct SIRComposedSurfaceJob
{
	uint64_t m_nToken = 0u;
	uint32_t m_nPageIndex = T3D_COMP_SURF_INVALID_SLOT;
	uint32_t m_nSlot = T3D_COMP_SURF_INVALID_SLOT;
	uint32_t m_nDeviceGeneration = 0u;
};

struct SIRComposedSurfaceStats
{
	uint64_t m_nHits = 0u;
	uint64_t m_nMisses = 0u;
	uint64_t m_nDeduplicated = 0u;
	uint64_t m_nRetirements = 0u;
	uint64_t m_nStaleCompletions = 0u;
	uint64_t m_nCorruptPages = 0u;
	uint32_t m_nPending = 0u;
};

// Checked once on cold open. SIRRecord directory is sorted by the editor writer.
bool t3d_comp_surf_open_sidecar_cold( const uint8_t *pBytes, size_t nBytes, uint64_t nExpectedSourceFingerprint, SIRComposedSurfaceSidecarView& out );
bool t3d_comp_surf_sidecar_record( const SIRComposedSurfaceSidecarView& view, uint32_t nPageIndex, t3dComposedSurfacePageRecord_t& out );
bool t3d_comp_surf_find_page(
	const SIRComposedSurfaceSidecarView& view,
	uint64_t nRegionKey,
	uint32_t nMip,
	uint32_t nX,
	uint32_t nY,
	uint64_t nRevision,
	uint32_t& rPageIndex
);
// Editor dirty page queries must also locate the *old* revision being retired.
bool t3d_comp_surf_find_page_location(
	const SIRComposedSurfaceSidecarView& view,
	uint64_t nRegionKey,
	uint32_t nMip,
	uint32_t nX,
	uint32_t nY,
	uint32_t& rPageIndex
);

class Terrain3DComposedSurfaceCache
{
public:
	// Both arrays are cold-allocated by the shared owner and memory-accounted.
	bool initializeCold(
		const SIRComposedSurfaceSidecarView& view,
		SIRComposedSurfaceSlot *pSlots,
		uint32_t nSlots,
		SIRComposedSurfaceRequest *pQueue,
		uint32_t nQueueCapacity,
		uint32_t nDeviceGeneration
	);
	void resetDeviceCold( uint32_t nDeviceGeneration );
	bool demandHot( uint32_t nPageIndex, uint32_t nPriority, uint64_t nTouch );
	// When no free slots exist, returns a retirement token; caller retires
	// the GPU mapping before confirming retirement and reusing the slot.
	bool beginEvictionHot( SIRComposedSurfaceJob& rRetirement );
	// Explicit edit-time invalidation. Never evict an unrelated resident page
	// when an existing composed page has been dirtied by the authoring owner.
	bool beginInvalidationHot( uint32_t nPageIndex, SIRComposedSurfaceJob& rRetirement );
	bool retirementPendingHot( const SIRComposedSurfaceJob& retirement ) const;
	// Restore CPU visibility when a GPU table update was rejected. The GPU
	// owner alone decides when previous physical texture use has retired.
	bool cancelRetirementHot( const SIRComposedSurfaceJob& retirement );
	bool confirmEvictionHot( const SIRComposedSurfaceJob& retirement );
	// Shared VT upload budget is admitted by caller BEFORE work is claimed;
	// pass false to defer without consuming a request or physical slot.
	bool claimNextHot( bool bTransferBudgetGranted, SIRComposedSurfaceJob& rJob );
	bool readJobCold( const SIRComposedSurfaceJob& job, uint8_t *pOutput, uint32_t nOutputCapacity );
	// Validate job ownership *before* touching any reusable physical GPU slot.
	bool readyForUploadHot( const SIRComposedSurfaceJob& job, t3dComposedSurfacePageRecord_t& rRecord ) const;
	bool uploadingRecordHot( const SIRComposedSurfaceJob& job, t3dComposedSurfacePageRecord_t& rRecord ) const;
	bool markUploadSubmittedHot( const SIRComposedSurfaceJob& job );
	bool completeUploadHot( const SIRComposedSurfaceJob& job, uint32_t nUploadedChannelMask, bool bSubmissionConfirmed );
	bool cancelJobHot( const SIRComposedSurfaceJob& job );
	bool residentMappingHot( uint32_t nPageIndex, t3dComposedSurfacePageMapping_t& rMapping ) const;
	// Read-only residency view for the editor dirty-page reconciliation bridge.
	uint32_t stateForPageHot( uint32_t nPageIndex ) const;
	bool cancelUnsubmittedPageHot( uint32_t nPageIndex );
	// Forget an obsolete queued request when its source revision is dirtied.
	bool forgetPendingDemandHot( uint32_t nPageIndex );

	const SIRComposedSurfaceSidecarView& sidecarViewCold() const
	{
		return m_view;
	}

	const SIRComposedSurfaceStats& stats() const
	{
		return m_stats;
	}

private:
	bool owns( const SIRComposedSurfaceJob& job, uint32_t nState ) const;
	uint32_t locate( uint32_t nPageIndex ) const;
	SIRComposedSurfaceSidecarView m_view{};
	SIRComposedSurfaceSlot *m_pSlots = nullptr;
	SIRComposedSurfaceRequest *m_pRequests = nullptr;
	uint32_t m_nCapacity = 0u;
	uint32_t m_nRequestCapacity = 0u;
	uint32_t m_nDeviceGeneration = 0u;
	uint64_t m_nNextToken = 1u;
	SIRComposedSurfaceStats m_stats{};
};

#endif // __SIR_TERRAIN_3D_COMPOSED_SURFACE_CACHE_H__
