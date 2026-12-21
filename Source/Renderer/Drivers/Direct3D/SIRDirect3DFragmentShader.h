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

#ifndef __SIR_DIRECT3D_FRAGMENT_SHADER_H__
#define __SIR_DIRECT3D_FRAGMENT_SHADER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/Pipeline/SIRRenderFragmentShader.h>
#include "SIRDirect3DResource.h"

template<typename TFragmentShader>
class SIRDirect3DFragmentShader : public SIRRenderFragmentShader, public SIRDirectXResource<TFragmentShader>
{
public:
	SIRDirect3DFragmentShader( const SIRDirect3DFragmentShader& ) noexcept = delete;
	SIRDirect3DFragmentShader( SIRDirect3DFragmentShader&& ) noexcept = delete;
	~SIRDirect3DFragmentShader() noexcept override = default;

	SIRDirect3DFragmentShader& operator=( const SIRDirect3DFragmentShader& ) noexcept = delete;
	SIRDirect3DFragmentShader& operator=( SIRDirect3DFragmentShader&& ) noexcept = delete;

protected:
	explicit SIRDirect3DFragmentShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderDesc& rDesc ) noexcept
		: SIRRenderFragmentShader( pDevice, rDesc )
	{
	}
};

#endif // __SIR_DIRECT3D_FRAGMENT_SHADER_H__
