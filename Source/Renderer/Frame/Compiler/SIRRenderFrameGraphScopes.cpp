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

static bool sameAttachment( const SIRRenderFrameScopeAttachment& rA, const SIRRenderFrameScopeAttachment& rB ) noexcept
{
	return rA.m_iResource == rB.m_iResource && rA.m_attachment.m_range.m_iMip == rB.m_attachment.m_range.m_iMip &&
		   rA.m_attachment.m_range.m_iLayer == rB.m_attachment.m_range.m_iLayer;
}

static uint32_t scopeExtent( uint32_t nExtent, uint16_t iMip ) noexcept
{
	const uint32_t nMip = nExtent >> iMip;
	return nMip ? nMip : 1;
}

bool SIRRenderFrameGraph::needsStore( uint16_t iResource, uint16_t iLast, uint16_t iResolve ) const noexcept
{
	const SIRRenderFrameResource& rResource = m_szResources[iResource];
	// The source is also needed if a later forwarding copy consumes it.
	if ( rResource.m_bExported ) {
		return true;
	}
	if ( rResource.m_nImported ) {
		return true; // External ownership is not a discard grant.
	}
	const uint32_t nAfter = iLast >= 31 ? 0 : UINT32_MAX << ( iLast + 1 );
	const uint32_t nExcluded = iResolve < 32 ? uint32_t( 1 ) << iResolve : 0;
	const uint32_t nConsumers = m_szAccessPasses[iResource] & m_nLive & nAfter & ~nExcluded;
	// Only the first subsequent live access determines whether contents survive.
	return ( ( nConsumers & ( uint32_t( 0 ) - nConsumers ) ) & m_szReadPasses[iResource] ) != 0;
}

