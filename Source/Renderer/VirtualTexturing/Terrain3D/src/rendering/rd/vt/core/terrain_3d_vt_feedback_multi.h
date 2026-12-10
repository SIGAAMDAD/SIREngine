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

#ifndef __SIR_TERRAIN_3D_VT_FEEDBACK_MULTI_H__
#define __SIR_TERRAIN_3D_VT_FEEDBACK_MULTI_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Copyright (c) 2023-2026 Terrain3D contributors.

#include <stddef.h>
#include <stdint.h>
#include "terrain_3d_vt_feedback_grid.h"
#include "rendering/rd/vt/core/terrain_3d_vt_feedback_grid.h"

// P31b experimental, separately versioned feedback. A slot is a 40-byte
// feedback header followed by fixed, nine-word records per coarse cell:
// page[4], frequency[4], overflow. The source must contain ALL depth-tested
// virtual-page requests per pixel; this contract does not create that source.
// An overflow or incomplete source rejects the capture, not just the cell.
#define T3D_VT_FEEDBACK_MULTI_VERSION 3u
#define T3D_VT_FEEDBACK_MULTI_PAGES 4u
#define T3D_VT_FEEDBACK_MULTI_RECORD_WORDS 9u
#define T3D_VT_FEEDBACK_MULTI_MAX_LAYERS 8u
#define T3D_VT_FEEDBACK_MULTI_MAX_PIXELS_PER_CELL 256u

struct SIRVTFeedbackMultiRecord
{
	uint32_t m_nPages[T3D_VT_FEEDBACK_MULTI_PAGES];
	uint32_t m_nCounts[T3D_VT_FEEDBACK_MULTI_PAGES];
	uint32_t m_nOverflow;
};

struct SIRVTFeedbackMultiParams
{
	uint32_t m_nGridWidth;
	uint32_t m_nGridHeight;
	uint32_t m_nViewportWidth;
	uint32_t m_nViewportHeight;
	uint32_t m_nSlot;
	uint32_t m_nSlotStrideWords;
	uint32_t m_nPageCount;
	uint32_t m_nSourceLayers;
	uint32_t m_nPixelLimit;
	uint32_t m_nRecordWords;
	uint32_t m_nSlotWords;
	uint32_t m_nReserved;
};

static_assert( sizeof( SIRVTFeedbackMultiRecord ) == 36u, "P31b multi feedback record" );
static_assert( sizeof( SIRVTFeedbackMultiParams ) == 48u, "P31b push constant layout" );

inline bool t3d_vt_feedback_multi_layout( const uint64_t nReadbackLimit, SIRVTFeedbackGridLayout& rLayout )
{
	const uint32_t dimensions[][2] = { { 240u, 136u }, { 160u, 90u }, { 128u, 72u }, { 32u, 24u } };
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		const uint64_t slotBytes =
			sizeof( SIRVTFeedbackGridHeader ) + static_cast<uint64_t>( dimensions[i][0] ) * dimensions[i][1] * sizeof( SIRVTFeedbackMultiRecord );
		if ( slotBytes <= nReadbackLimit && slotBytes <= UINT32_MAX / T3D_VT_FEEDBACK_GRID_SLOT_COUNT ) {
			rLayout = {
				dimensions[i][0], dimensions[i][1], static_cast<uint32_t>( slotBytes ), static_cast<uint32_t>( slotBytes * T3D_VT_FEEDBACK_GRID_SLOT_COUNT ) };
			return true;
		}
	}
	rLayout = SIRVTFeedbackGridLayout{};
	return false;
}

inline bool t3d_vt_feedback_multi_params(
	const SIRVTFeedbackGridLayout& rLayout,
	uint32_t nViewportWidth,
	uint32_t nViewportHeight,
	uint32_t nSlot,
	uint32_t nPageCount,
	uint32_t nSourceLayers,
	SIRVTFeedbackMultiParams& rParams
)
{
	const uint64_t words =
		static_cast<uint64_t>( rLayout.m_nWidth ) * rLayout.m_nHeight * T3D_VT_FEEDBACK_MULTI_RECORD_WORDS + T3D_VT_FEEDBACK_GRID_HEADER_WORDS;
	if ( rLayout.m_nWidth == 0u || rLayout.m_nHeight == 0u || rLayout.m_nWidth > 240u || rLayout.m_nHeight > 136u || nViewportWidth == 0u ||
		 nViewportHeight == 0u || nViewportWidth > UINT16_MAX || nViewportHeight > UINT16_MAX || nSlot >= T3D_VT_FEEDBACK_GRID_SLOT_COUNT || nPageCount == 0u ||
		 nSourceLayers == 0u || nSourceLayers > T3D_VT_FEEDBACK_MULTI_MAX_LAYERS ||
		 ( static_cast<uint64_t>( ( nViewportWidth + rLayout.m_nWidth - 1u ) / rLayout.m_nWidth ) *
			 ( ( nViewportHeight + rLayout.m_nHeight - 1u ) / rLayout.m_nHeight ) ) > T3D_VT_FEEDBACK_MULTI_MAX_PIXELS_PER_CELL ||
		 rLayout.m_nSlotBytes % sizeof( uint32_t ) != 0u || words != rLayout.m_nSlotBytes / sizeof( uint32_t ) )
		return false;
	rParams = { rLayout.m_nWidth,
		rLayout.m_nHeight,
		nViewportWidth,
		nViewportHeight,
		nSlot,
		static_cast<uint32_t>( words ),
		nPageCount,
		nSourceLayers,
		T3D_VT_FEEDBACK_MULTI_MAX_PIXELS_PER_CELL,
		T3D_VT_FEEDBACK_MULTI_RECORD_WORDS,
		static_cast<uint32_t>( words ),
		0u };
	return true;
}

