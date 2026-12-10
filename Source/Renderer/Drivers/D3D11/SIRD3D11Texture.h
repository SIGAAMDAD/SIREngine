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

#ifndef __SIR_D3D11_TEXTURE_H__
#define __SIR_D3D11_TEXTURE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderTexture.h>
#include "SIRD3D11Shared.h"

class SIRD3D11Texture final : public SIRRenderTexture
{
public:
	explicit SIRD3D11Texture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& desc ) noexcept;
	~SIRD3D11Texture() noexcept override = default;

private:
	void createTexture1D( const SIRRenderTextureDesc& rDesc ) noexcept;
	void createTexture2D( const SIRRenderTextureDesc& rDesc ) noexcept;
	void createTexture3D( const SIRRenderTextureDesc& rDesc ) noexcept;

	// D3D11 uses distinct interfaces for each texture dimensionality.
	Microsoft::WRL::ComPtr<ID3D11Resource> m_pTexture;

	// Shader resource view (always created for sampled usage)
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pSRV;

	// Lazily-created staging counterpart for exact CPU mapping on any dimension.
	Microsoft::WRL::ComPtr<ID3D11Resource> m_pStagingResource;
};

#endif // __SIR_D3D11_TEXTURE_H__
