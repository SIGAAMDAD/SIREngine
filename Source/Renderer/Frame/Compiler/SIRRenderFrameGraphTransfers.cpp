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

static bool sameRange( const SIRRenderFrameSubresource& rA, const SIRRenderFrameSubresource& rB ) noexcept
{
	return rA.m_iMip == rB.m_iMip && rA.m_iLayer == rB.m_iLayer;
}

static uint32_t mipExtent( uint32_t nExtent, uint16_t iMip ) noexcept
{
	const uint32_t nMip = nExtent >> iMip;
	return nMip ? nMip : 1;
}

static bool sameExtent( const SIRRenderFrameTransferQuery& rQuery ) noexcept
{
	return mipExtent( rQuery.m_source.m_nWidth, rQuery.m_transfer.m_desc.m_source.m_iMip ) ==
			   mipExtent( rQuery.m_destination.m_nWidth, rQuery.m_transfer.m_desc.m_destination.m_iMip ) &&
		   mipExtent( rQuery.m_source.m_nHeight, rQuery.m_transfer.m_desc.m_source.m_iMip ) ==
			   mipExtent( rQuery.m_destination.m_nHeight, rQuery.m_transfer.m_desc.m_destination.m_iMip );
}

static bool validSemantics( const SIRRenderFrameTransferQuery& rQuery ) noexcept
{
	const SIRRenderFrameTextureDesc& rA = rQuery.m_source;
	const SIRRenderFrameTextureDesc& rB = rQuery.m_destination;
	const SIRRenderFrameTransferDesc& rDesc = rQuery.m_transfer.m_desc;
	const bool bSameFormat = rA.m_nFormat == rB.m_nFormat && rA.m_eAspect == rB.m_eAspect;
	const bool bSameExtent = sameExtent( rQuery );
	switch ( rDesc.m_eOperation ) {
	case SIRRenderFrameTransfer::Copy:
		return bSameFormat && bSameExtent && rA.m_nSamples == rB.m_nSamples && !rDesc.m_nShaderOperation && rDesc.m_eFilter == SIRRenderFrameFilter::Nearest;
	case SIRRenderFrameTransfer::Blit:
		return bSameFormat && rA.m_nSamples == 1 && rB.m_nSamples == 1 && !rDesc.m_nShaderOperation;
	case SIRRenderFrameTransfer::Resolve:
		return bSameFormat && bSameExtent && rA.m_nSamples > 1 && rB.m_nSamples == 1 && rDesc.m_eFilter == SIRRenderFrameFilter::Nearest;
	case SIRRenderFrameTransfer::Convert:
		return rDesc.m_nShaderOperation && rB.m_nSamples == 1;
	case SIRRenderFrameTransfer::GenerateMipmaps:
		return bSameFormat && bSameExtent && rA.m_nSamples == 1 && rB.m_nSamples == 1 && rB.m_nLayers == 1 && rB.m_nMipLevels > 1 &&
			   rDesc.m_destination.m_iMip == 0 && rDesc.m_destination.m_iLayer == 0 && rDesc.m_nShaderOperation;
	}
	return false;
}

bool SIRRenderFrameGraph::canForward( uint16_t iPass ) const noexcept
{
	const SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[iPass];
	const SIRRenderFrameResource& rA = m_szResources[rTransfer.m_iSource];
	const SIRRenderFrameResource& rB = m_szResources[rTransfer.m_iDestination];
	if ( rA.m_nImported || rB.m_nImported || rA.m_bExported ) {
		return false;
	}
	if ( rA.m_iLast != iPass || rB.m_iFirst != iPass || rA.m_iPhysical != rTransfer.m_iSource ) {
		return false;
	}
	if ( rA.m_texture.m_nMipLevels != 1 || rB.m_texture.m_nMipLevels != 1 || rA.m_texture.m_nLayers != 1 || rB.m_texture.m_nLayers != 1 ) {
		return false;
	}
	return rA.m_desc.m_nCompatibilityKey && rA.m_desc.m_nCompatibilityKey == rB.m_desc.m_nCompatibilityKey && rA.m_desc.m_nBytes == rB.m_desc.m_nBytes &&
		   rA.m_desc.m_nAlignment == rB.m_desc.m_nAlignment;
}

