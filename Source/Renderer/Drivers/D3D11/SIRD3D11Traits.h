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

#ifndef __SIR_D3D11_TRAITS_H__
#define __SIR_D3D11_TRAITS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderTypes.h>
#include "../DXGI/SIRDXGITraits.h"
#include "SIRD3D11Shared.h"
#include "SIRD3D11Objects.h"
#include "SIRD3D11Descriptors.h"
#include "SIRD3D11Enumerations.h"

class SIRD3D11Device;

class SIRD3D11Traits final : public SIRDXGITraits<SIRD3D11Objects, SIRD3D11Enumerations>
{
public:
	SIR_NODISCARD static SIRRenderResult createBuffer(
		SIRD3D11Device& dxDevice,
		const SIRRenderBufferDesc& rDesc,
		Microsoft::WRL::ComPtr<Buffer>& pBuffer
	) noexcept;

	SIR_NODISCARD static SIRRenderResult createTexture1D(
		SIRD3D11Device& dxDevice,
		const SIRRenderTextureDesc& rDesc,
		Microsoft::WRL::ComPtr<Texture1D>& pTexture
	) noexcept;

	SIR_NODISCARD static SIRRenderResult createTexture2D(
		SIRD3D11Device& dxDevice,
		const SIRRenderTextureDesc& rDesc,
		Microsoft::WRL::ComPtr<Texture2D>& pTexture
	) noexcept;

	SIR_NODISCARD static SIRRenderResult createTexture3D(
		SIRD3D11Device& dxDevice,
		const SIRRenderTextureDesc& rDesc,
		Microsoft::WRL::ComPtr<Texture3D>& pTexture
	) noexcept;

	SIR_NODISCARD static SIRRenderResult createRenderTargetView(
		SIRD3D11Device& dxDevice,
		const SIRRenderRenderPassAttachmentDesc& rDesc,
		Microsoft::WRL::ComPtr<RenderTargetView>& pRtv
	) noexcept;

	SIR_NODISCARD static SIRRenderResult createDepthStencilView(
		SIRD3D11Device& dxDevice,
		const SIRRenderRenderPassAttachmentDesc& rDesc,
		Microsoft::WRL::ComPtr<DepthStencilView>& pDsv
	) noexcept;
};

#endif // __SIR_D3D11_TRAITS_H__
