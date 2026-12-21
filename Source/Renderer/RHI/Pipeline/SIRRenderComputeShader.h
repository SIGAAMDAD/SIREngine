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

#ifndef __SIR_RENDER_COMPUTE_SHADER_H__
#define __SIR_RENDER_COMPUTE_SHADER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderShader.h"

class SIRRenderComputeShader : public SIRRenderShader
{
public:
	SIRRenderComputeShader( const SIRRenderComputeShader& ) noexcept = delete;
	SIRRenderComputeShader( SIRRenderComputeShader&& ) noexcept = delete;
	~SIRRenderComputeShader() noexcept override = default;

	SIRRenderComputeShader& operator=( const SIRRenderComputeShader& ) noexcept = delete;
	SIRRenderComputeShader& operator=( SIRRenderComputeShader&& ) noexcept = delete;

	SIR_NODISCARD constexpr SIRRenderShaderStage getStage( void ) const noexcept override;

protected:
	explicit SIRRenderComputeShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderDesc& rDesc ) noexcept;
};

SIR_FORCEINLINE constexpr SIRRenderShaderStage SIRRenderComputeShader::getStage( void ) const noexcept
{
	return SIRRenderShaderStage::Compute;
}

#endif // __SIR_RENDER_COMPUTE_SHADER_H__