bool SIRRenderFrameGraph::canForwardSubresource( uint16_t iPass ) const noexcept
{
	const SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[iPass];
	const SIRRenderFrameResource& rSource = m_szResources[rTransfer.m_iSource];
	const SIRRenderFrameResource& rDestination = m_szResources[rTransfer.m_iDestination];
	const uint16_t iProducer = rTransfer.m_iProducer;
	if ( !rTransfer.m_desc.m_bAllowRetarget || iProducer == SIR_RENDER_FRAME_INVALID || rSource.m_nImported ) {
		return false;
	}
	if ( rSource.m_bExported || rSource.m_iFirst != iProducer || rSource.m_iLast != iPass ) {
		return false;
	}
	if ( rSource.m_texture.m_nMipLevels != 1 || rSource.m_texture.m_nLayers != 1 || rSource.m_iPhysical != rTransfer.m_iSource ) {
		return false;
	}
	if ( rDestination.m_iPhysical != rTransfer.m_iDestination ) {
		return false;
	}
	for ( uint16_t i = 0; i < m_nResources; ++i ) {
		if ( i != rTransfer.m_iSource && m_szResources[i].m_iPhysical == rTransfer.m_iSource ) {
			return false; // No alias chains.
		}
	}
	bool bAttachment = false;
	for ( uint16_t i = iProducer; i < iPass; ++i ) {
		if ( !passLive( i ) ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[i];
		for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
			const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + j];
			if ( rAccess.m_iResource == rTransfer.m_iDestination || m_szResources[rAccess.m_iResource].m_iPhysical == rTransfer.m_iDestination ) {
				return false;
			}
			if ( rAccess.m_iResource == rTransfer.m_iSource ) {
				if ( i != iProducer || !rAccess.m_bAttachment || rAccess.m_eMode != SIRRenderFrameAccessMode::Write ) {
					return false;
				}
				bAttachment = true;
			}
		}
	}
	return bAttachment;
}

bool SIRRenderFrameGraph::canAttachResolve( uint16_t iPass ) const noexcept
{
	const SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[iPass];
	const SIRRenderFrameResource& rDst = m_szResources[rTransfer.m_iDestination];
	if ( rTransfer.m_iProducer == SIR_RENDER_FRAME_INVALID || rDst.m_iFirst != iPass || rDst.m_texture.m_nMipLevels != 1 || rDst.m_texture.m_nLayers != 1 ) {
		return false;
	}
	// Only the immediately preceding live pass may own the physical resolve.
	const uint32_t nBefore = ( uint32_t( 1 ) << iPass ) - 1;
	const uint32_t nThroughProducer = ( uint32_t( 1 ) << rTransfer.m_iProducer ) - 1;
	const uint32_t nBetween = nBefore & ~( nThroughProducer | ( uint32_t( 1 ) << rTransfer.m_iProducer ) );
	if ( m_nLive & nBetween ) {
		return false;
	}
	const SIRRenderFramePass& rPass = m_szPasses[rTransfer.m_iProducer];
	for ( uint16_t i = 0; i < rPass.m_nAccesses; ++i ) {
		const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + i];
		if ( rAccess.m_bAttachment && rAccess.m_iResource == rTransfer.m_iSource && sameRange( rAccess.m_attachment.m_range, rTransfer.m_desc.m_source ) ) {
			return true;
		}
	}
	return false;
}

static void considerMethod(
	const SIRRenderFrameCapabilities& rCaps,
	const SIRRenderFrameTransferQuery& rQuery,
	SIRRenderFrameTransferMethod eCandidate,
	uint64_t& rBest,
	SIRRenderFrameTransferMethod& rMethod
) noexcept
{
	const uint64_t nCost = rCaps.m_pScore( rQuery, eCandidate, rCaps.m_pData );
	if ( nCost < rBest ) {
		rBest = nCost;
		rMethod = eCandidate;
	}
}

