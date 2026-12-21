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

bool SIRRenderFrameGraph::compile( const SIRRenderFrameCapabilities& rCapabilities ) noexcept
{
	if ( !compileLogical() ) {
		return false;
	}
	if ( ( ( m_nLive & m_nTransferPasses ) || m_nPresentResources ) && !selectTransfers( rCapabilities ) ) {
		m_bCompileFailed = true;
		return false;
	}
	if ( m_nTextureMask && !buildScopes( rCapabilities ) ) {
		m_bCompileFailed = true;
		return false;
	}
	if ( rCapabilities.m_bAsyncCompute && m_nAsyncRequested && !configureQueues( rCapabilities ) ) {
		m_bCompileFailed = true;
		return false;
	}
	if ( rCapabilities.m_bSubresourceBarriers && m_nTextureMask ) {
		configureSubresourceBarriers( rCapabilities );
	}
	assignSlots();
	if ( !buildInstructions() || ( m_nAsyncPasses && !buildQueueBatches() ) ) {
		m_bCompileFailed = true;
		return false;
	}
	m_bCompiled = true;
	return validatePhysicalPlan( rCapabilities );
}

bool SIRRenderFrameGraph::validatePhysicalPlan( const SIRRenderFrameCapabilities& rCapabilities ) noexcept
{
	if ( !rCapabilities.m_pValidatePlan || rCapabilities.m_pValidatePlan( *this, rCapabilities.m_pData ) ) {
		return true;
	}
	m_bCompiled = false;
	m_bCompileFailed = true;
	return false;
}

SIRSpan<const SIRRenderFrameInstruction> SIRRenderFrameGraph::instructions( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameInstruction>( m_szInstructions, m_bCompiled ? m_nInstructions : 0 );
}

SIRSpan<const SIRRenderFrameScope> SIRRenderFrameGraph::scopes( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameScope>( m_szScopes, m_bCompiled ? m_nScopes : 0 );
}

const SIRRenderFrameTransferPlan *SIRRenderFrameGraph::transferPlan( uint16_t iPass ) const noexcept
{
	if ( !m_bCompiled || iPass >= m_nPasses || !passLive( iPass ) ) {
		return nullptr;
	}
	return m_szTransfers[iPass].m_eMethod == SIRRenderFrameTransferMethod::None ? nullptr : &m_szTransfers[iPass];
}

