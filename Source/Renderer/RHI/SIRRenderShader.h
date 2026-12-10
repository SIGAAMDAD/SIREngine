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

#include "Core/Platform/SIRCompiler.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include "SIRRenderTypes.h"
#include <Core/Strings/SIRStringView.h>
#include <Core/Containers/Views/SIRSpan.h>

struct SIRRenderShaderDesc
{
	const SIRStringView name;
	SIRRenderShaderStage eStage;
	SIRSpan<const uint8_t> code;
};

class SIRRenderShader : public SIRRenderResource
{
public:
	SIRRenderShader( const SIRRenderShader& rOther ) noexcept;
	SIRRenderShader( SIRRenderShader&& ) noexcept;
	virtual ~SIRRenderShader() noexcept;

	SIRRenderShader& operator=( const SIRRenderShader& rOther ) noexcept;
	SIRRenderShader& operator=( SIRRenderShader&& ) noexcept;

	SIRRenderShaderStage getStage( void ) const noexcept;

protected:
	explicit SIRRenderShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderShaderDesc& rDesc ) noexcept;

	using SIRRenderResource::SIRRenderResource;

	const SIRRenderShaderStage m_eStage;
};

SIR_FORCEINLINE SIRRenderShaderStage SIRRenderShader::getStage( void ) const noexcept
{
	return m_eStage;
}

#endif // __SIR_RENDER_SHADER_H__
