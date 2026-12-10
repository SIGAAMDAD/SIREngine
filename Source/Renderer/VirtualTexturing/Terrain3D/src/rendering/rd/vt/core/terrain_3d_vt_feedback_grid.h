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

#ifndef __SIR_TERRAIN_3D_VT_FEEDBACK_GRID_H__
#define __SIR_TERRAIN_3D_VT_FEEDBACK_GRID_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

// Copyright (c) 2023-2026 Terrain3D contributors.

#include <stddef.h>
#include <stdint.h>

// The grid stores desired GLOBAL virtual-page IDs, never physical cache slots.
#define T3D_VT_FEEDBACK_GRID_CONTRACT_VERSION 2u
#define T3D_VT_FEEDBACK_GRID_MAGIC 0x47465456u
#define T3D_VT_FEEDBACK_GRID_INVALID_PAGE 0xffffffffu
#define T3D_VT_FEEDBACK_GRID_SLOT_COUNT 4u
#define T3D_VT_FEEDBACK_GRID_HEADER_WORDS 10u

typedef uint32_t t3dVTFeedbackWord_t;

struct SIRVTFeedbackGridHeader
{
	uint32_t m_nMagic;
	uint32_t m_nVersion;
	uint32_t m_nSlot;
	uint32_t m_nFrame;
	uint32_t m_nFeedbackEpoch;
	uint32_t m_nDatabaseGeneration;
	uint32_t m_nDeviceGeneration;
	uint32_t m_nWordCount;
	uint64_t m_nViewportKey;
};

struct SIRVTFeedbackGridParams
{
	uint32_t m_nGridWidth;
	uint32_t m_nAllocationCount;
	uint32_t m_nPageCount;
	uint32_t m_nFlags;
	uint32_t m_nPredictedTerrainMaterials;
	// Low 16 bits: grid height; high 16: viewport width.
	uint32_t m_nGridHeightAndViewportWidth;
	// Low 16 bits: capture slot; high 16: viewport height.
	uint32_t m_nWriteSlotAndViewportHeight;
	uint32_t m_nSlotStrideWords;
};

struct SIRVTFeedbackGridLayout
{
	uint32_t m_nWidth;
	uint32_t m_nHeight;
	uint32_t m_nSlotBytes;
	uint32_t m_nTotalBytes;
};

static_assert( sizeof( SIRVTFeedbackGridHeader ) / sizeof( uint32_t ) == T3D_VT_FEEDBACK_GRID_HEADER_WORDS, "Feedback header word ABI" );
static_assert( sizeof( SIRVTFeedbackGridHeader ) == 40u, "Feedback grid header ABI" );
static_assert( offsetof( SIRVTFeedbackGridHeader, m_nViewportKey ) == 32u, "Feedback viewport offset" );
static_assert( sizeof( SIRVTFeedbackGridParams ) == 32u, "Feedback parameters ABI" );
static_assert( offsetof( SIRVTFeedbackGridParams, m_nPredictedTerrainMaterials ) == 16u, "Feedback predicted material mask ABI" );
static_assert( sizeof( t3dVTFeedbackWord_t ) == 4u, "VT feedback must use one 32-bit word" );

inline bool t3d_vt_feedback_grid_make_params(
	const SIRVTFeedbackGridLayout& rLayout,
	const uint32_t nAllocationCount,
	const uint32_t nPageCount,
	const uint32_t nViewportWidth,
	const uint32_t nViewportHeight,
	const uint32_t nSlot,
	const uint32_t nMaterialMask,
	SIRVTFeedbackGridParams& rParams
)
{
	if ( rLayout.m_nWidth == 0u || rLayout.m_nHeight == 0u || rLayout.m_nHeight > UINT16_MAX || nViewportWidth == 0u || nViewportWidth > UINT16_MAX ||
		 nViewportHeight == 0u || nViewportHeight > UINT16_MAX || nSlot >= T3D_VT_FEEDBACK_GRID_SLOT_COUNT || nAllocationCount == 0u || nPageCount == 0u )
		return false;
	rParams = { rLayout.m_nWidth,
		nAllocationCount,
		nPageCount,
		1u,
		nMaterialMask,
		( nViewportWidth << 16u ) | rLayout.m_nHeight,
		( nViewportHeight << 16u ) | nSlot,
		static_cast<uint32_t>( rLayout.m_nSlotBytes / sizeof( uint32_t ) ) };
	return true;
}

