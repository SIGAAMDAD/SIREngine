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

#include "SIRRenderDepthStencilAttachment.h"

SIRRenderResult SIRRenderDepthStencilAttachment::validateDescription( const SIRRenderDepthStencilAttachmentInfo& rDesc ) noexcept
{
	if ( !rDesc.nWidth || !rDesc.nHeight || !rDesc.nLayerCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rDesc.samples.nCount || rDesc.samples.eMode > SIRRenderSampleMode::NonMaskable ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eDepthFormat == SIRRenderFormat::Unknown && rDesc.eStencilFormat == SIRRenderFormat::Unknown ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eDepthFormat != SIRRenderFormat::Unknown &&
		 ( SIRRenderTexture::getFormatAspects( rDesc.eDepthFormat ) & SIRRenderTextureAspect::Depth ) == SIRRenderTextureAspect::None ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	if ( rDesc.eStencilFormat != SIRRenderFormat::Unknown &&
		 ( SIRRenderTexture::getFormatAspects( rDesc.eStencilFormat ) & SIRRenderTextureAspect::Stencil ) == SIRRenderTextureAspect::None ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	return SIRRenderResult::Success;
}

bool SIRRenderDepthStencilAttachment::matchesExtent( uint32_t nWidth, uint32_t nHeight, uint32_t nLayers, const SIRRenderSampleDesc& rSamples ) const noexcept
{
	if ( !hasValidMetadata() || getWidth() != nWidth || getHeight() != nHeight ) {
		return false;
	}
	return getLayerCount() == nLayers && getSamples().matches( rSamples );
}

SIRRenderResult SIRRenderDepthStencilAttachment::validateView( const SIRRenderTextureView& rView, const SIRRenderTexture& rTexture ) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rView );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	const SIRRenderResult eView = rView.validateAgainst( rTexture );
	if ( eView != SIRRenderResult::Success ) {
		return eView;
	}
	const SIRRenderTextureViewDesc desc = rView.getDescription();
	if ( desc.subresources.nMipCount != 1 ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderTextureAspect eRequired = SIRRenderTextureAspect::None;
	if ( getDepthFormat() != SIRRenderFormat::Unknown ) {
		eRequired = eRequired | SIRRenderTextureAspect::Depth;
	}
	if ( getStencilFormat() != SIRRenderFormat::Unknown ) {
		eRequired = eRequired | SIRRenderTextureAspect::Stencil;
	}
	if ( desc.subresources.eAspects != eRequired ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	// Native backend validates the exact depth/stencil plane formats, including packed formats.
	const SIRRenderFormat eFormat = rView.getEffectiveFormat( rTexture );
	if ( ( SIRRenderTexture::getFormatAspects( eFormat ) & eRequired ) != eRequired ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	if ( ( desc.eUsage & SIRRenderTextureUsage::DepthStencilAttachment ) == SIRRenderTextureUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderTextureExtent extent{};
	const SIRRenderResult eExtent = rView.getExtent( rTexture, 0, extent );
	if ( eExtent != SIRRenderResult::Success ) {
		return eExtent;
	}
	const uint32_t nLayers = rTexture.getDimension() == SIRRenderTextureDimension::Texture3D ? extent.nDepth : desc.subresources.nLayerCount;
	return matchesExtent( extent.nWidth, extent.nHeight, nLayers, rTexture.getSamples() ) ? SIRRenderResult::Success : SIRRenderResult::InvalidArgument;
}
