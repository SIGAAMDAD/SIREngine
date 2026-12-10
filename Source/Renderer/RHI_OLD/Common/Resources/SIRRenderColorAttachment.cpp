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

#include "SIRRenderColorAttachment.h"

SIRRenderResult SIRRenderColorAttachment::validateDescription( const SIRRenderColorAttachmentInfo& rDesc ) noexcept
{
	if ( !rDesc.nWidth || !rDesc.nHeight || !rDesc.nLayerCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rDesc.samples.nCount || rDesc.samples.eMode > SIRRenderSampleMode::NonMaskable ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( SIRRenderTexture::getFormatAspects( rDesc.eFormat ) != SIRRenderTextureAspect::Color ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	return SIRRenderResult::Success;
}

bool SIRRenderColorAttachment::matchesExtent( uint32_t nWidth, uint32_t nHeight, uint32_t nLayers, const SIRRenderSampleDesc& rSamples ) const noexcept
{
	if ( !hasValidMetadata() || getWidth() != nWidth || getHeight() != nHeight ) {
		return false;
	}
	return getLayerCount() == nLayers && getSamples().matches( rSamples );
}

SIRRenderResult SIRRenderColorAttachment::validateView( const SIRRenderTextureView& rView, const SIRRenderTexture& rTexture ) const noexcept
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
	if ( rView.getEffectiveFormat( rTexture ) != getFormat() || desc.subresources.eAspects != SIRRenderTextureAspect::Color ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	if ( ( desc.eUsage & SIRRenderTextureUsage::ColorAttachment ) == SIRRenderTextureUsage::None ) {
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