SIRRenderFramePlanStats SIRRenderFrameGraph::planStats( void ) const noexcept
{
	SIRRenderFramePlanStats stats{};
	if ( !m_bCompiled ) {
		return stats;
	}
	stats.m_nScopes = m_nScopes;
	for ( uint16_t i = 0; i < m_nPasses; ++i ) {
		if ( !passLive( i ) ) {
			continue;
		}
		++stats.m_nLivePasses;
		const bool bAsync = ( m_nAsyncPasses & ( uint32_t( 1 ) << i ) ) != 0;
		stats.m_nAsyncPasses += uint32_t( bAsync );
		stats.m_nSerialQueueFallbacks += uint32_t( !bAsync && m_szPasses[i].m_eQueue == SIRRenderFrameQueuePreference::AsyncCompute );
		const SIRRenderFrameTransferMethod eMethod = m_szTransfers[i].m_eMethod;
		stats.m_nForwardedTransfers +=
			uint32_t( eMethod == SIRRenderFrameTransferMethod::ForwardResource || eMethod == SIRRenderFrameTransferMethod::ForwardSubresource );
		stats.m_nAttachmentResolves += uint32_t( eMethod == SIRRenderFrameTransferMethod::AttachmentResolve );
	}
	for ( uint16_t i = 0; i < m_nInstructions; ++i ) {
		const SIRRenderFrameInstructionType eType = m_szInstructions[i].m_eType;
		stats.m_nTransferCommands += uint32_t( eType == SIRRenderFrameInstructionType::Transfer );
		stats.m_nBarriers += uint32_t( eType == SIRRenderFrameInstructionType::Barrier );
		stats.m_nSubresourceBarriers +=
			uint32_t( eType == SIRRenderFrameInstructionType::Barrier && m_szInstructions[i].m_iArgument != SIR_RENDER_FRAME_INVALID );
		stats.m_nAliasBarriers += uint32_t( eType == SIRRenderFrameInstructionType::AliasBarrier );
	}
	for ( uint16_t i = 0; i < m_nQueueBatches; ++i ) {
		stats.m_nQueueWaits += uint32_t( m_szQueueBatches[i].m_nWait != 0 );
		stats.m_nQueueSignals += uint32_t( m_szQueueBatches[i].m_nSignal != 0 );
	}
	for ( uint16_t i = 0; i < m_nSlots; ++i ) {
		const uint64_t nBytes = m_szSlots[i].m_desc.m_nBytes;
		if ( UINT64_MAX - stats.m_nPlannedSlotBytes < nBytes ) {
			stats.m_bSizeOverflow = true;
			stats.m_nPlannedSlotBytes = UINT64_MAX;
			break;
		}
		stats.m_nPlannedSlotBytes += nBytes;
	}
	return stats;
}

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
	if ( rA.isImported() || rB.isImported() || rA.m_bExported ) {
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
	if ( !rTransfer.m_desc.m_bAllowRetarget || iProducer == SIR_RENDER_FRAME_INVALID || rSource.isImported() ) {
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
	if ( rResource.isImported() ) {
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

bool SIRRenderFrameGraph::configureQueues( const SIRRenderFrameCapabilities& rCaps ) noexcept
{
	m_nAsyncPasses = rCaps.m_bAsyncCompute ? m_nLive & m_nAsyncRequested : 0;
	if ( !m_nAsyncPasses ) {
		return true;
	}
	constexpr uint32_t COMPUTE_USAGE =
		uint32_t( SIRRenderFrameUsage::ShaderRead ) | uint32_t( SIRRenderFrameUsage::StorageRead ) | uint32_t( SIRRenderFrameUsage::StorageWrite );
	for ( uint32_t nMask = m_nAsyncPasses; nMask; nMask &= nMask - 1 ) {
		const uint16_t iPass = uint16_t( SIRBitOps::firstBit32( nMask ) );
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
			const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + j];
			if ( rAccess.m_bAttachment || ( rAccess.m_nUsage & ~COMPUTE_USAGE ) ) {
				return false;
			}
			const uint16_t iRoot = m_szResources[rAccess.m_iResource].m_iPhysical;
			m_nAsyncResources |= uint64_t( 1 ) << iRoot;
			// Conservative full-frame extension: no aliasing a compute-touched
			// root with any other object before both queues are joined.
			m_szResources[iRoot].m_iLast = m_nPasses;
		}
	}
	return true;
}

static void dependOn( SIRRenderFrameQueueBatch *pBatches, SIRRenderFrameQueueBatch& rConsumer, uint16_t iProducer ) noexcept
{
	if ( iProducer == SIR_RENDER_FRAME_INVALID ) {
		return;
	}
	SIRRenderFrameQueueBatch& rProducer = pBatches[iProducer];
	if ( rProducer.m_eQueue == rConsumer.m_eQueue ) {
		return;
	}
	const uint16_t nSignal = iProducer + 1;
	rProducer.m_nSignal = nSignal;
	if ( rConsumer.m_nWait < nSignal ) {
		rConsumer.m_nWait = nSignal;
	}
}

bool SIRRenderFrameGraph::buildQueueBatches( void ) noexcept
{
	if ( !m_nAsyncPasses ) {
		return true;
	}
	uint16_t szLastAccess[SIR_RENDER_FRAME_MAX_RESOURCES];
	for ( uint16_t i = 0; i < m_nResources; ++i ) {
		szLastAccess[i] = SIR_RENDER_FRAME_INVALID;
	}
	uint16_t szLastQueue[2] = { SIR_RENDER_FRAME_INVALID, SIR_RENDER_FRAME_INVALID };
	uint16_t szLastEffect[2] = { SIR_RENDER_FRAME_INVALID, SIR_RENDER_FRAME_INVALID };
	uint16_t iInstruction = 0;
	for ( uint16_t iPass = 0; iPass < m_nPasses; ) {
		if ( !passLive( iPass ) ) {
			++iPass;
			continue;
		}
		const uint16_t iScope = m_szPassScopes[iPass];
		const uint16_t iLast = iScope == SIR_RENDER_FRAME_INVALID ? iPass : m_szScopes[iScope].m_iLastPass;
		const uint16_t iBatch = m_nQueueBatches++;
		SIRRenderFrameQueueBatch& rBatch = m_szQueueBatches[iBatch];
		rBatch = {};
		rBatch.m_iFirstPass = iPass;
		rBatch.m_iLastPass = iLast;
		rBatch.m_iFirstInstruction = iInstruction;
		const uint16_t iQueue = ( m_nAsyncPasses & ( uint32_t( 1 ) << iPass ) ) ? 1 : 0;
		rBatch.m_eQueue = iQueue ? SIRRenderFrameQueuePreference::AsyncCompute : SIRRenderFrameQueuePreference::Graphics;
		bool bSideEffect = false;
		uint64_t nRoots = 0;
		for ( uint16_t j = iPass; j <= iLast; ++j ) {
			if ( !passLive( j ) ) {
				continue;
			}
			bSideEffect |= ( m_nSideEffects & ( uint32_t( 1 ) << j ) ) != 0;
			const SIRRenderFramePass& rPass = m_szPasses[j];
			for ( uint16_t k = 0; k < rPass.m_nAccesses; ++k ) {
				const uint16_t iResource = m_szAccesses[rPass.m_iFirstAccess + k].m_iResource;
				nRoots |= uint64_t( 1 ) << m_szResources[iResource].m_iPhysical;
			}
		}
		// Include resolve destinations whose physical writes occur at scope end.
		if ( iScope != SIR_RENDER_FRAME_INVALID ) {
			const SIRRenderFrameScope& rScope = m_szScopes[iScope];
			for ( uint16_t j = 0; j < rScope.m_nAttachments; ++j ) {
				const uint16_t iResolve = rScope.m_szAttachments[j].m_iResolvePass;
				if ( iResolve != SIR_RENDER_FRAME_INVALID ) {
					nRoots |= uint64_t( 1 ) << m_szResources[m_szTransfers[iResolve].m_iDestination].m_iPhysical;
				}
			}
		}
		// Whole-root ownership is conservative, including read/read handoffs.
		// It covers RAW, WAR and WAW even when the logical versions differ.
		for ( uint64_t nMask = nRoots; nMask; nMask &= nMask - 1 ) {
			const uint16_t iRoot = uint16_t( SIRBitOps::firstBit( nMask ) );
			dependOn( m_szQueueBatches, rBatch, szLastAccess[iRoot] );
			szLastAccess[iRoot] = iBatch;
		}
		dependOn( m_szQueueBatches, rBatch, szLastEffect[1 - iQueue] );
		if ( bSideEffect ) {
			dependOn( m_szQueueBatches, rBatch, szLastQueue[1 - iQueue] );
			szLastEffect[iQueue] = iBatch;
		}
		szLastQueue[iQueue] = iBatch;
		while ( iInstruction < m_nInstructions && m_szInstructions[iInstruction].m_iPass <= iLast ) {
			++iInstruction;
		}
		rBatch.m_nInstructions = iInstruction - rBatch.m_iFirstInstruction;
		iPass = iLast + 1;
	}
	// Always join the final compute segment before graphics retirement,
	// presentation and the single externally observed completion signal.
	SIRRenderFrameQueueBatch& rJoin = m_szQueueBatches[m_nQueueBatches++];
	rJoin = {};
	rJoin.m_iFirstInstruction = iInstruction;
	rJoin.m_nInstructions = m_nInstructions - iInstruction;
	dependOn( m_szQueueBatches, rJoin, szLastQueue[1] );
	return true;
}

SIRSpan<const SIRRenderFrameQueueBatch> SIRRenderFrameGraph::queueBatches( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameQueueBatch>( m_szQueueBatches, m_bCompiled ? m_nQueueBatches : 0 );
}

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
	return SIRSpan<const SIRRenderFrameSubresource>( m_szBarrierRanges, m_bCompiled ? m_nBarrierRanges : 0 );
}

