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

#include <Renderer/Frame/SIRRenderFrameGraph.h>
#include <Core/Base/SIRBitOps.h>

bool SIRRenderFrameGraph::exactAccessRange( uint16_t iPass, const SIRRenderFrameAccess& rAccess, SIRRenderFrameSubresource& rRange ) const noexcept
{
	const SIRRenderFrameResource& rResource = m_szResources[rAccess.m_iResource];
	if ( rResource.m_iPhysical != rAccess.m_iResource ) {
		// Subresource forwarding is limited to a single-mip, single-layer
		// source. Its complete logical access maps to one physical subresource.
		if ( rResource.m_texture.m_nMipLevels != 1 || rResource.m_texture.m_nLayers != 1 ) {
			return false;
		}
		rRange = rResource.m_physicalRange;
		return true;
	}
	if ( rAccess.m_bAttachment ) {
		rRange = rAccess.m_attachment.m_range;
		return true;
	}
	const SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[iPass];
	if ( rTransfer.m_iSource == SIR_RENDER_FRAME_INVALID || rTransfer.m_desc.m_eOperation == SIRRenderFrameTransfer::GenerateMipmaps ) {
		return false;
	}
	// Transfer semantics explicitly select one mip/layer, including shader
	// implementations. A full shader read/write instead uses the whole root.
	rRange = rAccess.m_iResource == rTransfer.m_iSource ? rTransfer.m_desc.m_source : rTransfer.m_desc.m_destination;
	return true;
}

void SIRRenderFrameGraph::configureSubresourceBarriers( const SIRRenderFrameCapabilities& rCaps ) noexcept
{
	if ( !rCaps.m_bSubresourceBarriers ) {
		return;
	}
	uint64_t nCandidates = 0;
	for ( uint16_t i = 0; i < m_nResources; ++i ) {
		const SIRRenderFrameResource& rResource = m_szResources[i];
		if ( rResource.m_iPhysical != i || !rResource.m_texture.m_nFormat ) {
			continue;
		}
		if ( rResource.m_texture.m_nMipLevels > 1 || rResource.m_texture.m_nLayers > 1 ) {
			nCandidates |= uint64_t( 1 ) << i;
		}
	}
	// Never mix independent subresource states with a whole-resource state.
	// Roots containing any unspecified shader/mipmap access use the original
	// conservative whole-root barriers for their entire compiled lifetime.
	for ( uint32_t nMask = m_nLive; nMask && nCandidates; nMask &= nMask - 1 ) {
		const uint16_t iPass = uint16_t( SIRBitOps::firstBit32( nMask ) );
		const SIRRenderFrameTransferMethod eMethod = m_szTransfers[iPass].m_eMethod;
		if ( eMethod == SIRRenderFrameTransferMethod::ForwardResource || eMethod == SIRRenderFrameTransferMethod::ForwardSubresource ||
			 eMethod == SIRRenderFrameTransferMethod::AttachmentResolve ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
			const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + j];
			const uint64_t nBit = uint64_t( 1 ) << m_szResources[rAccess.m_iResource].m_iPhysical;
			SIRRenderFrameSubresource range;
			if ( ( nCandidates & nBit ) && !exactAccessRange( iPass, rAccess, range ) ) {
				nCandidates &= ~nBit;
			}
		}
	}
	m_nSubresourceRoots = nCandidates;
}

SIRSpan<const SIRRenderFrameSubresource> SIRRenderFrameGraph::barrierRanges( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameSubresource>( m_szBarrierRanges, m_bPhysicalPlan ? m_nBarrierRanges : 0 );
}
