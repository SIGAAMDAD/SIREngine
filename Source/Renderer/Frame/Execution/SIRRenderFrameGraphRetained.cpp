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

bool SIRRenderFrameGraph::retainedCompatible( const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) const noexcept
{
	return nRevision && m_nRetainedRevision == nRevision && m_retainedCaps.m_pScore == rCaps.m_pScore && m_retainedCaps.m_pData == rCaps.m_pData &&
		   m_retainedCaps.m_pValidatePlan == rCaps.m_pValidatePlan && m_retainedCaps.m_bRenderingScopes == rCaps.m_bRenderingScopes &&
		   m_retainedCaps.m_bFuseScopes == rCaps.m_bFuseScopes && m_retainedCaps.m_bForwardResources == rCaps.m_bForwardResources &&
		   m_retainedCaps.m_bForwardSubresources == rCaps.m_bForwardSubresources && m_retainedCaps.m_bAsyncCompute == rCaps.m_bAsyncCompute &&
		   m_retainedCaps.m_nCostRevision == rCaps.m_nCostRevision && m_retainedCaps.m_bSubresourceBarriers == rCaps.m_bSubresourceBarriers;
}

bool SIRRenderFrameGraph::compileRetained( const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) noexcept
{
	if ( !nRevision || !compile( rCaps ) ) {
		return false;
	}
	m_retainedCaps = rCaps;
	m_nRetainedRevision = nRevision;
	for ( uint64_t nMask = m_nImportedMask; nMask; nMask &= nMask - 1 ) {
		const uint32_t i = SIRBitOps::firstBit( nMask );
		m_szRetainedTypes[i] = m_szResources[i].m_pTypeTag;
	}
	return true;
}

bool SIRRenderFrameGraph::beginRetainedFrame( const SIRRenderFrameCapabilities& rCaps, uint64_t nRevision ) noexcept
{
	if ( !m_bCompiled || !m_bPhysicalPlan || !m_bExecuted ) {
		return false;
	}
	if ( !retainedCompatible( rCaps, nRevision ) ) {
		return false;
	}
	m_bExecuted = false;
	m_bReplaying = true;
	m_bCacheHit = true;
	m_nPendingImports = m_nImportedMask;
	for ( uint64_t nMask = m_nImportedMask; nMask; nMask &= nMask - 1 ) {
		SIRRenderFrameResource& rResource = m_szResources[SIRBitOps::firstBit( nMask )];
		rResource.m_nImported = 0;
		rResource.m_pReadData = nullptr;
		rResource.m_pWriteData = nullptr;
		rResource.m_pTypeTag = nullptr;
	}
	return true;
}

bool SIRRenderFrameGraph::rebindImportedResource(
	SIRRenderFrameHandle initial,
	uint64_t nNative,
	SIRRenderFrameImportMode eMode,
	const SIRRenderFrameImportData& rImport
) noexcept
{
	if ( !m_bReplaying || m_bExecuted || !m_bCompiled ) {
		return false;
	}
	if ( !nNative || initial >= m_nVersions || m_szVersions[initial].m_iProducer != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	const uint16_t i = m_szVersions[initial].m_iResource;
	const uint64_t nBit = uint64_t( 1 ) << i;
	if ( !( m_nPendingImports & nBit ) || m_szResources[i].m_eImportMode != eMode || m_szRetainedTypes[i] != rImport.m_pTypeTag ) {
		return false;
	}
	for ( uint64_t nMask = m_nImportedMask & ~m_nPendingImports; nMask; nMask &= nMask - 1 ) {
		if ( m_szResources[SIRBitOps::firstBit( nMask )].m_nImported == nNative ) {
			return false;
		}
	}
	SIRRenderFrameResource& rResource = m_szResources[i];
	rResource.m_nImported = nNative;
	rResource.m_pReadData = rImport.m_pReadData;
	rResource.m_pWriteData = rImport.m_pWriteData;
	rResource.m_pTypeTag = rImport.m_pTypeTag;
	m_nPendingImports &= ~nBit;
	return true;
}

bool SIRRenderFrameGraph::rebindPassData( uint16_t iPass, void *pData ) noexcept
{
	if ( !m_bReplaying || m_bExecuted || !m_bCompiled ) {
		return false;
	}
	if ( iPass >= m_nPasses || m_szTransfers[iPass].m_iSource != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	m_szPasses[iPass].m_pData = pData;
	return true;
}
