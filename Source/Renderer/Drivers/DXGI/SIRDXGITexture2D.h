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

#ifndef __SIR_DXGI_TEXTURE2D_H__
#define __SIR_DXGI_TEXTURE2D_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDXGIShared.h"
#include <Renderer/RHI/SIRRenderTexture2D.h>

template<typename TTraits>
class SIRDXGITexture2D : public SIRRenderTexture2D
{
public:
	explicit SIRDXGITexture2D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept;
	SIRDXGITexture2D( const SIRDXGITexture2D& ) noexcept = delete;
	SIRDXGITexture2D( SIRDXGITexture2D&& ) noexcept = delete;
	~SIRDXGITexture2D() noexcept override = default;

	SIRDXGITexture2D& operator=( const SIRDXGITexture2D& ) noexcept = delete;
	SIRDXGITexture2D& operator=( SIRDXGITexture2D&& ) noexcept = delete;

protected:
	Microsoft::WRL::ComPtr<typename TTraits::Texture2D> m_pTexture;
};

#endif // __SIR_DXGI_TEXTURE2D_H__
