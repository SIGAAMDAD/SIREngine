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

static_assert( SIR_RENDER_FRAME_MAX_RESOURCES <= 64, "Resource mask capacity" );
static_assert( SIR_RENDER_FRAME_MAX_PASSES <= 32, "Pass mask capacity" );

void SIRRenderFrameGraph::beginFrame( void ) noexcept
{
	m_nInstructions = 0;
	m_nQueueBatches = 0;
	m_nAsyncRequested = 0;
	m_nAsyncPasses = 0;
	m_nSideEffects = 0;
	m_nAsyncResources = 0;
	m_nSubresourceRoots = 0;
	m_nBarrierRanges = 0;
	m_pResourceGraph = nullptr;
	if ( !m_externalKeys.empty() ) {
		m_externalKeys.clear();
	}
	if ( !m_resourceKeys.empty() ) {
		m_resourceKeys.clear();
	}
	m_nImportedMask = 0;
	m_nTextureMask = 0;
	m_nPresentResources = 0;
	m_nTransferPasses = 0;
	m_nScopes = 0;
	m_bCompileFailed = false;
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
	if ( m_bCompiled || m_bCompileFailed || !pExecute || m_nPasses == SIR_RENDER_FRAME_MAX_PASSES ) {
		return false;
	}

	m_nCurrentPassResources = 0;
	m_szTransfers[m_nPasses] = {};
	m_szPassScopes[m_nPasses] = SIR_RENDER_FRAME_INVALID;
	SIRRenderFramePass& rPass = m_szPasses[m_nPasses];
	rPass = { pName, pExecute, pData, 0, m_nAccesses, 0 };
	if ( bSideEffect ) {
		m_nRoots |= uint32_t( 1 ) << m_nPasses;
		m_nSideEffects |= uint32_t( 1 ) << m_nPasses;
	}
	++m_nPasses;
	return true;
}

SIRRenderFrameHandle SIRRenderFrameGraph::declareImport( SIRRenderFrameImportMode eMode ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS || eMode > SIRRenderFrameImportMode::WriteDiscard ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const uint16_t iResource = m_nResources++;
	const SIRRenderFrameHandle handle = m_nVersions++;
	SIRRenderFrameResource& rResource = m_szResources[iResource];
	rResource = {};
	rResource.m_iPhysical = iResource;
	m_szAccessPasses[iResource] = 0;
	m_szReadPasses[iResource] = 0;
	m_nImportedMask |= uint64_t( 1 ) << iResource;
	rResource.m_eImportMode = eMode;
	rResource.m_iCurrent = handle;
	m_szVersions[handle] = { iResource, SIR_RENDER_FRAME_INVALID };
	return handle;
}