bool SIRRenderFrameGraph::buildScopes( const SIRRenderFrameCapabilities& rCaps ) noexcept
{
	uint16_t iPreviousScope = SIR_RENDER_FRAME_INVALID;
	for ( uint16_t i = 0; i < m_nPasses; ++i ) {
		if ( !passLive( i ) ) {
			continue;
		}
		const SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[i];
		if ( rTransfer.m_eMethod == SIRRenderFrameTransferMethod::AttachmentResolve ) {
			if ( iPreviousScope == SIR_RENDER_FRAME_INVALID ) {
				return false;
			}
			SIRRenderFrameScope& rScope = m_szScopes[iPreviousScope];
			bool bFound = false;
			for ( uint16_t j = 0; j < rScope.m_nAttachments; ++j ) {
				if ( rScope.m_szAttachments[j].m_iResource == rTransfer.m_iSource ) {
					rScope.m_szAttachments[j].m_iResolvePass = i;
					bFound = true;
					break;
				}
			}
			if ( !bFound ) {
				return false;
			}
			iPreviousScope = SIR_RENDER_FRAME_INVALID;
			continue;
		}
		if ( rTransfer.m_iSource != SIR_RENDER_FRAME_INVALID ) {
			iPreviousScope = SIR_RENDER_FRAME_INVALID;
			continue; // Generated standalone transfers never own an attachment scope.
		}
		const SIRRenderFramePass& rPass = m_szPasses[i];
		SIRRenderFrameScope& candidate = m_szScopes[m_nScopes];
		candidate.m_nAttachments = 0;
		candidate.m_iFirstPass = i;
		candidate.m_iLastPass = i;
		uint32_t nWidth = 0;
		uint32_t nHeight = 0;
		uint8_t nSamples = 0;
		bool bDepth = false;
		for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
			const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + j];
			const SIRRenderFrameResource& rResource = m_szResources[rAccess.m_iResource];
			if ( !rAccess.m_bAttachment ) {
				// Typed user passes must use declared read/write semantics.
				if ( rResource.m_texture.m_nFormat && rTransfer.m_iSource == SIR_RENDER_FRAME_INVALID ) {
					const uint32_t nRead = uint32_t( SIRRenderFrameUsage::ShaderRead ) | uint32_t( SIRRenderFrameUsage::StorageRead );
					const bool bValid = rAccess.m_eMode == SIRRenderFrameAccessMode::Read ? ( rAccess.m_nUsage & ~nRead ) == 0
																						  : rAccess.m_nUsage == uint32_t( SIRRenderFrameUsage::StorageWrite );
					if ( !bValid ) {
						return false;
					}
				}
				continue;
			}
			if ( rPass.m_eQueue != SIRRenderFrameQueuePreference::Graphics || !rCaps.m_bRenderingScopes ||
				 candidate.m_nAttachments == SIR_RENDER_FRAME_MAX_ATTACHMENTS ) {
				return false;
			}
			const SIRRenderFrameTextureDesc& rTexture = rResource.m_texture;
			const uint32_t nW = scopeExtent( rTexture.m_nWidth, rAccess.m_attachment.m_range.m_iMip );
			const uint32_t nH = scopeExtent( rTexture.m_nHeight, rAccess.m_attachment.m_range.m_iMip );
			if ( candidate.m_nAttachments && ( nWidth != nW || nHeight != nH || nSamples != rTexture.m_nSamples ) ) {
				return false;
			}
			if ( rTexture.m_eAspect != SIRRenderFrameAspect::Color ) {
				if ( bDepth ) {
					return false;
				}
				bDepth = true;
			}
			nWidth = nW;
			nHeight = nH;
			nSamples = rTexture.m_nSamples;
			SIRRenderFrameScopeAttachment& rAttachment = candidate.m_szAttachments[candidate.m_nAttachments++];
			rAttachment = { rAccess.m_attachment, rAccess.m_iResource, SIR_RENDER_FRAME_INVALID, true };
			if ( rResource.m_iPhysical != rAccess.m_iResource ) {
				rAttachment.m_attachment.m_range = rResource.m_physicalRange;
			}
		}
		if ( !candidate.m_nAttachments ) {
			iPreviousScope = SIR_RENDER_FRAME_INVALID;
			continue;
		}
		// Conservative fusion: the following pass may only access exactly the
		// same attachments, preserving their contents; all other hazards split.
		bool bFuse = rCaps.m_bFuseScopes && iPreviousScope != SIR_RENDER_FRAME_INVALID && candidate.m_nAttachments == rPass.m_nAccesses;
		if ( bFuse ) {
			const SIRRenderFrameScope& rPrevious = m_szScopes[iPreviousScope];
			bFuse = rPrevious.m_nAttachments == candidate.m_nAttachments;
			for ( uint16_t j = 0; bFuse && j < candidate.m_nAttachments; ++j ) {
				bFuse = sameAttachment( rPrevious.m_szAttachments[j], candidate.m_szAttachments[j] ) &&
						candidate.m_szAttachments[j].m_attachment.m_eLoad == SIRRenderFrameLoad::Preserve;
			}
		}
		if ( bFuse ) {
			m_szScopes[iPreviousScope].m_iLastPass = i;
		} else {
			iPreviousScope = m_nScopes++;
		}
		m_szPassScopes[i] = iPreviousScope;
	}
	for ( uint16_t i = 0; i < m_nScopes; ++i ) {
		SIRRenderFrameScope& rScope = m_szScopes[i];
		// Any access made in the scope must retain storage until its end.
		for ( uint16_t k = rScope.m_iFirstPass; k <= rScope.m_iLastPass; ++k ) {
			if ( m_szPassScopes[k] != i ) {
				continue;
			}
			const SIRRenderFramePass& rPass = m_szPasses[k];
			for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
				SIRRenderFrameResource& rResource = m_szResources[m_szResources[m_szAccesses[rPass.m_iFirstAccess + j].m_iResource].m_iPhysical];
				if ( rResource.m_iLast < rScope.m_iLastPass ) {
					rResource.m_iLast = rScope.m_iLastPass;
				}
			}
		}
		for ( uint16_t j = 0; j < rScope.m_nAttachments; ++j ) {
			SIRRenderFrameScopeAttachment& rAttachment = rScope.m_szAttachments[j];
			rAttachment.m_bStore = needsStore( rAttachment.m_iResource, rScope.m_iLastPass, rAttachment.m_iResolvePass );
			if ( rAttachment.m_iResolvePass != SIR_RENDER_FRAME_INVALID ) {
				const SIRRenderFrameTransferPlan& rResolve = m_szTransfers[rAttachment.m_iResolvePass];
				m_szResources[rResolve.m_iDestination].m_iFirst = rScope.m_iFirstPass;
			}
		}
	}
	return true;
}