inline SIRVTFeedbackGridHeader t3d_vt_feedback_multi_header(
	const SIRVTFeedbackMultiParams& rParams,
	uint32_t nFrame,
	uint32_t nEpoch,
	uint32_t nDatabase,
	uint32_t nDevice,
	uint64_t nViewport
)
{
	return { T3D_VT_FEEDBACK_GRID_MAGIC,
		T3D_VT_FEEDBACK_MULTI_VERSION,
		rParams.m_nSlot,
		nFrame,
		nEpoch,
		nDatabase,
		nDevice,
		rParams.m_nGridWidth * rParams.m_nGridHeight * T3D_VT_FEEDBACK_MULTI_RECORD_WORDS,
		nViewport };
}

inline bool t3d_vt_feedback_multi_validate(
	const SIRVTFeedbackGridHeader& rHeader,
	const SIRVTFeedbackMultiParams& rParams,
	uint32_t nFrame,
	uint32_t nEpoch,
	uint32_t nDatabase,
	uint32_t nDevice,
	uint64_t nViewport
)
{
	return rHeader.m_nMagic == T3D_VT_FEEDBACK_GRID_MAGIC && rHeader.m_nVersion == T3D_VT_FEEDBACK_MULTI_VERSION && rHeader.m_nSlot == rParams.m_nSlot &&
		   rHeader.m_nFrame == nFrame && rHeader.m_nFeedbackEpoch == nEpoch && rHeader.m_nDatabaseGeneration == nDatabase &&
		   rHeader.m_nDeviceGeneration == nDevice && rHeader.m_nViewportKey == nViewport &&
		   rHeader.m_nWordCount == rParams.m_nGridWidth * rParams.m_nGridHeight * T3D_VT_FEEDBACK_MULTI_RECORD_WORDS;
}

// V1 must never call t3dVTFeedbackGridSlot_t::complete(), which checks V2.
struct SIRVTFeedbackMultiSlot
{
	SIRVTFeedbackGridHeader m_Header{};
	SIRVTFeedbackGridSlotStatus m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotFree;
	bool m_bRetireOnCallback = false;

	void reset()
	{
		m_Header = SIRVTFeedbackGridHeader{};
		m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotFree;
		m_bRetireOnCallback = false;
	}

	void invalidate()
	{
		if ( m_eStatus == SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotReadbackSubmitted )
			m_bRetireOnCallback = true;
		else
			reset();
	}

	bool prepare( const SIRVTFeedbackGridHeader& rHeader )
	{
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotFree || rHeader.m_nVersion != T3D_VT_FEEDBACK_MULTI_VERSION )
			return false;
		m_Header = rHeader;
		m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotPrepared;
		return true;
	}

	bool markDrawn()
	{
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotPrepared )
			return false;
		m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotDrawn;
		return true;
	}

	bool submit( bool bAccepted )
	{
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotDrawn )
			return false;
		if ( bAccepted )
			m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotReadbackSubmitted;
		else
			reset();
		return bAccepted;
	}

	bool complete( const SIRVTFeedbackGridHeader& rReceived, const SIRVTFeedbackMultiParams& rParams )
	{
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotReadbackSubmitted || !t3d_vt_feedback_multi_validate(
																								 rReceived,
																								 rParams,
																								 m_Header.m_nFrame,
																								 m_Header.m_nFeedbackEpoch,
																								 m_Header.m_nDatabaseGeneration,
																								 m_Header.m_nDeviceGeneration,
																								 m_Header.m_nViewportKey
																							 ) )
			return false;
		if ( m_bRetireOnCallback ) {
			reset();
			return false;
		}
		m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotReady;
		return true;
	}
};

#endif // __SIR_TERRAIN_3D_VT_FEEDBACK_MULTI_H__