SIRRenderFrameHandle SIRRenderFrameGraph::importExternal( uint64_t nNative, SIRRenderFrameImportMode eMode ) noexcept
{
	if ( !nNative ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_bCompiled || m_bCompileFailed || m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS || eMode > SIRRenderFrameImportMode::WriteDiscard ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	bool bInserted = false;
	if ( !m_externalKeys.insert( nNative, &bInserted ) || !bInserted ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const SIRRenderFrameHandle handle = declareImport( eMode );
	if ( handle != SIR_RENDER_FRAME_INVALID ) {
		m_szResources[m_szVersions[handle].m_iResource].m_nImported = nNative;
	}
	return handle;
}

SIRRenderFrameHandle SIRRenderFrameGraph::importResource(
	SIRResourceHandle resource,
	const void *pType,
	SIRRenderFrameImportMode eMode,
	SIRRenderFrameNativeResolver pResolve
) noexcept
{
	if ( !resource || !pType || !pResolve ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_bCompiled || m_bCompileFailed || m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS || eMode > SIRRenderFrameImportMode::WriteDiscard ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const uint64_t nKey = ( uint64_t( resource.m_nGeneration ) << 32 ) | resource.m_iIndex;
	bool bInserted = false;
	if ( !m_resourceKeys.insert( nKey, &bInserted ) || !bInserted ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const SIRRenderFrameHandle handle = declareImport( eMode );
	if ( handle != SIR_RENDER_FRAME_INVALID ) {
		SIRRenderFrameResource& rResource = m_szResources[m_szVersions[handle].m_iResource];
		rResource.m_resource = resource;
		rResource.m_pType = pType;
		rResource.m_pResolve = pResolve;
	}
	return handle;
}

bool SIRRenderFrameGraph::acquireImports( SIRResourceGraph& rGraph, SIRSpan<SIRResourceLease> leases ) noexcept
{
	if ( !m_bCompiled || m_bExecuted || m_pResourceGraph ) {
		return false;
	}
	if ( leases.size() != m_nResources ) {
		return false;
	}
	for ( const SIRResourceLease& rLease : leases ) {
		if ( rLease ) {
			return false;
		}
	}
	if ( m_resourceKeys.empty() ) {
		m_pResourceGraph = &rGraph;
		return true;
	}
	// Native keys of external imports remain reserved even if culled,
	// matching the original duplicate identity contract.
	ImportKeys nativeKeys( m_externalKeys );
	bool bSuccess = true;
	for ( uint64_t nMask = m_nImportedMask; nMask; nMask &= nMask - 1 ) {
		const uint16_t i = uint16_t( SIRBitOps::firstBit( nMask ) );
		SIRRenderFrameResource& rResource = m_szResources[i];
		if ( !rResource.needsLease() ) {
			continue;
		}
		leases[i] = SIRResourceLease( rGraph, rResource.m_resource, rResource.m_pType, rResource.m_bImportWrite );
		if ( !leases[i] ) {
			bSuccess = false;
			break;
		}
		rResource.m_nImported = rResource.m_pResolve( leases[i].getReadAddress() );
		if ( !rResource.m_nImported ) {
			bSuccess = false;
			break;
		}
		bool bInserted = false;
		if ( !nativeKeys.insert( rResource.m_nImported, &bInserted ) || !bInserted ) {
			bSuccess = false;
			break;
		}
	}
	if ( !bSuccess ) {
		for ( uint16_t i = 0; i < m_nResources; ++i ) {
			leases[i].reset();
			if ( m_szResources[i].m_resource ) {
				m_szResources[i].m_nImported = 0;
			}
		}
		return false;
	}
	m_pResourceGraph = &rGraph;
	return true;
}

bool SIRRenderFrameGraph::isReadyForRecording( SIRSpan<const SIRResourceLease> leases ) const noexcept
{
	if ( !m_bCompiled || m_bCompileFailed || m_bExecuted ) {
		return false;
	}
	if ( m_resourceKeys.empty() ) {
		return true;
	}
	for ( uint64_t nMask = m_nImportedMask; nMask; nMask &= nMask - 1 ) {
		const uint16_t i = uint16_t( SIRBitOps::firstBit( nMask ) );
		const SIRRenderFrameResource& rResource = m_szResources[i];
		if ( !rResource.needsLease() ) {
			continue;
		}
		if ( !m_pResourceGraph || leases.size() != m_nResources || !rResource.m_nImported ) {
			return false;
		}
		if ( !leases[i].matches( *m_pResourceGraph, rResource.m_resource, rResource.m_bImportWrite ) ) {
			return false;
		}
	}
	return true;
}

SIRRenderFrameHandle SIRRenderFrameGraph::create( const SIRRenderFrameResourceDesc& rDesc, uint32_t nUsage ) noexcept
{
	if ( m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES || m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !rDesc.m_nBytes || !rDesc.m_nAlignment || ( rDesc.m_nAlignment & ( rDesc.m_nAlignment - 1 ) ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !canAccess( m_nResources, nUsage ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}

	const uint16_t iResource = m_nResources++;
	const SIRRenderFrameHandle handle = m_nVersions++;
	SIRRenderFrameResource& rResource = m_szResources[iResource];
	rResource = {};
	rResource.m_iPhysical = iResource;
	m_szAccessPasses[iResource] = 0;
	m_szReadPasses[iResource] = 0;
	rResource.m_desc = rDesc;
	rResource.m_iCurrent = handle;
	m_szVersions[handle] = { iResource, uint16_t( m_nPasses - 1 ) };
	addAccess( handle, nUsage, SIRRenderFrameAccessMode::Write );
	return handle;
}

bool SIRRenderFrameGraph::isCurrent( SIRRenderFrameHandle handle ) const noexcept
{
	return handle < m_nVersions && m_szResources[m_szVersions[handle].m_iResource].m_iCurrent == handle;
}

bool SIRRenderFrameGraph::hasContents( SIRRenderFrameHandle handle ) const noexcept
{
	const Version& rVersion = m_szVersions[handle];
	const SIRRenderFrameResource& rResource = m_szResources[rVersion.m_iResource];
	return rVersion.m_iProducer != SIR_RENDER_FRAME_INVALID || ( rResource.isImported() && rResource.m_eImportMode != SIRRenderFrameImportMode::WriteDiscard );
}

bool SIRRenderFrameGraph::canAccess( uint16_t iResource, uint32_t nUsage ) const noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !m_nPasses || !nUsage ) {
		return false;
	}
	if ( m_nAccesses == SIR_RENDER_FRAME_MAX_ACCESSES ) {
		return false;
	}
	if ( m_szTransfers[m_nPasses - 1].m_iSource != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	return ( m_nCurrentPassResources & ( uint64_t( 1 ) << iResource ) ) == 0;
}

void SIRRenderFrameGraph::addInput( SIRRenderFrameHandle handle ) noexcept
{
	const uint16_t iProducer = m_szVersions[handle].m_iProducer;
	if ( iProducer != SIR_RENDER_FRAME_INVALID ) {
		m_szPasses[m_nPasses - 1].m_nInputs |= uint32_t( 1 ) << iProducer;
	}
}

void SIRRenderFrameGraph::addAccess( SIRRenderFrameHandle handle, uint32_t nUsage, SIRRenderFrameAccessMode eMode ) noexcept
{
	const uint16_t iResource = m_szVersions[handle].m_iResource;
	const uint32_t nPassBit = uint32_t( 1 ) << ( m_nPasses - 1 );
	m_nCurrentPassResources |= uint64_t( 1 ) << iResource;
	m_szAccessPasses[iResource] |= nPassBit;
	m_szReadPasses[iResource] |= eMode == SIRRenderFrameAccessMode::Write ? 0 : nPassBit;
	m_szAccesses[m_nAccesses++] = { nUsage, handle, iResource, eMode, false, {} };
	++m_szPasses[m_nPasses - 1].m_nAccesses;
}

bool SIRRenderFrameGraph::read( SIRRenderFrameHandle handle, uint32_t nUsage ) noexcept
{
	if ( !isCurrent( handle ) || !hasContents( handle ) ) {
		return false;
	}
	if ( !canAccess( m_szVersions[handle].m_iResource, nUsage ) ) {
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
	const uint16_t iResource = m_szVersions[handle].m_iResource;
	if ( !canAccess( iResource, nUsage ) || m_szResources[iResource].m_bExported ||
		 m_szResources[iResource].m_eImportMode == SIRRenderFrameImportMode::ReadOnly ) {
		return SIR_RENDER_FRAME_INVALID;
	}

	if ( bPreserve ) {
		if ( !hasContents( handle ) ) {
			return SIR_RENDER_FRAME_INVALID;
		}
		addInput( handle );
	}
	const SIRRenderFrameHandle output = m_nVersions++;
	m_szVersions[output] = { iResource, uint16_t( m_nPasses - 1 ) };
	m_szResources[iResource].m_iCurrent = output;
	addAccess( output, nUsage, bPreserve ? SIRRenderFrameAccessMode::Modify : SIRRenderFrameAccessMode::Write );
	return output;
}

bool SIRRenderFrameGraph::exportResource( SIRRenderFrameHandle handle ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !isCurrent( handle ) || !hasContents( handle ) ) {
		return false;
	}
	const Version& rVersion = m_szVersions[handle];
	m_szResources[rVersion.m_iResource].m_bExported = true;
	if ( rVersion.m_iProducer != SIR_RENDER_FRAME_INVALID ) {
		m_nRoots |= uint32_t( 1 ) << rVersion.m_iProducer;
	}
	return true;
}

bool SIRRenderFrameGraph::compileLogical( void ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed ) {
		return false;
	}

	// Setup only references already declared versions. One reverse pass
	// therefore computes complete liveness, without a DFS or ready queue.
	for ( uint64_t nMask = m_nImportedMask; nMask; nMask &= nMask - 1 ) {
		const SIRRenderFrameResource& rResource = m_szResources[SIRBitOps::firstBit( nMask )];
		// Writes to imported storage are observable outside this graph.
		if ( rResource.m_iCurrent != SIR_RENDER_FRAME_INVALID ) {
			const uint16_t iProducer = m_szVersions[rResource.m_iCurrent].m_iProducer;
			if ( iProducer != SIR_RENDER_FRAME_INVALID ) {
				m_nRoots |= uint32_t( 1 ) << iProducer;
			}
		}
	}
	m_nLive = m_nRoots;
	// Visit only live nodes, in descending order; input bits are strictly earlier.
	uint32_t nPending = m_nLive;
	while ( nPending ) {
		const uint32_t iPass = SIRBitOps::lastBit32( nPending );
		nPending &= ~( uint32_t( 1 ) << iPass );
		const uint32_t nInputs = m_szPasses[iPass].m_nInputs;
		nPending |= nInputs & ~m_nLive;
		m_nLive |= nInputs;
	}

	for ( uint32_t nPasses = m_nLive; nPasses; nPasses &= nPasses - 1 ) {
		const uint16_t iPass = uint16_t( SIRBitOps::firstBit32( nPasses ) );
		const SIRRenderFramePass& rPass = m_szPasses[iPass];
		for ( uint16_t iAccess = 0; iAccess < rPass.m_nAccesses; ++iAccess ) {
			const SIRRenderFrameAccess& rAccess = m_szAccesses[rPass.m_iFirstAccess + iAccess];
			SIRRenderFrameResource& rResource = m_szResources[rAccess.m_iResource];
			if ( rResource.m_iFirst == SIR_RENDER_FRAME_INVALID ) {
				rResource.m_iFirst = iPass;
			}
			rResource.m_iLast = iPass;
			rResource.m_nUsage |= rAccess.m_nUsage;
			if ( rResource.m_resource && rAccess.m_eMode != SIRRenderFrameAccessMode::Read ) {
				rResource.m_bImportWrite = true;
			}
		}
	}
	return true;
}

static bool compatibleSlot( const SIRRenderFrameSlot& rSlot, const SIRRenderFrameResource& rResource ) noexcept
{
	const SIRRenderFrameTextureDesc& rA = rSlot.m_texture;
	const SIRRenderFrameTextureDesc& rB = rResource.m_texture;
	if ( !rA.m_nFormat && !rB.m_nFormat ) {
		return true;
	}
	return rA.m_nFormat == rB.m_nFormat && rA.m_nWidth == rB.m_nWidth && rA.m_nHeight == rB.m_nHeight && rA.m_nLayers == rB.m_nLayers &&
		rA.m_nMipLevels == rB.m_nMipLevels && rA.m_nSamples == rB.m_nSamples && rA.m_eAspect == rB.m_eAspect && rSlot.m_nUsage == rResource.m_nUsage;
}

void SIRRenderFrameGraph::assignSlots( void ) noexcept
{
	// First-use order is deterministic. Reuse only a matching allocation
	// whose entire logical resource lifetime ended in an earlier pass.
	// A backend must still issue real GPU aliasing/state barriers.
	for ( uint16_t iResource = 0; iResource < m_nResources; ++iResource ) {
		SIRRenderFrameResource& rResource = m_szResources[iResource];
		if ( rResource.m_bExported && rResource.m_iFirst != SIR_RENDER_FRAME_INVALID ) {
			rResource.m_iLast = m_nPasses;
		}
	}
	uint16_t szFirst[SIR_RENDER_FRAME_MAX_PASSES];
	uint16_t szNext[SIR_RENDER_FRAME_MAX_RESOURCES];
	for ( uint16_t i = 0; i < m_nPasses; ++i ) {
		szFirst[i] = SIR_RENDER_FRAME_INVALID;
	}
	// Compile first-use buckets once; do not scan all resources per pass.
	for ( uint16_t i = m_nResources; i != 0; ) {
		--i;
		const SIRRenderFrameResource& rResource = m_szResources[i];
		if ( rResource.m_iFirst >= m_nPasses || rResource.isImported() || rResource.m_iPhysical != i ) {
			continue;
		}
		szNext[i] = szFirst[rResource.m_iFirst];
		szFirst[rResource.m_iFirst] = i;
	}
	uint64_t szAvailableAt[SIR_RENDER_FRAME_MAX_PASSES + 1]{};
	uint64_t nAvailable = 0;
	for ( uint16_t iPass = 0; iPass < m_nPasses; ++iPass ) {
		nAvailable |= szAvailableAt[iPass];
		for ( uint16_t iResource = szFirst[iPass]; iResource != SIR_RENDER_FRAME_INVALID; iResource = szNext[iResource] ) {
			SIRRenderFrameResource& rResource = m_szResources[iResource];
			uint16_t iSlot = m_nSlots;
			const bool bAsync = ( m_nAsyncResources & ( uint64_t( 1 ) << iResource ) ) != 0;
			if ( rResource.m_desc.m_nCompatibilityKey && !bAsync ) {
				for ( uint64_t nCandidates = nAvailable; nCandidates; nCandidates &= nCandidates - 1 ) {
					const uint16_t iCandidate = uint16_t( SIRBitOps::firstBit( nCandidates ) );
					const SIRRenderFrameSlot& rSlot = m_szSlots[iCandidate];
					const bool bSameSize = rSlot.m_desc.m_nBytes == rResource.m_desc.m_nBytes && rSlot.m_desc.m_nAlignment == rResource.m_desc.m_nAlignment;
					if ( bSameSize && rSlot.m_desc.m_nCompatibilityKey == rResource.m_desc.m_nCompatibilityKey && compatibleSlot( rSlot, rResource ) ) {
						iSlot = iCandidate;
						break;
					}
				}
			}
			if ( iSlot == m_nSlots ) {
				m_szSlots[m_nSlots++] = { rResource.m_desc, 0, rResource.m_iLast, rResource.m_texture, rResource.m_iFirst };
			}
			SIRRenderFrameSlot& rSlot = m_szSlots[iSlot];
			rSlot.m_iLast = rResource.m_iLast;
			rSlot.m_nUsage |= rResource.m_nUsage;
			rResource.m_iSlot = iSlot;
			const uint64_t nBit = uint64_t( 1 ) << iSlot;
			nAvailable &= ~nBit;
			if ( rResource.m_iLast < m_nPasses ) {
				szAvailableAt[rResource.m_iLast + 1] |= nBit;
			}
		}
	}
	for ( uint16_t i = 0; i < m_nResources; ++i ) {
		m_szResources[i].m_iSlot = m_szResources[m_szResources[i].m_iPhysical].m_iSlot;
	}
}

uint32_t SIRRenderFrameGraph::liveMask( void ) const noexcept
{
	return m_nLive;
}

const SIRRenderFrameResource *SIRRenderFrameGraph::resource( SIRRenderFrameHandle handle ) const noexcept
{
	if ( !m_bCompiled || m_bCompileFailed || !isCurrent( handle ) ) {
		return nullptr;
	}
	return &m_szResources[m_szVersions[handle].m_iResource];
}

SIRSpan<const SIRRenderFrameResource> SIRRenderFrameGraph::resources( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameResource>( m_szResources, m_nResources );
}

SIRSpan<const SIRRenderFrameSlot> SIRRenderFrameGraph::slots( void ) const noexcept
{
	return SIRSpan<const SIRRenderFrameSlot>( m_szSlots, m_nSlots );
}

static bool validTexture( const SIRRenderFrameTextureDesc& rTexture ) noexcept
{
	if ( !rTexture.m_nFormat || !rTexture.m_nWidth || !rTexture.m_nHeight ) {
		return false;
	}
	if ( !rTexture.m_nLayers || !rTexture.m_nMipLevels || !rTexture.m_nSamples ) {
		return false;
	}
	if ( rTexture.m_nSamples & ( rTexture.m_nSamples - 1 ) ) {
		return false;
	}
	const uint32_t nExtent = rTexture.m_nWidth > rTexture.m_nHeight ? rTexture.m_nWidth : rTexture.m_nHeight;
	const uint32_t nMips = SIRBitOps::lastBit32( nExtent ) + 1;
	if ( rTexture.m_nMipLevels > nMips || ( rTexture.m_nSamples > 1 && rTexture.m_nMipLevels != 1 ) ) {
		return false;
	}
	return rTexture.m_eAspect == SIRRenderFrameAspect::Color || rTexture.m_eAspect == SIRRenderFrameAspect::Depth ||
		rTexture.m_eAspect == SIRRenderFrameAspect::Stencil || rTexture.m_eAspect == SIRRenderFrameAspect::DepthStencil;
}

static bool validRange( const SIRRenderFrameTextureDesc& rTexture, const SIRRenderFrameSubresource& rRange ) noexcept
{
	return rTexture.m_nFormat && rRange.m_iMip < rTexture.m_nMipLevels && rRange.m_iLayer < rTexture.m_nLayers;
}

static bool wholeTexture( const SIRRenderFrameTextureDesc& rTexture ) noexcept
{
	return rTexture.m_nMipLevels == 1 && rTexture.m_nLayers == 1;
}

SIRRenderFrameHandle SIRRenderFrameGraph::declareTexture( const SIRRenderFrameResourceDesc& rAllocation, const SIRRenderFrameTextureDesc& rTexture ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !validTexture( rTexture ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !rAllocation.m_nBytes || !rAllocation.m_nAlignment || ( rAllocation.m_nAlignment & ( rAllocation.m_nAlignment - 1 ) ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_nResources == SIR_RENDER_FRAME_MAX_RESOURCES || m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const uint16_t iResource = m_nResources++;
	const SIRRenderFrameHandle handle = m_nVersions++;
	SIRRenderFrameResource& rResource = m_szResources[iResource];
	rResource = {};
	rResource.m_iPhysical = iResource;
	m_szAccessPasses[iResource] = 0;
	m_szReadPasses[iResource] = 0;
	rResource.m_desc = rAllocation;
	rResource.m_texture = rTexture;
	m_nTextureMask |= uint64_t( 1 ) << iResource;
	rResource.m_iCurrent = handle;
	m_szVersions[handle] = { iResource, SIR_RENDER_FRAME_INVALID };
	return handle;
}

bool SIRRenderFrameGraph::describeImportedTexture( SIRRenderFrameHandle handle, const SIRRenderFrameTextureDesc& rTexture ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !isCurrent( handle ) ) {
		return false;
	}
	SIRRenderFrameResource& rResource = m_szResources[m_szVersions[handle].m_iResource];
	if ( !rResource.isImported() || rResource.m_texture.m_nFormat || !validTexture( rTexture ) ) {
		return false;
	}
	if ( m_szAccessPasses[m_szVersions[handle].m_iResource] ) {
		return false;
	}
	rResource.m_texture = rTexture;
	m_nTextureMask |= uint64_t( 1 ) << m_szVersions[handle].m_iResource;
	return true;
}

bool SIRRenderFrameGraph::readTexture( SIRRenderFrameHandle handle, SIRRenderFrameUsage eUsage ) noexcept
{
	if ( !isCurrent( handle ) || !m_szResources[m_szVersions[handle].m_iResource].m_texture.m_nFormat ) {
		return false;
	}
	if ( eUsage != SIRRenderFrameUsage::ShaderRead && eUsage != SIRRenderFrameUsage::StorageRead ) {
		return false;
	}
	return read( handle, uint32_t( eUsage ) );
}

SIRRenderFrameHandle SIRRenderFrameGraph::writeTexture( SIRRenderFrameHandle handle, bool bPreserve ) noexcept
{
	if ( !isCurrent( handle ) || !m_szResources[m_szVersions[handle].m_iResource].m_texture.m_nFormat ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	return write( handle, uint32_t( SIRRenderFrameUsage::StorageWrite ), bPreserve );
}

SIRRenderFrameHandle SIRRenderFrameGraph::writeAttachment( SIRRenderFrameHandle handle, const SIRRenderFrameAttachment& rAttachment ) noexcept
{
	if ( !isCurrent( handle ) || rAttachment.m_eLoad > SIRRenderFrameLoad::Preserve ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const SIRRenderFrameTextureDesc& rTexture = m_szResources[m_szVersions[handle].m_iResource].m_texture;
	if ( !validRange( rTexture, rAttachment.m_range ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const bool bPreserve = rAttachment.m_eLoad == SIRRenderFrameLoad::Preserve || !wholeTexture( rTexture );
	const uint32_t nUsage = uint32_t(
		rTexture.m_eAspect == SIRRenderFrameAspect::Color ? SIRRenderFrameUsage::ColorAttachment : SIRRenderFrameUsage::DepthAttachment
	);
	const SIRRenderFrameHandle output = write( handle, nUsage, bPreserve );
	if ( output != SIR_RENDER_FRAME_INVALID ) {
		m_szAccesses[m_nAccesses - 1].m_bAttachment = true;
		m_szAccesses[m_nAccesses - 1].m_attachment = rAttachment;
	}
	return output;
}

// Generated passes have no user recording callback. This sentinel fails if
// an executor accidentally treats a transfer as a user pass.
static bool generatedTransfer( const SIRRenderFrameContext&, void * ) noexcept
{
	return false;
}

SIRRenderFrameHandle SIRRenderFrameGraph::addTransfer(
	SIRRenderFrameHandle source,
	SIRRenderFrameHandle destination,
	const SIRRenderFrameTransferDesc& rTransfer
) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !isCurrent( source ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !isCurrent( destination ) || !hasContents( source ) || source == destination ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( m_nPasses == SIR_RENDER_FRAME_MAX_PASSES || m_nVersions == SIR_RENDER_FRAME_MAX_VERSIONS || m_nAccesses > SIR_RENDER_FRAME_MAX_ACCESSES - 2 ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const uint16_t iSource = m_szVersions[source].m_iResource;
	const uint16_t iDestination = m_szVersions[destination].m_iResource;
	const SIRRenderFrameResource& rDestination = m_szResources[iDestination];
	if ( iSource == iDestination || rDestination.m_bExported || rDestination.m_eImportMode == SIRRenderFrameImportMode::ReadOnly ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( !validRange( m_szResources[iSource].m_texture, rTransfer.m_source ) || !validRange( rDestination.m_texture, rTransfer.m_destination ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	if ( rTransfer.m_eOperation > SIRRenderFrameTransfer::GenerateMipmaps || rTransfer.m_eFilter > SIRRenderFrameFilter::Linear ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const bool bGenerate = rTransfer.m_eOperation == SIRRenderFrameTransfer::GenerateMipmaps;
	const bool bPreserve = !wholeTexture( rDestination.m_texture ) && !bGenerate;
	if ( bPreserve && !hasContents( destination ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	const uint16_t iPass = m_nPasses;
	if ( !addPass( "Transfer", generatedTransfer, nullptr ) ) {
		return SIR_RENDER_FRAME_INVALID;
	}
	// Preflight above guarantees both declarations succeed; no partial setup.
	if ( !read( source, uint32_t( SIRRenderFrameUsage::TransferSource ) ) ) {
		m_bCompileFailed = true;
		return SIR_RENDER_FRAME_INVALID;
	}
	const SIRRenderFrameHandle output = write( destination, uint32_t( SIRRenderFrameUsage::TransferDestination ), bPreserve );
	if ( output == SIR_RENDER_FRAME_INVALID ) {
		m_bCompileFailed = true;
		return output;
	}
	m_szTransfers[iPass] = { rTransfer, iSource, iDestination, m_szVersions[source].m_iProducer, SIRRenderFrameTransferMethod::None };
	m_nTransferPasses |= uint32_t( 1 ) << iPass;
	return output;
}

bool SIRRenderFrameGraph::present( SIRRenderFrameHandle handle ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !isCurrent( handle ) ) {
		return false;
	}
	SIRRenderFrameResource& rResource = m_szResources[m_szVersions[handle].m_iResource];
	if ( !rResource.isImported() || !wholeTexture( rResource.m_texture ) || rResource.m_texture.m_nSamples != 1 ) {
		return false;
	}
	if ( rResource.m_texture.m_eAspect != SIRRenderFrameAspect::Color || rResource.m_eImportMode == SIRRenderFrameImportMode::ReadOnly ) {
		return false;
	}
	if ( !rResource.m_texture.m_nFormat || !exportResource( handle ) ) {
		return false;
	}
	rResource.m_bPresent = true;
	m_nPresentResources |= uint64_t( 1 ) << m_szVersions[handle].m_iResource;
	return true;
}

bool SIRRenderFrameGraph::setQueuePreference( SIRRenderFrameQueuePreference eQueue ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !m_nPasses ) {
		return false;
	}
	if ( eQueue > SIRRenderFrameQueuePreference::AsyncCompute || m_szTransfers[m_nPasses - 1].m_iSource != SIR_RENDER_FRAME_INVALID ) {
		return false;
	}
	m_szPasses[m_nPasses - 1].m_eQueue = eQueue;
	const uint32_t nBit = uint32_t( 1 ) << ( m_nPasses - 1 );
	m_nAsyncRequested &= ~nBit;
	if ( eQueue == SIRRenderFrameQueuePreference::AsyncCompute ) {
		m_nAsyncRequested |= nBit;
	}
	return true;
}

bool SIRRenderFrameGraph::beginRecording( SIRSpan<const SIRResourceLease> leases, SIRSpan<const SIRRenderFrameNativeBinding> bindings ) noexcept
{
	if ( !isReadyForRecording( leases ) ) {
		return false;
	}
	for ( uint16_t i = 0; i < m_nResources; ++i ) {
		const SIRRenderFrameResource& rResource = m_szResources[i];
		if ( rResource.m_iFirst == SIR_RENDER_FRAME_INVALID && !rResource.m_bPresent && !rResource.m_bExported ) {
			continue;
		}
		const SIRRenderFrameResource& rRoot = m_szResources[rResource.m_iPhysical];
		if ( rRoot.isImported() && bindings[i].m_nNative != rRoot.m_nImported ) {
			return false;
		}
	}
	m_bExecuted = true;
	return true;
}

bool SIRRenderFrameGraph::recordRange(
	SIRSpan<const SIRRenderFrameInstruction> instructions,
	SIRRenderFrameContext& rContext,
	SIRRenderFrameInstructionFunction pInstruction,
	void *pBackend
) noexcept
{
	for ( const SIRRenderFrameInstruction& rInstruction : instructions ) {
		if ( !pInstruction( *this, rInstruction, rContext.m_pCommands, pBackend ) ) {
			return false;
		}
		if ( rInstruction.m_eType != SIRRenderFrameInstructionType::ExecutePass ) {
			continue;
		}
		const SIRRenderFramePass& rPass = m_szPasses[rInstruction.m_iPass];
		rContext.m_accesses = SIRSpan<const SIRRenderFrameAccess>( m_szAccesses + rPass.m_iFirstAccess, rPass.m_nAccesses );
		rContext.m_iPass = rInstruction.m_iPass;
		if ( !rPass.m_pExecute( rContext, rPass.m_pData ) ) {
			return false;
		}
	}
	return true;
}

bool SIRRenderFrameGraph::execute(
	void *pCommands,
	SIRRenderFrameInstructionFunction pInstruction,
	void *pBackend,
	SIRSpan<const SIRRenderFrameNativeBinding> bindings,
	SIRSpan<const SIRResourceLease> leases
) noexcept
{
	if ( !pInstruction || bindings.size() != m_nResources || m_nAsyncPasses ) {
		return false;
	}
	if ( !beginRecording( leases, bindings ) ) {
		return false;
	}
	SIRRenderFrameContext context{ {}, resources(), slots(), pCommands, SIR_RENDER_FRAME_INVALID, bindings };
	return recordRange( instructions(), context, pInstruction, pBackend );
}

bool SIRRenderFrameGraph::executeQueued(
	SIRRenderFrameQueueBegin pBegin,
	SIRRenderFrameQueueEnd pEnd,
	SIRRenderFrameInstructionFunction pInstruction,
	void *pBackend,
	SIRSpan<const SIRRenderFrameNativeBinding> bindings,
	SIRSpan<const SIRResourceLease> leases
) noexcept
{
	if ( !pBegin || !pEnd || !pInstruction ) {
		return false;
	}
	if ( !m_nAsyncPasses || bindings.size() != m_nResources || !beginRecording( leases, bindings ) ) {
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
		const SIRSpan<const SIRRenderFrameInstruction> batch( m_szInstructions + rBatch.m_iFirstInstruction, rBatch.m_nInstructions );
		if ( !recordRange( batch, context, pInstruction, pBackend ) || !pEnd( *this, rBatch, pCommands, pBackend ) ) {
			return false;
		}
	}
	return true;
}
