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
#include <atomic>
#include <cstdlib>

static std::atomic<uint64_t> s_nNextPhysicalPlan{ 1 };

SIRRenderFrameContext SIRRenderFrameGraph::passContext( uint16_t iPass, void *pCommands ) const noexcept
{
	const SIRRenderFramePass& rPass = m_szPasses[iPass];
	return { SIRSpan<const SIRRenderFrameAccess>( m_szAccesses + rPass.m_iFirstAccess, rPass.m_nAccesses ),
		SIRSpan<const SIRRenderFrameResource>( m_szResources, m_nResources ),
		SIRSpan<const SIRRenderFrameSlot>( m_szSlots, m_nSlots ),
		pCommands,
		iPass,
		{} };
}

bool SIRRenderFrameGraph::beginRecording( void ) noexcept
{
	if ( !m_bCompiled || !m_bPhysicalPlan || m_bExecuted || m_nPendingImports ) {
		return false;
	}
	if ( m_bReplaying && !validatePhysicalPlan( m_retainedCaps ) ) {
		return false;
	}
	m_bExecuted = true;
	return true;
}

bool SIRRenderFrameGraph::executeCompiled( void *pCommands, SIRRenderFrameInstructionFunction pInstruction, void *pBackend ) noexcept
{
	if ( !pInstruction || m_nAsyncPasses || !beginRecording() ) {
		return false;
	}
	for ( uint16_t i = 0; i < m_nInstructions; ++i ) {
		const SIRRenderFrameInstruction& rInstruction = m_szInstructions[i];
		if ( !pInstruction( *this, rInstruction, pCommands, pBackend ) ) {
			return false;
		}
		if ( rInstruction.m_eType == SIRRenderFrameInstructionType::ExecutePass ) {
			const SIRRenderFramePass& rPass = m_szPasses[rInstruction.m_iPass];
			if ( !rPass.m_pExecute( passContext( rInstruction.m_iPass, pCommands ), rPass.m_pData ) ) {
				return false;
			}
		}
	}
	return true;
}

void SIRRenderFrameGraph::buildExecutionBlocks( void ) noexcept
{
	// Only compilation/cache restore mints an identity. Retained execution
	// keeps it; a reused graph address cannot accidentally match an old bank.
	m_nPhysicalPlanIdentity = s_nNextPhysicalPlan.fetch_add( 1, std::memory_order_relaxed );
	if ( !m_nPhysicalPlanIdentity ) {
		std::abort();
	}
	m_nExecutionBlocks = 0;
	uint16_t iFirst = 0;
	for ( uint16_t i = 0; i < m_nExecuteOffsets; ++i ) {
		const uint16_t iLast = m_szExecuteOffsets[i];
		m_szExecutionBlocks[m_nExecutionBlocks++] = { iFirst, uint16_t( iLast - iFirst + 1 ), m_szInstructions[iLast].m_iPass, 0 };
		iFirst = iLast + 1;
	}
	if ( iFirst < m_nInstructions ) {
		m_szExecutionBlocks[m_nExecutionBlocks++] = { iFirst, uint16_t( m_nInstructions - iFirst ), SIR_RENDER_FRAME_INVALID, 0 };
	}
}

SIRSpan<const SIRRenderFrameExecutionBlock> SIRRenderFrameGraph::executionBlocks( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameExecutionBlock>( m_szExecutionBlocks, m_bPhysicalPlan ? m_nExecutionBlocks : 0 );
}

bool SIRRenderFrameGraph::executeCompiledBatched( void *pCommands, SIRRenderFrameInstructionBatchFunction pInstructions, void *pBackend ) noexcept
{
	if ( !pInstructions || m_nAsyncPasses || !beginRecording() ) {
		return false;
	}
	SIRRenderFrameContext context{ {}, resources(), slots(), pCommands, SIR_RENDER_FRAME_INVALID, {} };
	for ( uint16_t i = 0; i < m_nExecuteOffsets; ++i ) {
		const SIRRenderFrameExecutionBlock& rBlock = m_szExecutionBlocks[i];
		if ( !pInstructions(
				 *this, SIRSpan<const SIRRenderFrameInstruction>( m_szInstructions + rBlock.m_iFirstInstruction, rBlock.m_nInstructions ), pCommands, pBackend
			 ) ) {
			return false;
		}
		const SIRRenderFramePass& rPass = m_szPasses[rBlock.m_iPass];
		context.m_accesses = SIRSpan<const SIRRenderFrameAccess>( m_szAccesses + rPass.m_iFirstAccess, rPass.m_nAccesses );
		context.m_iPass = rBlock.m_iPass;
		if ( !rPass.m_pExecute( context, rPass.m_pData ) ) {
			return false;
		}
	}
	if ( m_nExecuteOffsets == m_nExecutionBlocks ) {
		return true;
	}
	const SIRRenderFrameExecutionBlock& rTail = m_szExecutionBlocks[m_nExecuteOffsets];
	return pInstructions(
		*this, SIRSpan<const SIRRenderFrameInstruction>( m_szInstructions + rTail.m_iFirstInstruction, rTail.m_nInstructions ), pCommands, pBackend
	);
}

bool SIRRenderFrameGraph::executeDirect(
	void *pCommands,
	SIRRenderFrameBlockFunction pBlock,
	void *pBackend,
	SIRSpan<const SIRRenderFrameNativeBinding> bindings
) noexcept
{
	if ( !pBlock || bindings.size() != m_nResources || m_nAsyncPasses ) {
		return false;
	}
	if ( !beginRecording() ) {
		return false;
	}
	SIRRenderFrameContext context{ {}, resources(), slots(), pCommands, SIR_RENDER_FRAME_INVALID, bindings };
	for ( uint16_t i = 0; i < m_nExecuteOffsets; ++i ) {
		const SIRRenderFrameExecutionBlock& rBlock = m_szExecutionBlocks[i];
		const SIRRenderFramePass& rPass = m_szPasses[rBlock.m_iPass];
		context.m_accesses = SIRSpan<const SIRRenderFrameAccess>( m_szAccesses + rPass.m_iFirstAccess, rPass.m_nAccesses );
		context.m_iPass = rBlock.m_iPass;
		if ( !pBlock( context, rBlock, pBackend ) || !rPass.m_pExecute( context, rPass.m_pData ) ) {
			return false;
		}
	}
	if ( m_nExecuteOffsets == m_nExecutionBlocks ) {
		return true;
	}
	context.m_accesses = {};
	context.m_iPass = SIR_RENDER_FRAME_INVALID;
	return pBlock( context, m_szExecutionBlocks[m_nExecuteOffsets], pBackend );
}
