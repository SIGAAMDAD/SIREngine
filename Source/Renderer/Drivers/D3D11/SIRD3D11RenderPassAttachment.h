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

#ifndef __SIR_D3D11_RENDER_PASS_ATTACHMENT_H__
#define __SIR_D3D11_RENDER_PASS_ATTACHMENT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include "SIRD3D11Device.h"
#include <Renderer/RHI/SIRRenderRenderPassAttachment.h>

class SIRD3D11RenderPassAttachment final : public SIRRenderRenderPassAttachment
{
public:
	explicit SIRD3D11RenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rBaseDesc ) noexcept;
	~SIRD3D11RenderPassAttachment() noexcept override = default;

private:
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_pTexture;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pSrv;
};

#endif // __SIR_D3D11_RENDER_PASS_ATTACHMENT_H__
