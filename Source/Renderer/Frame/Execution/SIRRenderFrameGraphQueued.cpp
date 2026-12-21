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

bool SIRRenderFrameGraph::executeQueued(
	SIRRenderFrameQueueBegin pBegin,
	SIRRenderFrameQueueEnd pEnd,
	SIRRenderFrameInstructionFunction pInstruction,
	void *pBackend,
	SIRSpan<const SIRRenderFrameNativeBinding> bindings
) noexcept
{
	if ( !pBegin || !pEnd || !pInstruction ) {
		return false;
	}
	if ( !m_nAsyncPasses || bindings.size() != m_nResources || !beginRecording() ) {
		return false;
	}
	SIRRenderFrameContext context{ {}, resources(), slots(), nullptr, SIR_RENDER_FRAME_INVALID, bindings };
	for ( uint16_t i = 0; i < m_nQueueBatches; ++i ) {
		const SIRRenderFrameQueueBatch& rBatch = m_szQueueBatches[i];
		void *pCommands = nullptr;
		if ( !pBegin( *this, rBatch, pCommands, pBackend ) ) {
			return false;
		}
		context.m_pCommands = pCommands;
		const uint16_t iEnd = rBatch.m_iFirstInstruction + rBatch.m_nInstructions;
		for ( uint16_t j = rBatch.m_iFirstInstruction; j < iEnd; ++j ) {
			const SIRRenderFrameInstruction& rInstruction = m_szInstructions[j];
			if ( !pInstruction( *this, rInstruction, pCommands, pBackend ) ) {
				return false;
			}
			if ( rInstruction.m_eType != SIRRenderFrameInstructionType::ExecutePass ) {
				continue;
			}
			const SIRRenderFramePass& rPass = m_szPasses[rInstruction.m_iPass];
			context.m_accesses = SIRSpan<const SIRRenderFrameAccess>( m_szAccesses + rPass.m_iFirstAccess, rPass.m_nAccesses );
			context.m_iPass = rInstruction.m_iPass;
			if ( !rPass.m_pExecute( context, rPass.m_pData ) ) {
				return false;
			}
		}
		if ( !pEnd( *this, rBatch, pCommands, pBackend ) ) {
			return false;
		}
	}
	return true;
}
