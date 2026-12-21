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
	m_szAccessPasses[iResource] = 0;
	m_szReadPasses[iResource] = 0;
	rResource.m_desc = rAllocation;
	rResource.m_texture = rTexture;
	rResource.m_iCurrent = handle;
	m_szVersions[handle] = { iResource, SIR_RENDER_FRAME_INVALID };
	m_bTyped = true;
	return handle;
}

bool SIRRenderFrameGraph::describeImportedTexture( SIRRenderFrameHandle handle, const SIRRenderFrameTextureDesc& rTexture ) noexcept
{
	if ( m_bCompiled || m_bCompileFailed || !isCurrent( handle ) ) {
		return false;
	}
	SIRRenderFrameResource& rResource = m_szResources[m_szVersions[handle].m_iResource];
	if ( !rResource.m_nImported || rResource.m_texture.m_nFormat || !validTexture( rTexture ) ) {
		return false;
	}
	if ( m_szAccessPasses[m_szVersions[handle].m_iResource] ) {
		return false;
	}
	rResource.m_texture = rTexture;
	m_bTyped = true;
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
	const uint32_t nUsage =
		uint32_t( rTexture.m_eAspect == SIRRenderFrameAspect::Color ? SIRRenderFrameUsage::ColorAttachment : SIRRenderFrameUsage::DepthAttachment );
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
	if ( !rResource.m_nImported || !wholeTexture( rResource.m_texture ) || rResource.m_texture.m_nSamples != 1 ) {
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
	m_bTyped = true;
	return true;
}
