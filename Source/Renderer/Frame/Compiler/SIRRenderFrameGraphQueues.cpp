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
	return SIRSpan<const SIRRenderFrameQueueBatch>( m_szQueueBatches, m_bPhysicalPlan ? m_nQueueBatches : 0 );
}
