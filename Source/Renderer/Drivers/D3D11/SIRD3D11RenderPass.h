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

#include <Core/SIRPCH.h>
#include <d3d11.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include <Renderer/RHI/SIRRenderRenderPass.h>
#include "SIRD3D11ColorAttachment.h"

class SIRD3D11RenderPass final : public SIRRenderRenderPass
{
public:
	explicit SIRD3D11RenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& desc ) noexcept;
	~SIRD3D11RenderPass() noexcept override = default;

	virtual void beginRender( void ) noexcept override;
	virtual void endRender( void ) noexcept override;

protected:
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pRtv;
};

#endif // __SIR_D3D11_RENDER_PASS_H__
