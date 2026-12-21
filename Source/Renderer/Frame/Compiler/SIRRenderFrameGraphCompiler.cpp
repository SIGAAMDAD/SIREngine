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

bool SIRRenderFrameGraph::compile( const SIRRenderFrameCapabilities& rCapabilities ) noexcept
{
	if ( !compileLogical() ) {
		return false;
	}
	if ( !selectTransfers( rCapabilities ) || !buildScopes( rCapabilities ) ) {
		m_bCompileFailed = true;
		return false;
	}
	if ( rCapabilities.m_bAsyncCompute && m_nAsyncRequested && !configureQueues( rCapabilities ) ) {
		m_bCompileFailed = true;
		return false;
	}
	if ( rCapabilities.m_bSubresourceBarriers ) {
		configureSubresourceBarriers( rCapabilities );
	}
	assignSlots();
	if ( !buildInstructions() || ( m_nAsyncPasses && !buildQueueBatches() ) ) {
		m_bCompileFailed = true;
		return false;
	}
	buildExecutionBlocks();
	m_bPhysicalPlan = true;
	m_bCompiled = true;
	return validatePhysicalPlan( rCapabilities );
}

bool SIRRenderFrameGraph::validatePhysicalPlan( const SIRRenderFrameCapabilities& rCapabilities ) noexcept
{
	if ( !rCapabilities.m_pValidatePlan || rCapabilities.m_pValidatePlan( *this, rCapabilities.m_pData ) ) {
		return true;
	}
	m_bCompiled = false;
	m_bPhysicalPlan = false;
	m_bCompileFailed = true;
	return false;
}

SIRSpan<const SIRRenderFrameInstruction> SIRRenderFrameGraph::instructions( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameInstruction>( m_szInstructions, m_bPhysicalPlan ? m_nInstructions : 0 );
}

SIRSpan<const SIRRenderFrameScope> SIRRenderFrameGraph::scopes( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameScope>( m_szScopes, m_bPhysicalPlan ? m_nScopes : 0 );
}

const SIRRenderFrameTransferPlan *SIRRenderFrameGraph::transferPlan( uint16_t iPass ) const noexcept
{
	if ( !m_bPhysicalPlan || iPass >= m_nPasses || !passLive( iPass ) ) {
		return nullptr;
	}
	return m_szTransfers[iPass].m_eMethod == SIRRenderFrameTransferMethod::None ? nullptr : &m_szTransfers[iPass];
}

SIRRenderFramePlanStats SIRRenderFrameGraph::planStats( void ) const noexcept
{
	SIRRenderFramePlanStats stats{};
	if ( !m_bPhysicalPlan ) {
		return stats;
	}
	stats.m_nScopes = m_nScopes;
	stats.m_bCacheHit = m_bCacheHit;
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
