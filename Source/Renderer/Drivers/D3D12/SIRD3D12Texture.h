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

#ifndef __SIR_D3D12_TEXTURE_H__
#define __SIR_D3D12_TEXTURE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D12Shared.h"
#include <Renderer/RHI/SIRRenderTexture.h>

class SIRD3D12Texture final : public SIRRenderTexture
{
public:
	explicit SIRD3D12Texture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept;
	~SIRD3D12Texture() noexcept override = default;

private:
	Microsoft::WRL::ComPtr<ID3D12Resource> m_pRtv;
};

#endif // __SIR_D3D12_TEXTURE_H__
