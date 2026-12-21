/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_RENDER_RENDER_PASS_H__
#define __SIR_RENDER_RENDER_PASS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Containers/Sequences/SIRArray.h>
#include "../SIRRenderTypes.h"
#include "../SIRRenderResource.h"

class SIRRenderRenderPass : public SIRRenderResource
{
public:
	SIRRenderRenderPass( const SIRRenderRenderPass& rOther ) noexcept;
	SIRRenderRenderPass( SIRRenderRenderPass&& rOther ) noexcept;
	~SIRRenderRenderPass() noexcept override = default;

	SIRRenderRenderPass& operator=( const SIRRenderRenderPass& rOther ) noexcept;
	SIRRenderRenderPass& operator=( SIRRenderRenderPass&& rOther ) noexcept;

	SIR_NODISCARD constexpr const SIRRenderRect& getSize( void ) const noexcept;
	SIR_NODISCARD constexpr bool hasDepthStencilAttachment( void ) const noexcept;
	SIR_NODISCARD constexpr uint32_t getColorAttachmentCount( void ) const noexcept;

	/**
	 * @brief
	 */
	virtual SIRRenderResult beginRender( void ) noexcept = 0;
	virtual SIRRenderResult clear( const SIRRenderBufferMask eMask ) noexcept = 0;
	virtual SIRRenderResult blit( SIRResourcePtr<SIRRenderRenderPass>& pResolve, const SIRRenderRect& rSrcRect, const SIRRenderRect& rDstRect ) noexcept = 0;
	virtual SIRRenderResult endRender(
		SIRResourcePtr<SIRRenderRenderPass>& pResolve,
		const SIRRenderRect& rSrcRect,
		const SIRRenderRect& rDstRect
	) noexcept = 0;

protected:
	explicit SIRRenderRenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_nColorAttachmentCount( rDesc.colorAttachments.size() ),
		  m_Size( { .fX = rDesc.viewport.fX, .fY = rDesc.viewport.fY, .fWidth = rDesc.viewport.fWidth, .fHeight = rDesc.viewport.fHeight } )
	{
	}

	SIRArray<SIRResourcePtr<SIRRenderRenderPassAttachment>, SIR_MAX_RENDERPASS_COLOR_ATTACHMENTS> m_szColorAttachments;
	const uint32_t m_nColorAttachmentCount;

	SIRResourcePtr<SIRRenderRenderPassAttachment> m_pDepthStencilAttachment;

	const SIRRenderRect m_Size;
};

SIR_FORCEINLINE constexpr uint32_t SIRRenderRenderPass::getColorAttachmentCount( void ) const noexcept
{
	return m_nColorAttachmentCount;
}

SIR_FORCEINLINE constexpr bool SIRRenderRenderPass::hasDepthStencilAttachment( void ) const noexcept
{
	return true;
}

SIR_FORCEINLINE constexpr const SIRRenderRect& SIRRenderRenderPass::getSize( void ) const noexcept
{
	return m_Size;
}

#endif // __SIR_RENDER_RENDER_PASS_H__
