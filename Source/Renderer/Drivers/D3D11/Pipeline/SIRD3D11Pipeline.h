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

#ifndef __SIR_D3D11_PIPELINE_H__
#define __SIR_D3D11_PIPELINE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRD3D11Shared.h"
#include "../SIRD3D11Device.h"
#include <Renderer/RHI/SIRRenderPipeline.h>

class SIRD3D11Pipeline final : public SIRRenderPipeline
{
public:
	explicit SIRD3D11Pipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept;
	SIRD3D11Pipeline( const SIRD3D11Pipeline& ) noexcept = delete;
	SIRD3D11Pipeline( SIRD3D11Pipeline&& ) noexcept = delete;
	~SIRD3D11Pipeline() noexcept override = default;

	SIRD3D11Pipeline& operator=( const SIRD3D11Pipeline& ) noexcept = delete;
	SIRD3D11Pipeline& operator=( SIRD3D11Pipeline&& ) noexcept = delete;

	void bind( void ) noexcept override;

protected:
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_pRasterizerState;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_pDepthStencilState;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_pBlendState;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_pInputLayout;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_pSamplerState;
};

#endif // __SIR_D3D11_PIPELINE_H__
