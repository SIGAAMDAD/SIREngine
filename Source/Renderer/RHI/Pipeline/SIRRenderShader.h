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

#ifndef __SIR_RENDER_SHADER_H__
#define __SIR_RENDER_SHADER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRRenderResource.h"
#include <Core/Strings/SIRStringView.h>
#include <Core/Containers/Views/SIRSpan.h>

class SIRRenderShader : public SIRRenderResource
{
public:
	SIRRenderShader( const SIRRenderShader& rOther ) noexcept;
	SIRRenderShader( SIRRenderShader&& ) noexcept;
	~SIRRenderShader() noexcept override = default;

	SIRRenderShader& operator=( const SIRRenderShader& rOther ) noexcept;
	SIRRenderShader& operator=( SIRRenderShader&& ) noexcept;

	SIR_NODISCARD virtual constexpr SIRRenderShaderStage getStage( void ) const noexcept = 0;

protected:
	explicit SIRRenderShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice )
	{
	}
};

#endif // __SIR_RENDER_SHADER_H__
