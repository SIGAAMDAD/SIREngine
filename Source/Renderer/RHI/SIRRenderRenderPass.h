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

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRArray.h>
#include "SIRRenderTypes.h"
#include "SIRRenderResource.h"

class SIRRenderRenderPass : public SIRRenderResource
{
public:
	static constexpr const size_t MAX_COLOR_ATTACHMENTS = 8;

	SIRRenderRenderPass( const SIRRenderRenderPass& rOther ) noexcept;
	SIRRenderRenderPass( SIRRenderRenderPass&& rOther ) noexcept;
	virtual ~SIRRenderRenderPass() noexcept = default;

	SIRRenderRenderPass& operator=( const SIRRenderRenderPass& rOther ) noexcept;
	SIRRenderRenderPass& operator=( SIRRenderRenderPass&& rOther ) noexcept;

	constexpr const SIRRenderRect& getSize( void ) const noexcept;
	constexpr uint32_t getColorAttachmentCount( void ) const noexcept;
	constexpr bool hasDepthStencilAttachment( void ) const noexcept;

	virtual SIRRenderResult beginRender( void ) noexcept = 0;
	virtual SIRRenderResult clear( const SIRRenderBufferMask eMask ) noexcept = 0;
	virtual SIRRenderResult blit( SIRResourceWritePtr<SIRRenderRenderPass>& pDest, const SIRRenderRect& rSrcRect, const SIRRenderRect& rDstRect ) noexcept = 0;
	virtual SIRRenderResult endRender( void ) noexcept = 0;

protected:
	explicit SIRRenderRenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& rDesc ) noexcept;

	SIRArray<SIRResourcePtr<SIRRenderRenderPassAttachment>, MAX_COLOR_ATTACHMENTS> m_szColorAttachments;
	uint32_t m_nColorAttachmentCount;

	SIRResourcePtr<SIRRenderRenderPassAttachment> m_pDepthStencilAttachment;

	const SIRRenderRect m_Size;
};

SIR_FORCEINLINE constexpr const SIRRenderRect& SIRRenderRenderPass::getSize( void ) const noexcept
{
	return m_Size;
}

#endif // __SIR_RENDER_RENDER_PASS_H__
