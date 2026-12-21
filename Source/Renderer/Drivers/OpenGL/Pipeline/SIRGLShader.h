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

#ifndef __SIR_GL_SHADER_H__
#define __SIR_GL_SHADER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRGLShared.h"
#include <Renderer/RHI/SIRRenderShader.h>
#include <Core/Diagnostics/Logging/SIRLogCategory.h>

class SIRGLShader final : public SIRRenderShader
{
public:
	explicit SIRGLShader( const SIRSharedPtr<SIRRenderDevice>& device, const SIRRenderShaderDesc& rDesc ) noexcept;
	SIRGLShader( const SIRGLShader& ) noexcept = delete;
	SIRGLShader( SIRGLShader&& ) noexcept = delete;
	~SIRGLShader() noexcept override;

	SIRGLShader& operator=( const SIRGLShader& ) noexcept = delete;
	SIRGLShader& operator=( SIRGLShader&& ) noexcept = delete;

private:
	GLuint m_hShaderID;
};

SIR_DECLARE_LOG_CATEGORY( LogGLShader, Debug, Debug );

#endif // __SIR_GL_SHADER_H__
