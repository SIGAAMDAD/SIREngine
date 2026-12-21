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

#ifndef __SIR_RENDER_FRAME_TRANSFER_COSTS_H__
#define __SIR_RENDER_FRAME_TRANSFER_COSTS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Renderer/Frame/SIRRenderFrameTypes.h>

constexpr uint16_t SIR_RENDER_TRANSFER_COST_CAPACITY = 64;
constexpr uint8_t SIR_RENDER_TRANSFER_COST_SAMPLES = 5;

// Recording-owner model, not a GPU profiler. The underlying legal-method
// scorer and supplied observations must use the same comparable nanosecond
// cost units, including relevant synchronization and scope-break costs.
// Obtain a fresh capabilities() snapshot before compiling/replaying a frame.
class SIRRenderFrameTransferCosts final
{
public:
	explicit SIRRenderFrameTransferCosts( const SIRRenderFrameCapabilities& rBase ) noexcept;
	SIRRenderFrameTransferCosts( const SIRRenderFrameTransferCosts& ) = delete;
	SIRRenderFrameTransferCosts& operator=( const SIRRenderFrameTransferCosts& ) = delete;

	bool reset( const SIRRenderFrameCapabilities& rBase ) noexcept;
	bool observe( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod, uint64_t nNanoseconds ) noexcept;
	SIRRenderFrameCapabilities capabilities( void ) noexcept;

	uint64_t revision( void ) const noexcept
	{
		return m_nRevision;
	}

private:
	struct Entry
	{
		SIRRenderFrameTransferQuery m_query;
		uint64_t m_szSamples[SIR_RENDER_TRANSFER_COST_SAMPLES];
		uint64_t m_nMedian = UINT64_MAX;
		SIRRenderFrameTransferMethod m_eMethod = SIRRenderFrameTransferMethod::None;
		uint8_t m_nSamples = 0;
		uint8_t m_iNext = 0;
	};

	static uint64_t score( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod, void *pData ) noexcept;
	static bool validate( const SIRRenderFrameGraph& rGraph, void *pData ) noexcept;
	uint16_t find( const SIRRenderFrameTransferQuery& rQuery, SIRRenderFrameTransferMethod eMethod ) const noexcept;
	SIRRenderFrameCapabilities m_base;
	Entry m_szEntries[SIR_RENDER_TRANSFER_COST_CAPACITY];
	uint16_t m_nEntries = 0;
	uint16_t m_iReplace = 0;
	uint64_t m_nRevision = 1;
};

#endif // __SIR_RENDER_FRAME_TRANSFER_COSTS_H__