inline bool t3d_vt_feedback_grid_layout( const uint64_t nReadbackLimit, SIRVTFeedbackGridLayout& rLayout )
{
	const uint32_t dimensions[][2] = { { 240u, 136u }, { 160u, 90u }, { 128u, 72u }, { 32u, 24u } };
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		const uint64_t nSlotBytes =
			sizeof( SIRVTFeedbackGridHeader ) + static_cast<uint64_t>( dimensions[i][0] ) * dimensions[i][1] * sizeof( t3dVTFeedbackWord_t );
		if ( nSlotBytes <= nReadbackLimit && nSlotBytes <= UINT32_MAX / T3D_VT_FEEDBACK_GRID_SLOT_COUNT ) {
			rLayout.m_nWidth = dimensions[i][0];
			rLayout.m_nHeight = dimensions[i][1];
			rLayout.m_nSlotBytes = static_cast<uint32_t>( nSlotBytes );
			rLayout.m_nTotalBytes = static_cast<uint32_t>( nSlotBytes ) * T3D_VT_FEEDBACK_GRID_SLOT_COUNT;
			return true;
		}
	}
	rLayout = SIRVTFeedbackGridLayout{};
	return false;
}

inline bool t3d_vt_feedback_grid_validate(
	const SIRVTFeedbackGridHeader& rHeader,
	const uint32_t nSlot,
	const uint32_t nFrame,
	const uint32_t nEpoch,
	const uint32_t nDatabase,
	const uint32_t nDevice,
	const uint64_t nViewport,
	const uint32_t nExpectedWords
)
{
	return rHeader.m_nMagic == T3D_VT_FEEDBACK_GRID_MAGIC && rHeader.m_nVersion == T3D_VT_FEEDBACK_GRID_CONTRACT_VERSION && rHeader.m_nSlot == nSlot &&
		   rHeader.m_nFrame == nFrame && rHeader.m_nFeedbackEpoch == nEpoch && rHeader.m_nDatabaseGeneration == nDatabase &&
		   rHeader.m_nDeviceGeneration == nDevice && rHeader.m_nViewportKey == nViewport && rHeader.m_nWordCount == nExpectedWords;
}

enum class SIRVTFeedbackGridSlotStatus : uint8_t
{
	T3dVtFeedbackSlotFree = 0u,
	T3dVtFeedbackSlotPrepared,
	T3dVtFeedbackSlotDrawn,
	T3dVtFeedbackSlotReadbackSubmitted,
	T3dVtFeedbackSlotReady
};

struct SIRVTFeedbackGridSlot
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
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotFree )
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

	bool submit( const bool bAccepted )
	{
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotDrawn )
			return false;
		if ( bAccepted )
			m_eStatus = SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotReadbackSubmitted;
		else
			reset(); // This frame's feedback is skipped. Prediction remains authoritative.
		return bAccepted;
	}

	bool complete( const SIRVTFeedbackGridHeader& rReceived )
	{
		if ( m_eStatus != SIRVTFeedbackGridSlotStatus::T3dVtFeedbackSlotReadbackSubmitted || !t3d_vt_feedback_grid_validate(
																								 rReceived,
																								 m_Header.m_nSlot,
																								 m_Header.m_nFrame,
																								 m_Header.m_nFeedbackEpoch,
																								 m_Header.m_nDatabaseGeneration,
																								 m_Header.m_nDeviceGeneration,
																								 m_Header.m_nViewportKey,
																								 m_Header.m_nWordCount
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

#endif // __SIR_TERRAIN_3D_VT_FEEDBACK_GRID_H__