struct SIRRenderFrameCompileState
{
	uint32_t m_nUsage;
	bool m_bWrite;
	bool m_bRead;
};

static SIRRenderFrameInstruction transition(
	uint16_t iPass,
	uint16_t iResource,
	const SIRRenderFrameCompileState& rState,
	uint32_t nUsage,
	bool bWrite,
	bool bRead,
	uint16_t iRange = SIR_RENDER_FRAME_INVALID
) noexcept
{
	return { SIRRenderFrameInstructionType::Barrier, iPass, iResource, iRange, rState.m_nUsage, nUsage, rState.m_bWrite, bWrite, rState.m_bRead, bRead };
}

bool SIRRenderFrameGraph::buildInstructions( void ) noexcept
{
	SIRRenderFrameCompileState szStates[SIR_RENDER_FRAME_MAX_RESOURCES]{};
	SIRRenderFrameCompileState szRangeStates[SIR_RENDER_FRAME_MAX_ACCESSES];
	uint16_t szRangeRoots[SIR_RENDER_FRAME_MAX_ACCESSES];
	uint16_t szSlotOwners[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint16_t szBegin[SIR_RENDER_FRAME_MAX_PASSES];
	uint16_t szEnd[SIR_RENDER_FRAME_MAX_PASSES];
	uint16_t szBeginNext[SIR_RENDER_FRAME_MAX_RESOURCES];
	uint16_t szEndNext[SIR_RENDER_FRAME_MAX_RESOURCES];
	for ( uint16_t i = 0; i < m_nPasses; ++i ) {
		szBegin[i] = SIR_RENDER_FRAME_INVALID;
		szEnd[i] = SIR_RENDER_FRAME_INVALID;
	}
	for ( uint16_t i = m_nResources; i != 0; ) {
		--i;
		const SIRRenderFrameResource& rResource = m_szResources[i];
		if ( rResource.m_iPhysical != i || rResource.isImported() || rResource.m_iFirst >= m_nPasses ) {
			continue;
		}
		szBeginNext[i] = szBegin[rResource.m_iFirst];
		szBegin[rResource.m_iFirst] = i;
		if ( rResource.m_iLast < m_nPasses ) {
			szEndNext[i] = szEnd[rResource.m_iLast];
			szEnd[rResource.m_iLast] = i;
		}
	}
	for ( uint16_t i = 0; i < m_nSlots; ++i ) {
		szSlotOwners[i] = SIR_RENDER_FRAME_INVALID;
	}
	for ( uint16_t iPass = 0; iPass < m_nPasses; ++iPass ) {
		if ( !passLive( iPass ) ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		const SIRRenderFrameTransferPlan& rTransfer = m_szTransfers[iPass];
		const uint16_t iScope = m_szPassScopes[iPass];
		const SIRRenderFrameScope *pScope = iScope == SIR_RENDER_FRAME_INVALID ? nullptr : &m_szScopes[iScope];
		const bool bBegin = pScope && pScope->m_iFirstPass == iPass;
		const bool bEnd = pScope && pScope->m_iLastPass == iPass;
		const bool bFolded = rTransfer.m_eMethod == SIRRenderFrameTransferMethod::ForwardResource ||
							 rTransfer.m_eMethod == SIRRenderFrameTransferMethod::ForwardSubresource ||
							 rTransfer.m_eMethod == SIRRenderFrameTransferMethod::AttachmentResolve;
		for ( uint16_t i = szBegin[iPass]; i != SIR_RENDER_FRAME_INVALID; i = szBeginNext[i] ) {
			const SIRRenderFrameResource& rResource = m_szResources[i];
			if ( rResource.m_iSlot == SIR_RENDER_FRAME_INVALID || !emit( { SIRRenderFrameInstructionType::AcquireTransient, iPass, i, rResource.m_iSlot } ) ) {
				return false;
			}
			uint16_t& rOwner = szSlotOwners[rResource.m_iSlot];
			if ( rOwner != SIR_RENDER_FRAME_INVALID && !emit( { SIRRenderFrameInstructionType::AliasBarrier, iPass, i, rOwner } ) ) {
				return false;
			}
			rOwner = i;
		}
		if ( !bFolded ) {
			for ( uint16_t j = 0; j < rPass.m_nAccesses; ++j ) {
				const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + j];
				const uint16_t iResource = m_szResources[rAccess.m_iResource].m_iPhysical;
				uint16_t iRange = SIR_RENDER_FRAME_INVALID;
				if ( m_nSubresourceRoots & ( uint64_t( 1 ) << iResource ) ) {
					SIRRenderFrameSubresource range;
					if ( !exactAccessRange( iPass, rAccess, range ) ) {
						return false;
					}
					iRange = 0;
					for ( ; iRange < m_nBarrierRanges; ++iRange ) {
						const SIRRenderFrameSubresource& rExisting = m_szBarrierRanges[iRange];
						if ( szRangeRoots[iRange] == iResource && rExisting.m_iMip == range.m_iMip && rExisting.m_iLayer == range.m_iLayer ) {
							break;
						}
					}
					if ( iRange == m_nBarrierRanges ) {
						if ( m_nBarrierRanges == SIR_RENDER_FRAME_MAX_ACCESSES ) {
							return false;
						}
						m_szBarrierRanges[m_nBarrierRanges++] = range;
						szRangeRoots[iRange] = iResource;
						szRangeStates[iRange] = {};
					}
				}
				SIRRenderFrameCompileState& rState = iRange == SIR_RENDER_FRAME_INVALID ? szStates[iResource] : szRangeStates[iRange];
				const bool bWrite = rAccess.m_eMode != SIRRenderFrameAccessMode::Read;
				const bool bRead = rAccess.m_eMode != SIRRenderFrameAccessMode::Write;
				const bool bBarrier = rState.m_nUsage != rAccess.m_nUsage || rState.m_bWrite || bWrite;
				if ( ( !pScope || bBegin ) && bBarrier && !emit( transition( iPass, iResource, rState, rAccess.m_nUsage, bWrite, bRead, iRange ) ) ) {
					return false;
				}
				rState = { rAccess.m_nUsage, bWrite, bRead };
			}
			if ( bBegin ) {
				for ( uint16_t j = 0; j < pScope->m_nAttachments; ++j ) {
					const uint16_t iResolve = pScope->m_szAttachments[j].m_iResolvePass;
					if ( iResolve == SIR_RENDER_FRAME_INVALID ) {
						continue;
					}
					const uint16_t iDst = m_szTransfers[iResolve].m_iDestination;
					SIRRenderFrameCompileState& rState = szStates[iDst];
					const uint32_t nUsage = uint32_t( SIRRenderFrameUsage::ResolveDestination );
					if ( !emit( transition( iPass, iDst, rState, nUsage, true, false ) ) ) {
						return false;
					}
					rState = { nUsage, true, false };
				}
				if ( !emit( { SIRRenderFrameInstructionType::BeginRendering, iPass, SIR_RENDER_FRAME_INVALID, iScope } ) ) {
					return false;
				}
			}
			const SIRRenderFrameInstructionType eType =
				rTransfer.m_iSource == SIR_RENDER_FRAME_INVALID ? SIRRenderFrameInstructionType::ExecutePass : SIRRenderFrameInstructionType::Transfer;
			if ( !emit( { eType, iPass } ) ) {
				return false;
			}
			if ( bEnd && !emit( { SIRRenderFrameInstructionType::EndRendering, iPass, SIR_RENDER_FRAME_INVALID, iScope } ) ) {
				return false;
			}
			// Native attachment resolve is part of EndRendering, not a separate
			// transfer state transition. Source remains in its attachment state.
		}
		for ( uint16_t i = szEnd[iPass]; i != SIR_RENDER_FRAME_INVALID; i = szEndNext[i] ) {
			if ( !emit( { SIRRenderFrameInstructionType::ReleaseTransient, iPass, i, m_szResources[i].m_iSlot } ) ) {
				return false;
			}
		}
	}
	for ( uint64_t nMask = m_nPresentResources; nMask; nMask &= nMask - 1 ) {
		const uint16_t i = uint16_t( SIRBitOps::firstBit( nMask ) );
		if ( !emit( transition( m_nPasses, i, szStates[i], uint32_t( SIRRenderFrameUsage::Present ), false, true ) ) ||
			 !emit( { SIRRenderFrameInstructionType::PreparePresent, m_nPasses, i } ) ) {
			return false;
		}
	}
	// Async roots retain independent slots until the final graphics/compute
	// join. The queued executor places these logical releases after the wait.
	uint64_t nExportedRoots = 0;
	if ( m_nAsyncResources ) {
		for ( uint16_t i = 0; i < m_nResources; ++i ) {
			if ( m_szResources[i].m_bExported ) {
				nExportedRoots |= uint64_t( 1 ) << m_szResources[i].m_iPhysical;
			}
		}
	}
	for ( uint64_t nMask = m_nAsyncResources & ~nExportedRoots; nMask; nMask &= nMask - 1 ) {
		const uint16_t i = uint16_t( SIRBitOps::firstBit( nMask ) );
		const SIRRenderFrameResource& rResource = m_szResources[i];
		if ( !rResource.isImported() && !rResource.m_bExported && rResource.m_iLast == m_nPasses ) {
			if ( !emit( { SIRRenderFrameInstructionType::ReleaseTransient, m_nPasses, i, rResource.m_iSlot } ) ) {
				return false;
			}
		}
	}
	// Exported transients are intentionally not released; the backend must
	// retain them through their consumer's actual GPU completion.
	return true;
}
