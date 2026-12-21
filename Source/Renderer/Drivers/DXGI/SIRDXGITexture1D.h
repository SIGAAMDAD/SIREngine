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

#ifndef __SIR_DXGI_TEXTURE1D_H__
#define __SIR_DXGI_TEXTURE1D_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDXGIShared.h"
#include <Renderer/RHI/SIRRenderTexture1D.h>

template<typename TTraits>
class SIRDXGITexture1D : public SIRRenderTexture1D
{
public:
	explicit SIRDXGITexture1D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept;
	SIRDXGITexture1D( const SIRDXGITexture1D& ) noexcept = delete;
	SIRDXGITexture1D( SIRDXGITexture1D&& ) noexcept = delete;
	~SIRDXGITexture1D() noexcept override = default;

	SIRDXGITexture1D& operator=( const SIRDXGITexture1D& ) noexcept = delete;
	SIRDXGITexture1D& operator=( SIRDXGITexture1D&& ) noexcept = delete;

protected:
	Microsoft::WRL::ComPtr<typename TTraits::Texture1D> m_pTexture;
};

#endif // __SIR_DXGI_TEXTURE1D_H__
