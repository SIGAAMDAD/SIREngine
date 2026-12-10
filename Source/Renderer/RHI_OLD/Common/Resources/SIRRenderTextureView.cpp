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

#include "SIRRenderTextureView.h"

SIRRenderResult SIRRenderTextureView::validateDescription( const SIRRenderTextureViewDesc& rDesc ) noexcept
{
	if ( !rDesc.subresources.nMipCount || !rDesc.subresources.nLayerCount || rDesc.subresources.eAspects == SIRRenderTextureAspect::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eUsage == SIRRenderTextureUsage::None || ( rDesc.eUsage & ~SIR_RENDER_VALID_TEXTURE_USAGE ) != SIRRenderTextureUsage::None ||
		 rDesc.eDimension > SIRRenderTextureViewDimension::Texture2DMSArray ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.subresources.nBaseMip > UINT32_MAX - rDesc.subresources.nMipCount ||
		 rDesc.subresources.nBaseLayer > UINT32_MAX - rDesc.subresources.nLayerCount || rDesc.nFirstDepthSlice > UINT32_MAX - rDesc.nDepthSliceCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.nFirstDepthSlice && !rDesc.nDepthSliceCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( uint32_t i = 0; i < 4; ++i ) {
		if ( rDesc.szSwizzle[i] > SIRRenderTextureSwizzle::Alpha ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	return SIRRenderResult::Success;
}

SIRRenderFormat SIRRenderTextureView::getEffectiveFormat( const SIRRenderTexture& rTexture ) const noexcept
{
	return m_Description.eFormat == SIRRenderFormat::Unknown ? rTexture.getFormat() : m_Description.eFormat;
}

SIRRenderResult SIRRenderTextureView::validateAgainst( const SIRRenderTexture& rTexture ) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rTexture );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	if ( !rTexture.containsSubresources( m_Description.subresources ) || !rTexture.hasUsage( m_Description.eUsage ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderTextureAspect eAspects = SIRRenderTexture::getFormatAspects( getEffectiveFormat( rTexture ) );
	if ( eAspects == SIRRenderTextureAspect::None ) {
		return SIRRenderResult::IncompatibleFormat;
	}
	if ( m_Description.nDepthSliceCount ) {
		if ( rTexture.getDimension() != SIRRenderTextureDimension::Texture3D || m_Description.subresources.nMipCount != 1 ) {
			return SIRRenderResult::InvalidArgument;
		}
		SIRRenderTextureExtent extent{};
		if ( rTexture.getMipExtent( m_Description.subresources.nBaseMip, extent ) != SIRRenderResult::Success ||
			 !SIRRenderBufferRange{ m_Description.nFirstDepthSlice, m_Description.nDepthSliceCount }.fits( extent.nDepth ) ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	// Native format reinterpretation, dimension aliases and view alignment remain native checks.
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTextureView::getExtent( const SIRRenderTexture& rTexture, uint32_t nRelativeMip, SIRRenderTextureExtent& rExtent ) const noexcept
{
	const SIRRenderResult eResult = validateAgainst( rTexture );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( nRelativeMip >= m_Description.subresources.nMipCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderTextureExtent extent{};
	const SIRRenderResult eExtent = rTexture.getMipExtent( m_Description.subresources.nBaseMip + nRelativeMip, extent );
	if ( eExtent != SIRRenderResult::Success ) {
		return eExtent;
	}
	if ( m_Description.nDepthSliceCount ) {
		extent.nDepth = m_Description.nDepthSliceCount;
	}
	rExtent = extent;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTextureView::translateRange( const SIRRenderSubresourceRange& rRelative, SIRRenderSubresourceRange& rAbsolute ) const noexcept
{
	const SIRRenderSubresourceRange& rView = m_Description.subresources;
	if ( !hasValidMetadata() || !rRelative.nMipCount || !rRelative.nLayerCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRelative.eAspects == SIRRenderTextureAspect::None || ( rRelative.eAspects & rView.eAspects ) != rRelative.eAspects ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !SIRRenderBufferRange{ rRelative.nBaseMip, rRelative.nMipCount }.fits( rView.nMipCount ) ||
		 !SIRRenderBufferRange{ rRelative.nBaseLayer, rRelative.nLayerCount }.fits( rView.nLayerCount ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	rAbsolute = {
		rView.nBaseMip + rRelative.nBaseMip, rRelative.nMipCount, rRelative.eAspects, rView.nBaseLayer + rRelative.nBaseLayer, rRelative.nLayerCount };
	return SIRRenderResult::Success;
}
