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

#ifndef __SIR_D3D11_SHADER_H__
#define __SIR_D3D11_SHADER_H__

#include <Core/SIRPCH.h>
#include <wrl/client.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include "SIRD3D11Device.h"
#include <Renderer/RHI/SIRRenderResource.h>

template <typename TShader>
class SIRD3D11Shader : public SIRRenderResource
{
public:
	SIRD3D11Shader( const SIRD3D11Shader& ) noexcept = delete;
	SIRD3D11Shader( SIRD3D11Shader&& ) noexcept = delete;
	virtual ~SIRD3D11Shader() noexcept = default;

	virtual void bind( void ) const noexcept = 0;

protected:
	explicit SIRD3D11Shader( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: SIRRenderResource( pDevice )
	{
	}

	Microsoft::WRL::ComPtr<TShader> m_pShader;
};

#endif // __SIR_D3D11_SHADER_H__
