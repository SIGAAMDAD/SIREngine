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

#include "SIRRenderFramebuffer.h"
#include "../Types/SIRRenderExtensionValidation.h"

SIRRenderFramebuffer::SIRRenderFramebuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderFramebufferCreateDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  m_Description( rDesc.description ),
	  m_Formats( getHostAllocator() ),
	  m_Colors( getHostAllocator() )
{
	m_Description.targets.extensions = {};
	m_Description.targets.colorFormats = {};
	if ( validateDescription( rDesc ) != SIRRenderResult::Success ) {
		invalidateMetadata();
		return;
	}
	const size_t nCount = rDesc.colors.getSize();
	if ( nCount ) {
		if ( m_Formats.tryAssignRange( rDesc.description.targets.colorFormats.getData(), static_cast<uint32_t>( nCount ) ) !=
				 SIRContainerResult::SIR_CONTAINER_OK ||
			 m_Colors.tryAssignRange( rDesc.colors.getData(), static_cast<uint32_t>( nCount ) ) != SIRContainerResult::SIR_CONTAINER_OK ) {
			invalidateMetadata();
			return;
		}
	}
	if ( rDesc.depthStencil.getSize() ) {
		m_pDepth = rDesc.depthStencil[0];
		m_bHasDepth = true;
	}
	m_Description.targets.colorFormats = { m_Formats.data(), m_Formats.size() };
}

bool SIRRenderFramebuffer::matchesColorAttachment( uint32_t nIndex, const SIRRenderColorAttachment& rAttachment ) const noexcept
{
	if ( !hasValidMetadata() || nIndex >= m_Formats.size() || !isSameDevice( rAttachment ) ) {
		return false;
	}
	if ( !rAttachment.isValid() || rAttachment.getFormat() != m_Formats[nIndex] ) {
		return false;
	}
	return rAttachment.matchesExtent( getWidth(), getHeight(), getLayerCount(), m_Description.targets.samples );
}

bool SIRRenderFramebuffer::matchesDepthStencilAttachment( const SIRRenderDepthStencilAttachment& rAttachment ) const noexcept
{
	if ( !hasValidMetadata() || !m_bHasDepth || !isSameDevice( rAttachment ) ) {
		return false;
	}
	if ( !rAttachment.isValid() || rAttachment.getDepthFormat() != m_Description.targets.eDepthFormat ||
		 rAttachment.getStencilFormat() != m_Description.targets.eStencilFormat ) {
		return false;
	}
	return rAttachment.matchesExtent( getWidth(), getHeight(), getLayerCount(), m_Description.targets.samples );
}

static bool validFramebufferSpan( const void *pData, size_t nCount ) noexcept
{
	return nCount <= UINT32_MAX && ( pData || !nCount );
}

