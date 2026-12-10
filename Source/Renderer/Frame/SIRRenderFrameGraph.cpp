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

void SIRRenderFrameGraph::beginFrame( void ) noexcept
{
	m_nRoots = 0;
	m_nLive = 0;
	m_nPasses = 0;
	m_nResources = 0;
	m_nVersions = 0;
	m_nAccesses = 0;
	m_nSlots = 0;
	m_bCompiled = false;
	m_bExecuted = false;
}

bool SIRRenderFrameGraph::addPass( const char *pName, SIRRenderFrameFunction pExecute, void *pData, bool bSideEffect ) noexcept
{
	if ( m_bCompiled || !pExecute || m_nPasses == SIR_RENDER_FRAME_MAX_PASSES ) {
		return false;
	}

	SIRRenderFramePass& rPass = m_szPasses[m_nPasses];
	rPass = { pName, pExecute, pData, 0, m_nAccesses, 0 };
	if ( bSideEffect ) {
		m_nRoots |= uint32_t( 1 ) << m_nPasses;
	}
	++m_nPasses;
	return true;
}

SIRRenderFrameHandle SIRRenderFrameGraph::importResource( uint64_t nNative ) noexcept
{
	if ( m_bCompiled || !nNative || m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	for ( uint16_t iResource = 0; iResource < m_nResources; ++iResource ) {
		if ( m_szResources[iResource].nImported == nNative ) {
			return SIR_RENDER_FRAME_INVALID;
		}
	}

	const uint16_t iResource = m_nResources++;
	const SIRRenderFrameHandle handle = m_nVersions++;
	SIRRenderFrameResource& rResource = m_szResources[iResource];
	rResource = {};
	rResource.nImported = nNative;
	rResource.iCurrent = handle;
	m_szVersions[handle] = { iResource, SIR_RENDER_FRAME_INVALID };
	return handle;
}

SIRRenderFrameHandle SIRRenderFrameGraph::create( const SIRRenderFrameResourceDesc& rDesc, uint32_t nUsage ) noexcept
{
	if ( m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES || m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !rDesc.nBytes || !rDesc.nAlignment || ( rDesc.nAlignment & ( rDesc.nAlignment - 1 ) ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !canAccess( m_nResources, nUsage ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}

	const uint16_t iResource = m_nResources++;
	const SIRRenderFrameHandle handle = m_nVersions++;
	SIRRenderFrameResource& rResource = m_szResources[iResource];
	rResource = {};
	rResource.desc = rDesc;
	rResource.iCurrent = handle;
	m_szVersions[handle] = { iResource, uint16_t( m_nPasses - 1 ) };
	addAccess( handle, nUsage, SIRRenderFrameAccessMode::Write );
	return handle;
}

bool SIRRenderFrameGraph::isCurrent( SIRRenderFrameHandle handle ) const noexcept
{
	return handle < m_nVersions && m_szResources[m_szVersions[handle].iResource].iCurrent == handle;
}

bool SIRRenderFrameGraph::canAccess( uint16_t iResource, uint32_t nUsage ) const noexcept
{
	if ( m_bCompiled || !m_nPasses || !nUsage ) {
		return false;
	}
	if ( m_nAccesses == SIR_RENDER_FRAME_MAX_ACCESSES ) {
		return false;
	}
	const SIRRenderFramePass& rPass = m_szPasses[m_nPasses - 1];
	for ( uint16_t iAccess = rPass.iFirstAccess; iAccess < m_nAccesses; ++iAccess ) {
		if ( m_szAccesses[iAccess].iResource == iResource ) {
			return false;
		}
	}
	return true;
}

void SIRRenderFrameGraph::addInput( SIRRenderFrameHandle handle ) noexcept
{
	const uint16_t iProducer = m_szVersions[handle].iProducer;
	if ( iProducer != SIR_RENDER_FRAME_INVALID ) {
		m_szPasses[m_nPasses - 1].nInputs |= uint32_t( 1 ) << iProducer;
	}
}

void SIRRenderFrameGraph::addAccess( SIRRenderFrameHandle handle, uint32_t nUsage, SIRRenderFrameAccessMode eMode ) noexcept
{
	m_szAccesses[m_nAccesses++] = { nUsage, handle, m_szVersions[handle].iResource, eMode };
	++m_szPasses[m_nPasses - 1].nAccesses;
}

bool SIRRenderFrameGraph::read( SIRRenderFrameHandle handle, uint32_t nUsage ) noexcept
{
	if ( !isCurrent( handle ) ) {
		return false;
	}
	if ( !canAccess( m_szVersions[handle].iResource, nUsage ) ) {
		return false;
	}
	addInput( handle );
	addAccess( handle, nUsage, SIRRenderFrameAccessMode::Read );
	return true;
}

SIRRenderFrameHandle SIRRenderFrameGraph::write( SIRRenderFrameHandle handle, uint32_t nUsage, bool bPreserve ) noexcept
{
	if ( !isCurrent( handle ) || m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const uint16_t iResource = m_szVersions[handle].iResource;
	if ( !canAccess( iResource, nUsage ) || m_szResources[iResource].bExported ) {
		return SIR_RENDER_FRAME_INVALID;
	}

	if ( bPreserve ) {
		addInput( handle );
	}
	const SIRRenderFrameHandle output = m_nVersions++;
	m_szVersions[output] = { iResource, uint16_t( m_nPasses - 1 ) };
	m_szResources[iResource].iCurrent = output;
	addAccess( output, nUsage, bPreserve ? SIRRenderFrameAccessMode::Modify : SIRRenderFrameAccessMode::Write );
	return output;
}

bool SIRRenderFrameGraph::exportResource( SIRRenderFrameHandle handle ) noexcept
{
	if ( m_bCompiled || !isCurrent( handle ) ) {
		return false;
	}
	const Version& rVersion = m_szVersions[handle];
	m_szResources[rVersion.iResource].bExported = true;
	if ( rVersion.iProducer != SIR_RENDER_FRAME_INVALID ) {
		m_nRoots |= uint32_t( 1 ) << rVersion.iProducer;
	}
	return true;
}

bool SIRRenderFrameGraph::compile( void ) noexcept
{
	if ( m_bCompiled ) {
		return false;
	}

	// Setup only references already declared versions. One reverse pass
	// therefore computes complete liveness, without a DFS or ready queue.
	m_nLive = m_nRoots;
	for ( uint16_t iPass = m_nPasses; iPass != 0; ) {
		--iPass;
		if ( m_nLive & ( uint32_t( 1 ) << iPass ) ) {
			m_nLive |= m_szPasses[iPass].nInputs;
		}
	}

	for ( uint16_t iPass = 0; iPass < m_nPasses; ++iPass ) {
		if ( !( m_nLive & ( uint32_t( 1 ) << iPass ) ) ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		for ( uint16_t iAccess = 0; iAccess < rPass.nAccesses; ++iAccess ) {
			const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.iFirstAccess + iAccess];
			SIRRenderFrameResource& rResource = m_szResources[rAccess.iResource];
			if ( rResource.iFirst == SIR_RENDER_FRAME_INVALID ) {
				rResource.iFirst = iPass;
			}
			rResource.iLast = iPass;
			rResource.nUsage |= rAccess.nUsage;
		}
	}
	assignSlots();
	m_bCompiled = true;
	return true;
}

void SIRRenderFrameGraph::assignSlots( void ) noexcept
{
	// First-use order is deterministic. Reuse only a matching allocation
	// whose entire logical resource lifetime ended in an earlier pass.
	// A backend must still issue real GPU aliasing/state barriers.
	for ( uint16_t iResource = 0; iResource < m_nResources; ++iResource ) {
		SIRRenderFrameResource& rResource = m_szResources[iResource];
		if ( rResource.bExported && rResource.iFirst != SIR_RENDER_FRAME_INVALID ) {
			rResource.iLast = m_nPasses;
		}
	}
	for ( uint16_t iPass = 0; iPass < m_nPasses; ++iPass ) {
		if ( !( m_nLive & ( uint32_t( 1 ) << iPass ) ) ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		for ( uint16_t iAccess = 0; iAccess < rPass.nAccesses; ++iAccess ) {
			SIRRenderFrameResource& rResource = m_szResources[m_szAccesses[rPass.iFirstAccess + iAccess].iResource];
			if ( rResource.iFirst != iPass || rResource.nImported ) {
				continue;
			}
			uint16_t iSlot = 0;
			if ( !rResource.desc.nCompatibilityKey ) {
				iSlot = m_nSlots;
			}
			for ( ; iSlot < m_nSlots; ++iSlot ) {
				const SIRRenderFrameSlot& rSlot = m_szSlots[iSlot];
				const bool bSameSize = rSlot.desc.nBytes == rResource.desc.nBytes && rSlot.desc.nAlignment == rResource.desc.nAlignment;
				if ( rSlot.iLast < iPass && bSameSize && rSlot.desc.nCompatibilityKey == rResource.desc.nCompatibilityKey ) {
					break;
				}
			}
			if ( iSlot == m_nSlots ) {
				m_szSlots[m_nSlots++] = { rResource.desc, 0, rResource.iLast };
			}
			SIRRenderFrameSlot& rSlot = m_szSlots[iSlot];
			rSlot.iLast = rResource.iLast;
			rSlot.nUsage |= rResource.nUsage;
			rResource.iSlot = iSlot;
		}
	}
}

bool SIRRenderFrameGraph::execute( void *pCommands, SIRRenderFrameFunction pPrepare, void *pBackend ) noexcept
{
	if ( !m_bCompiled || m_bExecuted || !pPrepare ) {
		return false;
	}
	m_bExecuted = true;
	for ( uint16_t iPass = 0; iPass < m_nPasses; ++iPass ) {
		if ( !( m_nLive & ( uint32_t( 1 ) << iPass ) ) ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		const SIRRenderFrameContext context = {
			SIRSpan<const SIRRenderFrameAccess>( m_szAccesses + rPass.iFirstAccess, rPass.nAccesses ), resources(), slots(), pCommands, iPass };
		if ( !pPrepare( context, pBackend ) ) {
			return false;
		}
		if ( !rPass.pExecute( context, rPass.pData ) ) {
			return false;
		}
	}
	return true;
}

uint32_t SIRRenderFrameGraph::liveMask( void ) const noexcept
{
	return m_nLive;
}

const SIRRenderFrameResource *SIRRenderFrameGraph::resource( SIRRenderFrameHandle handle ) const noexcept
{
	if ( !m_bCompiled || !isCurrent( handle ) ) {
		return nullptr;
	}
	return &m_szResources[m_szVersions[handle].iResource];
}

SIRSpan<const SIRRenderFrameResource> SIRRenderFrameGraph::resources( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameResource>( m_szResources, m_nResources );
}

SIRSpan<const SIRRenderFrameSlot> SIRRenderFrameGraph::slots( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameSlot>( m_szSlots, m_nSlots );
}