bool SIRRenderFrameGraph::selectTransfer( uint16_t iPass, const SIRRenderFrameCapabilities& rCaps ) noexcept
{
	SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[iPass];
	SIRRenderFrameResource& rSource = m_szResources[rTransfer.m_iSource];
	SIRRenderFrameResource& rDestination = m_szResources[rTransfer.m_iDestination];
	const SIRRenderFrameTransferQuery query{ rTransfer, rSource.m_texture, rDestination.m_texture, rSource.m_nUsage, rDestination.m_nUsage };
	if ( !rCaps.m_pScore || !validSemantics( query ) ) {
		return false;
	}
	uint64_t nBest = UINT64_MAX;
	SIRRenderFrameTransferMethod eMethod = SIRRenderFrameTransferMethod::None;
	switch ( rTransfer.m_desc.m_eOperation ) {
	case SIRRenderFrameTransfer::Copy:
		if ( rCaps.m_bForwardResources && canForward( iPass ) ) {
			considerMethod( rCaps, query, SIRRenderFrameTransferMethod::ForwardResource, nBest, eMethod );
		}
		if ( rCaps.m_bRenderingScopes && rCaps.m_bForwardSubresources && canForwardSubresource( iPass ) ) {
			considerMethod( rCaps, query, SIRRenderFrameTransferMethod::ForwardSubresource, nBest, eMethod );
		}
		considerMethod( rCaps, query, SIRRenderFrameTransferMethod::NativeCopy, nBest, eMethod );
		break;
	case SIRRenderFrameTransfer::Blit:
		considerMethod( rCaps, query, SIRRenderFrameTransferMethod::NativeBlit, nBest, eMethod );
		break;
	case SIRRenderFrameTransfer::Resolve:
		if ( !rTransfer.m_desc.m_nShaderOperation ) {
			if ( rCaps.m_bRenderingScopes && canAttachResolve( iPass ) ) {
				considerMethod( rCaps, query, SIRRenderFrameTransferMethod::AttachmentResolve, nBest, eMethod );
			}
			considerMethod( rCaps, query, SIRRenderFrameTransferMethod::NativeResolve, nBest, eMethod );
		}
		break;
	default:
		break;
	}
	considerMethod( rCaps, query, SIRRenderFrameTransferMethod::GraphicsShader, nBest, eMethod );
	considerMethod( rCaps, query, SIRRenderFrameTransferMethod::ComputeShader, nBest, eMethod );
	if ( eMethod == SIRRenderFrameTransferMethod::None ) {
		return false;
	}
	rTransfer.m_eMethod = eMethod;
	SIRRenderFrameAccess *pAccess = m_szAccesses + m_szPasses[iPass].m_iFirstAccess;
	switch ( eMethod ) {
	case SIRRenderFrameTransferMethod::ForwardResource:
		rDestination.m_iPhysical = rTransfer.m_iSource;
		// Transfer is a logical rename; extend the allocation through all destination uses.
		rSource.m_iLast = rDestination.m_iLast;
		if ( rDestination.m_bExported ) {
			rSource.m_iLast = m_nPasses;
		}
		break;
	case SIRRenderFrameTransferMethod::ForwardSubresource:
		rSource.m_iPhysical = rTransfer.m_iDestination;
		rSource.m_physicalRange = rTransfer.m_desc.m_destination;
		if ( rDestination.m_iFirst > rTransfer.m_iProducer ) {
			rDestination.m_iFirst = rTransfer.m_iProducer;
		}
		break;
	case SIRRenderFrameTransferMethod::AttachmentResolve:
	case SIRRenderFrameTransferMethod::NativeResolve:
		pAccess[0].m_nUsage = uint32_t( SIRRenderFrameUsage::ResolveSource );
		pAccess[1].m_nUsage = uint32_t( SIRRenderFrameUsage::ResolveDestination );
		break;
	case SIRRenderFrameTransferMethod::GraphicsShader:
		pAccess[0].m_nUsage = uint32_t( SIRRenderFrameUsage::ShaderRead );
		pAccess[1].m_nUsage = uint32_t(
			rDestination.m_texture.m_eAspect == SIRRenderFrameAspect::Color ? SIRRenderFrameUsage::ColorAttachment : SIRRenderFrameUsage::DepthAttachment
		);
		break;
	case SIRRenderFrameTransferMethod::ComputeShader:
		pAccess[0].m_nUsage = uint32_t( SIRRenderFrameUsage::ShaderRead );
		pAccess[1].m_nUsage = uint32_t( SIRRenderFrameUsage::StorageWrite );
		break;
	default:
		break;
	}
	return true;
}

bool SIRRenderFrameGraph::selectTransfers( const SIRRenderFrameCapabilities& rCaps ) noexcept
{
	const uint32_t nLiveTransfers = m_nLive & m_nTransferPasses;
	for ( uint32_t nMask = nLiveTransfers; nMask; nMask &= nMask - 1 ) {
		if ( !selectTransfer( uint16_t( SIRBitOps::firstBit32( nMask ) ), rCaps ) ) {
			return false;
		}
	}
	// Re-derive native usage after lowering. Forwarding adds no transfer usage.
	if ( nLiveTransfers ) {
		for ( uint16_t i = 0; i < m_nResources; ++i ) {
			m_szResources[i].m_nUsage = 0;
		}
		for ( uint16_t i = 0; i < m_nPasses; ++i ) {
			if ( !passLive( i ) || m_szTransfers[i].m_eMethod == SIRRenderFrameTransferMethod::ForwardResource ||
				 m_szTransfers[i].m_eMethod == SIRRenderFrameTransferMethod::ForwardSubresource ) {
				continue;
			}
			const SIRRenderFramePass& rPass = m_szPasses[i];
			for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
				const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + j];
				m_szResources[rAccess.m_iResource].m_nUsage |= rAccess.m_nUsage;
				m_szResources[m_szResources[rAccess.m_iResource].m_iPhysical].m_nUsage |= rAccess.m_nUsage;
			}
		}
	}
	for ( uint64_t nMask = m_nPresentResources; nMask; nMask &= nMask - 1 ) {
		m_szResources[SIRBitOps::firstBit( nMask )].m_nUsage |= uint32_t( SIRRenderFrameUsage::Present );
	}
	return true;
}
