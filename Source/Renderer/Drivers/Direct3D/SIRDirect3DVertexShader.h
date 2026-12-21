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

#ifndef __SIR_DIRECT3D_VERTEX_SHADER_H__
#define __SIR_DIRECT3D_VERTEX_SHADER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDirect3DResource.h"
#include <Renderer/RHI/Pipeline/SIRRenderVertexShader.h>

template<typename TVertexShader>
class SIRDirect3DVertexShader : public SIRRenderVertexShader, public SIRDirect3DResource<TVertexShader>
{
public:
	SIRDirect3DVertexShader( const SIRDirect3DVertexShader& ) noexcept = delete;
	SIRDirect3DVertexShader( SIRDirect3DVertexShader&& ) noexcept = delete;
	~SIRDirect3DVertexShader() noexcept override = default;

	SIRDirect3DVertexShader& operator=( const SIRDirect3DVertexShader& ) noexcept = delete;
	SIRDirect3DVertexShader& operator=( SIRDirect3DVertexShader&& ) noexcept = delete;

protected:
	explicit SIRDirect3DVertexShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderDesc& rDesc ) noexcept
		: SIRRenderVertexShader( pDevice, rDesc )
	{
	}
};

#endif // __SIR_DIRECT3D_VERTEX_SHADER_H__
