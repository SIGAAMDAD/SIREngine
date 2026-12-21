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

#ifndef __SIR_RENDER_FRAME_LIFETIME_CAPTURE_H__
#define __SIR_RENDER_FRAME_LIFETIME_CAPTURE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Renderer/Frame/SIRRenderFrameGraph.h>

// One logical-resource row for a linearized lifetime visualization. Multiple
// rows may identify the same physical root/slot. Slot bytes are requirements,
// not native heap offsets or measured committed VRAM.
struct SIRRenderFrameLifetimeRow
{
	uint64_t m_nNative;
	uint64_t m_nSlotBytes;
	uint32_t m_nUsage;
	uint16_t m_iResource;
	uint16_t m_iPhysical;
	uint16_t m_iSlot;
	uint16_t m_iFirst;
	uint16_t m_iLast;
	SIRRenderFrameSubresource m_range;
	bool m_bImported;
	bool m_bExported;
};

using SIRRenderFrameLifetimeSink = bool ( * )( const SIRRenderFrameLifetimeRow& rRow, void *pData ) noexcept;

// Diagnostic-only operation, never part of the frame execution hot path.
inline bool captureRenderFrameLifetimes(
	const SIRRenderFrameGraph& rGraph,
	SIRSpan<const SIRRenderFrameNativeBinding> bindings,
	SIRRenderFrameLifetimeSink pSink,
	void *pData
) noexcept
{
	const SIRSpan<const SIRRenderFrameResource> resources = rGraph.resources();
	const SIRSpan<const SIRRenderFrameSlot> slots = rGraph.slots();
	if ( !pSink || ( !bindings.empty() && bindings.size() != resources.size() ) ) {
		return false;
	}
	for ( uint16_t i = 0; i < resources.size(); ++i ) {
		const SIRRenderFrameResource& rResource = resources[i];
		if ( rResource.m_iFirst == SIR_RENDER_FRAME_INVALID ) {
			continue;
		}
		if ( rResource.m_iPhysical >= resources.size() ) {
			return false;
		}
		const SIRRenderFrameResource& rRoot = resources[rResource.m_iPhysical];
		const uint64_t nBytes = rRoot.m_iSlot < slots.size() ? slots[rRoot.m_iSlot].m_desc.m_nBytes : 0;
		const uint64_t nNative = bindings.empty() ? rRoot.m_nImported : bindings[i].m_nNative;
		const SIRRenderFrameLifetimeRow row{ nNative,
			nBytes,
			rResource.m_nUsage,
			i,
			rResource.m_iPhysical,
			rRoot.m_iSlot,
			rResource.m_iFirst,
			rResource.m_iLast,
			rResource.m_physicalRange,
			rRoot.m_nImported != 0,
			rResource.m_bExported };
		if ( !pSink( row, pData ) ) {
			return false;
		}
	}
	return true;
}

#endif // __SIR_RENDER_FRAME_LIFETIME_CAPTURE_H__
