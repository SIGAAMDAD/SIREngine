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
		if ( rResource.m_iPhysical != i || rResource.m_nImported || rResource.m_iFirst >= m_nPasses ) {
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
			if ( eType == SIRRenderFrameInstructionType::ExecutePass ) {
				m_szExecuteOffsets[m_nExecuteOffsets++] = m_nInstructions - 1;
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
		if ( !rResource.m_nImported && !rResource.m_bExported && rResource.m_iLast == m_nPasses ) {
			if ( !emit( { SIRRenderFrameInstructionType::ReleaseTransient, m_nPasses, i, rResource.m_iSlot } ) ) {
				return false;
			}
		}
	}
	// Exported transients are intentionally not released; the backend must
	// retain them through their consumer's actual GPU completion.
	return true;
}
