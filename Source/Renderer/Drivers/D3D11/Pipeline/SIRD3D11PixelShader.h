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

#ifndef __SIR_D3D11_PIXEL_SHADER_H__
#define __SIR_D3D11_PIXEL_SHADER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shader.h"
#include "SIRD3D11Traits.h"
#include <Renderer/Drivers/DirectX/SIRDirectXPixelShader.h>

class SIRD3D11PixelShader final : public SIRDirectXPixelShader<SIRD3D11Traits::PixelShader>
{
public:
	explicit SIRD3D11PixelShader( const SIRD3D11Device& dxDevice ) noexcept;
	SIRD3D11PixelShader( const SIRD3D11PixelShader& ) noexcept = delete;
	SIRD3D11PixelShader( SIRD3D11PixelShader&& ) noexcept = delete;

	void bind( void ) const noexcept override;
};

#endif // __SIR_D3D11_PIXEL_SHADER_H__