SIRRenderResult SIRRenderFramebuffer::validateDescription( const SIRRenderFramebufferCreateDesc& rDesc ) noexcept
{
	if ( !validFramebufferSpan( rDesc.colors.getData(), rDesc.colors.getSize() ) ||
		 !validFramebufferSpan( rDesc.depthStencil.getData(), rDesc.depthStencil.getSize() ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.colors.getSize() != rDesc.description.targets.colorFormats.getSize() || rDesc.depthStencil.getSize() > 1 ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rDesc.description.nWidth || !rDesc.description.nHeight || !rDesc.description.nLayerCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rDesc.description.targets.samples.nCount ||
		 !validFramebufferSpan( rDesc.description.targets.colorFormats.getData(), rDesc.description.targets.colorFormats.getSize() ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const bool bHasDepthStencil =
		rDesc.description.targets.eDepthFormat != SIRRenderFormat::Unknown || rDesc.description.targets.eStencilFormat != SIRRenderFormat::Unknown;
	if ( bHasDepthStencil != ( rDesc.depthStencil.getSize() == 1 ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rDesc.colors.getSize() && !bHasDepthStencil ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( size_t i = 0; i < rDesc.description.targets.colorFormats.getSize(); ++i ) {
		if ( SIRRenderTexture::getFormatAspects( rDesc.description.targets.colorFormats[i] ) != SIRRenderTextureAspect::Color ) {
			return SIRRenderResult::InvalidArgument;
		}
	}
	if ( bHasDepthStencil ) {
		const SIRRenderDepthStencilAttachmentInfo info{ rDesc.description.targets.eDepthFormat,
			rDesc.description.targets.eStencilFormat,
			rDesc.description.nWidth,
			rDesc.description.nHeight,
			rDesc.description.nLayerCount,
			rDesc.description.targets.samples };
		const SIRRenderResult eResult = SIRRenderDepthStencilAttachment::validateDescription( info );
		if ( eResult != SIRRenderResult::Success ) {
			return eResult;
		}
	}
	if ( rDesc.description.targets.samples.eMode > SIRRenderSampleMode::NonMaskable ) {
		return SIRRenderResult::InvalidArgument;
	}
	return sirValidateRenderExtensions( SIRRenderExtensionParent::TargetLayout, rDesc.description.targets.extensions );
}

bool SIRRenderFramebuffer::matchesTargetLayout( const SIRRenderTargetLayout& rLayout ) const noexcept
{
	if ( !hasValidMetadata() || rLayout.colorFormats.getSize() != m_Formats.size() ||
		 !validFramebufferSpan( rLayout.colorFormats.getData(), rLayout.colorFormats.getSize() ) ) {
		return false;
	}
	const SIRRenderTargetLayout& rTarget = m_Description.targets;
	if ( rLayout.eDepthFormat != rTarget.eDepthFormat || rLayout.eStencilFormat != rTarget.eStencilFormat || rLayout.nViewMask != rTarget.nViewMask ) {
		return false;
	}
	if ( !rTarget.samples.matches( rLayout.samples ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_Formats.size(); ++i ) {
		if ( rLayout.colorFormats[i] != m_Formats[i] ) {
			return false;
		}
	}
	return true;
}

bool SIRRenderFramebuffer::containsRenderArea( const SIRRenderRect& rArea ) const noexcept
{
	if ( !hasValidMetadata() || rArea.nX < 0 || rArea.nY < 0 ) {
		return false;
	}
	return SIRRenderBufferRange{ static_cast<uint64_t>( rArea.nX ), rArea.nWidth }.fits( getWidth() ) &&
		   SIRRenderBufferRange{ static_cast<uint64_t>( rArea.nY ), rArea.nHeight }.fits( getHeight() );
}

SIRRenderResult SIRRenderFramebuffer::validateRenderPass( const SIRRenderRenderPassDesc& rDesc ) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( rDesc.colors.getSize() != getColorAttachmentCount() || !validFramebufferSpan( rDesc.colors.getData(), rDesc.colors.getSize() ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.bUseRenderArea && ( !containsRenderArea( rDesc.renderArea ) || !rDesc.renderArea.nWidth || !rDesc.renderArea.nHeight ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eExtensions = sirValidateRenderExtensions( SIRRenderExtensionParent::RenderPassDesc, rDesc.extensions );
	if ( eExtensions != SIRRenderResult::Success ) {
		return eExtensions;
	}
	for ( size_t i = 0; i < rDesc.colors.getSize(); ++i ) {
		const SIRRenderColorAttachmentDesc& rColor = rDesc.colors[i];
		if ( rColor.eLoad > SIRRenderLoadOp::Discard || rColor.eStore > SIRRenderStoreOp::Discard ) {
			return SIRRenderResult::InvalidArgument;
		}
		const SIRRenderResult eColor = sirValidateRenderExtensions( SIRRenderExtensionParent::ColorAttachmentDesc, rColor.extensions );
		if ( eColor != SIRRenderResult::Success ) {
			return eColor;
		}
	}
	if ( m_bHasDepth ) {
		const SIRRenderDepthStencilAttachmentDesc& rDepth = rDesc.depthStencil;
		if ( rDepth.eDepthLoad > SIRRenderLoadOp::Discard || rDepth.eDepthStore > SIRRenderStoreOp::Discard ) {
			return SIRRenderResult::InvalidArgument;
		}
		if ( rDepth.eStencilLoad > SIRRenderLoadOp::Discard || rDepth.eStencilStore > SIRRenderStoreOp::Discard ) {
			return SIRRenderResult::InvalidArgument;
		}
		if ( m_Description.targets.eDepthFormat != SIRRenderFormat::Unknown && rDepth.eDepthLoad == SIRRenderLoadOp::Clear &&
			 !( rDepth.fClearDepth >= 0.0f && rDepth.fClearDepth <= 1.0f ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		return sirValidateRenderExtensions( SIRRenderExtensionParent::DepthStencilAttachmentDesc, rDepth.extensions );
	}
	return SIRRenderResult::Success;
}
