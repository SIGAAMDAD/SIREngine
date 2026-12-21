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

#ifndef __SIR_D3D11_RENDER_PASS_H__
#define __SIR_D3D11_RENDER_PASS_H__

#include "Renderer/RHI/SIRRenderTypes.h"
#include <Core/SIRPCH.h>
#include <d3d11.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include <Renderer/RHI/SIRRenderRenderPass.h>
#include "SIRD3D11RenderPassAttachment.h"

class SIRD3D11RenderPass final : public SIRRenderRenderPass
{
public:
	explicit SIRD3D11RenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& desc ) noexcept;
	~SIRD3D11RenderPass() noexcept override = default;

	SIRRenderResult beginRender( void ) noexcept override;
	SIRRenderResult clear( const SIRRenderBufferMask eMask ) noexcept override;
	SIRRenderResult blit( SIRResourceWritePtr<SIRRenderRenderPass>& pDest, const SIRRenderRect& rSrcRect, const SIRRenderRect& rDstRect ) noexcept override;
	SIRRenderResult endRender(
		SIRResourceWritePtr<SIRRenderRenderPass>& pResolve,
		const SIRRenderRect& rSrcRect,
		const SIRRenderRect& rDstRect
	) noexcept override;

private:
	SIRArray<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>, SIR_MAX_RENDERPASS_COLOR_ATTACHMENTS> m_szRtv;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_pDsv;
};

#endif // __SIR_D3D11_RENDER_PASS_H__
