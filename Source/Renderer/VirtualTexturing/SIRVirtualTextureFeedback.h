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

#ifndef __SIR_VIRTUAL_TEXTURE_FEEDBACK_H__
#define __SIR_VIRTUAL_TEXTURE_FEEDBACK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Copyright (c) 2023-2026 Cory Petkovsek, Roope Palmroos, and Terrain3D contributors.
// Derived from the native Terrain3D VT V1 implementation.

// Ported from Terrain3D's terrain_3d_vt_feedback_grid.h and
// terrain_3d_vt_feedback_multi.h. Native shared VT owns this contract.
// The grid stores GLOBAL virtual-page IDs, not physical cache addresses.
static constexpr uint32_t SIR_VT_FEEDBACK_GRID_MAGIC = 0x47465456U;
static constexpr uint32_t SIR_VT_FEEDBACK_GRID_VERSION = 2U;
static constexpr uint32_t SIR_VT_FEEDBACK_MULTI_VERSION = 3U;
static constexpr uint32_t SIR_VT_FEEDBACK_INVALID_PAGE = UINT32_MAX;
static constexpr uint32_t SIR_VT_FEEDBACK_SLOTS = 4U;
static constexpr uint32_t SIR_VT_FEEDBACK_HEADER_WORDS = 10U;
static constexpr uint32_t SIR_VT_FEEDBACK_MULTI_PAGES = 4U;
static constexpr uint32_t SIR_VT_FEEDBACK_MULTI_RECORD_WORDS = 9U;
static constexpr uint32_t SIR_VT_FEEDBACK_MULTI_MAX_LAYERS = 8U;
static constexpr uint32_t SIR_VT_FEEDBACK_MULTI_MAX_PIXELS_PER_CELL = 256U;

struct SIRVirtualTextureFeedbackHeader
{
	uint32_t nMagic;
	uint32_t nVersion;
	uint32_t nSlot;
	uint32_t nFrame;
	uint32_t nFeedbackEpoch;
	uint32_t nDatabaseGeneration;
	uint32_t nDeviceGeneration;
	uint32_t nWordCount;
	uint64_t nViewportKey;
};

struct SIRVirtualTextureFeedbackLayout
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nSlotBytes;
	uint32_t nTotalBytes;
};

struct SIRVirtualTextureFeedbackGridParams
{
	uint32_t nGridWidth;
	uint32_t nAllocationCount;
	uint32_t nPageCount;
	uint32_t nFlags;
	uint32_t nPredictedTerrainMaterials;
	uint32_t nGridHeightAndViewportWidth;
	uint32_t nWriteSlotAndViewportHeight;
	uint32_t nSlotStrideWords;
};

struct SIRVirtualTextureFeedbackMultiRecord
{
	uint32_t szPages[SIR_VT_FEEDBACK_MULTI_PAGES];
	uint32_t szCounts[SIR_VT_FEEDBACK_MULTI_PAGES];
	uint32_t nOverflow;
};

struct SIRVirtualTextureFeedbackMultiParams
{
	uint32_t nGridWidth;
	uint32_t nGridHeight;
	uint32_t nViewportWidth;
	uint32_t nViewportHeight;
	uint32_t nSlot;
	uint32_t nSlotStrideWords;
	uint32_t nPageCount;
	uint32_t nSourceLayers;
	uint32_t nPixelLimit;
	uint32_t nRecordWords;
	uint32_t nSlotWords;
	uint32_t nReserved;
};

struct SIRVirtualTextureFeedbackRequest
{
	SIRVirtualTextureFeedbackLayout layout;
	uint32_t nViewportWidth;
	uint32_t nViewportHeight;
	uint32_t nSlot;
	uint32_t nPageCount;
	uint32_t nAllocationCount;
	uint32_t nMaterialMask;
	uint32_t nSourceLayers;
};

struct SIRVirtualTextureFeedbackStamp
{
	uint32_t nFrame;
	uint32_t nFeedbackEpoch;
	uint32_t nDatabaseGeneration;
	uint32_t nDeviceGeneration;
	uint64_t nViewportKey;
};
enum class SIRVirtualTextureFeedbackSlotState : uint8_t
{
	VtFeedbackSlotFree = 0,
	VtFeedbackSlotPrepared = 1,
	VtFeedbackSlotDrawn = 2,
	VtFeedbackSlotReadbackSubmitted = 3,
	VtFeedbackSlotReady = 4
};

struct SIRVirtualTextureFeedbackSlot
{
	SIRVirtualTextureFeedbackHeader header;
	SIRVirtualTextureFeedbackSlotState eState;
	bool bRetireOnCallback;
};

static_assert( sizeof( SIRVirtualTextureFeedbackHeader ) == 40, "Terrain3D feedback header ABI" );
static_assert( offsetof( SIRVirtualTextureFeedbackHeader, nViewportKey ) == 32, "Terrain3D viewport ABI" );
static_assert( sizeof( SIRVirtualTextureFeedbackGridParams ) == 32, "Terrain3D grid descriptor ABI" );
static_assert( sizeof( SIRVirtualTextureFeedbackMultiRecord ) == 36, "Terrain3D multi record ABI" );
static_assert( sizeof( SIRVirtualTextureFeedbackMultiParams ) == 48, "Terrain3D multi descriptor ABI" );

bool sirVTFeedbackGridLayout( uint64_t nMaxSlotBytes, SIRVirtualTextureFeedbackLayout *pLayout ) noexcept;
bool sirVTFeedbackMultiLayout( uint64_t nMaxSlotBytes, SIRVirtualTextureFeedbackLayout *pLayout ) noexcept;
bool sirVTFeedbackGridParams( const SIRVirtualTextureFeedbackRequest& request, SIRVirtualTextureFeedbackGridParams *pParams ) noexcept;
bool sirVTFeedbackMultiParams( const SIRVirtualTextureFeedbackRequest& request, SIRVirtualTextureFeedbackMultiParams *pParams ) noexcept;
bool sirVTFeedbackMakeHeader(
	const SIRVirtualTextureFeedbackRequest& request,
	const SIRVirtualTextureFeedbackStamp& stamp,
	SIRVirtualTextureFeedbackHeader *pHeader
) noexcept;
bool sirVTFeedbackHeaderMatches( const SIRVirtualTextureFeedbackHeader& expected, const SIRVirtualTextureFeedbackHeader& received ) noexcept;
void sirVTFeedbackResetSlot( SIRVirtualTextureFeedbackSlot *pSlot ) noexcept;
void sirVTFeedbackInvalidateSlot( SIRVirtualTextureFeedbackSlot *pSlot ) noexcept;
bool sirVTFeedbackPrepareSlot( SIRVirtualTextureFeedbackSlot *pSlot, const SIRVirtualTextureFeedbackHeader& header ) noexcept;
bool sirVTFeedbackMarkDrawn( SIRVirtualTextureFeedbackSlot *pSlot ) noexcept;
bool sirVTFeedbackSubmitSlot( SIRVirtualTextureFeedbackSlot *pSlot, bool bAccepted ) noexcept;
bool sirVTFeedbackCompleteSlot( SIRVirtualTextureFeedbackSlot *pSlot, const SIRVirtualTextureFeedbackHeader& received ) noexcept;

#endif // __SIR_VIRTUAL_TEXTURE_FEEDBACK_H__
