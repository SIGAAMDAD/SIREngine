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

#ifndef __SIR_RENDER_FRAME_PLAN_CACHE_H__
#define __SIR_RENDER_FRAME_PLAN_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on
#include <Renderer/Frame/SIRRenderFrameGraph.h>

// Upper bound for the padding-free scalar encoding of the largest graph.
constexpr size_t SIR_RENDER_FRAME_CACHE_KEY_BYTES =
	20 + 32 * SIR_RENDER_FRAME_MAX_PASSES + 48 * SIR_RENDER_FRAME_MAX_RESOURCES + 4 * SIR_RENDER_FRAME_MAX_VERSIONS + 40 * SIR_RENDER_FRAME_MAX_ACCESSES;

// Caller-owned cache for stable topology. A nonzero capability revision must
// change when capabilities, device identity, shader semantics or cost data change.
// The cache retains no CPU leases, imported backing IDs, pass callbacks or data.
// A hit copies only compiled structural metadata into the new frame graph.
class SIRRenderFramePlanCache final
{
public:
	SIRRenderFramePlanCache( void ) noexcept = default;
	SIRRenderFramePlanCache( const SIRRenderFramePlanCache& ) = delete;
	SIRRenderFramePlanCache& operator=( const SIRRenderFramePlanCache& ) = delete;

	void clear( void ) noexcept
	{
		m_bValid = false;
	}

private:
	friend class SIRRenderFrameGraph;

	struct ResourcePlan
	{
		uint32_t m_nUsage;
		uint16_t m_iFirst;
		uint16_t m_iLast;
		uint16_t m_iSlot;
		uint16_t m_iPhysical;
		SIRRenderFrameSubresource m_physicalRange;
	};

	template <bool Store>
	bool key( const SIRRenderFrameGraph& rGraph ) noexcept;
	bool matches( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) noexcept;
	void capture( const SIRRenderFrameGraph& rGraph, const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) noexcept;
	void restore( SIRRenderFrameGraph& rGraph ) const noexcept;

	uint8_t m_szKey[SIR_RENDER_FRAME_CACHE_KEY_BYTES]{};
	ResourcePlan m_szResources[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint32_t m_szUsage[SIR_RENDER_FRAME_MAX_ACCESSES];
	SIRRenderFrameSlot m_szSlots[SIR_RENDER_FRAME_MAX_RESOURCES];
	SIRRenderFrameTransferPlan m_szTransfers[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameScope m_szScopes[SIR_RENDER_FRAME_MAX_PASSES];
	SIRRenderFrameInstruction m_szInstructions[SIR_RENDER_FRAME_MAX_INSTRUCTIONS];
	uint16_t m_szPassScopes[SIR_RENDER_FRAME_MAX_PASSES];
	uint16_t m_szExecuteOffsets[SIR_RENDER_FRAME_MAX_PASSES];
	uint16_t m_nExecuteOffsets = 0;
	SIRRenderFrameQueueBatch m_szQueueBatches[SIR_RENDER_FRAME_MAX_PASSES + 1];
	uint16_t m_nQueueBatches = 0;
	uint32_t m_nAsyncPasses = 0;
	uint64_t m_nAsyncResources = 0;
	uint64_t m_nSubresourceRoots = 0;
	SIRRenderFrameSubresource m_szBarrierRanges[SIR_RENDER_FRAME_MAX_ACCESSES];
	uint16_t m_nBarrierRanges = 0;
	SIRRenderFrameTransferScore m_pScore = nullptr;
	const void *m_pCapabilityIdentity = nullptr;
	uint64_t m_nRevision = 0;
	uint64_t m_nCostRevision = 0;
	uint32_t m_nKeyBytes = 0;
	uint32_t m_nLive = 0;
	uint16_t m_nSlots = 0;
	uint16_t m_nScopes = 0;
	uint16_t m_nInstructions = 0;
	uint8_t m_nFlags = 0;
	bool m_bValid = false;
};

#endif // __SIR_RENDER_FRAME_PLAN_CACHE_H__
