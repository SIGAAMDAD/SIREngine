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

#ifndef __SIR_SIRRENDERFRAMEBUFFER_H__
#define __SIR_SIRRENDERFRAMEBUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include "SIRRenderColorAttachment.h"
#include "SIRRenderDepthStencilAttachment.h"
#include <Core/Containers/Sequences/SIRVector.h>

// Own identity records in the framebuffer; caller retains transitive graph access.
struct SIRRenderFramebufferCreateDesc
{
	SIRRenderFramebufferDesc description;
	SIRSpan<const SIRResourcePtr<SIRRenderColorAttachment>> colors;
	SIRSpan<const SIRResourcePtr<SIRRenderDepthStencilAttachment>> depthStencil; // Empty or one.
};

class SIRRenderFramebuffer : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderFramebufferCreateDesc& rDesc ) noexcept;

	const SIRRenderTargetLayout& getTargetLayout( void ) const noexcept
	{
		return m_Description.targets;
	}

	bool matchesTargetLayout( const SIRRenderTargetLayout& rLayout ) const noexcept;
	bool containsRenderArea( const SIRRenderRect& rArea ) const noexcept;
	SIRRenderResult validateRenderPass( const SIRRenderRenderPassDesc& rDesc ) const noexcept;

	SIRRenderFramebufferDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

	uint32_t getWidth( void ) const noexcept
	{
		return m_Description.nWidth;
	}

	uint32_t getHeight( void ) const noexcept
	{
		return m_Description.nHeight;
	}

	uint32_t getSamples( void ) const noexcept
	{
		return m_Description.targets.samples.nCount;
	}

	uint32_t getLayerCount( void ) const noexcept
	{
		return m_Description.nLayerCount;
	}

	uint32_t getColorAttachmentCount( void ) const noexcept
	{
		return m_Colors.size();
	}

	SIRSpan<const SIRResourcePtr<SIRRenderColorAttachment>> getColorAttachments( void ) const noexcept
	{
		return { m_Colors.data(), m_Colors.size() };
	}

	const SIRResourcePtr<SIRRenderDepthStencilAttachment>& getDepthStencilAttachment( void ) const noexcept
	{
		return m_pDepth;
	}

	bool hasDepthStencilAttachment( void ) const noexcept
	{
		return m_bHasDepth;
	}

	bool matchesColorAttachment( uint32_t nIndex, const SIRRenderColorAttachment& rAttachment ) const noexcept;
	bool matchesDepthStencilAttachment( const SIRRenderDepthStencilAttachment& rAttachment ) const noexcept;

protected:
	SIRRenderFramebuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderFramebufferCreateDesc& rDesc ) noexcept;

private:
	SIRRenderFramebufferDesc m_Description;
	SIRVector<SIRRenderFormat> m_Formats;
	SIRVector<SIRResourcePtr<SIRRenderColorAttachment>> m_Colors;
	SIRResourcePtr<SIRRenderDepthStencilAttachment> m_pDepth;
	bool m_bHasDepth{};
};

#endif // __SIR_SIRRENDERFRAMEBUFFER_H__
