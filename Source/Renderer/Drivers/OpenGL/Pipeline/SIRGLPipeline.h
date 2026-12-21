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

#ifndef __SIR_GL_PIPELINE_H__
#define __SIR_GL_PIPELINE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderPipeline.h>
#include <Core/Containers/Sequences/SIRArray.h>
#include "../SIRGLShared.h"
#include "../Buffers/SIRGLBuffer.h"
#include "SIRGLSampler.h"
#include "SIRGLShaderConstantsCache.h"

class SIRGLPipeline final : public SIRRenderPipeline
{
public:
	explicit SIRGLPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept;
	SIRGLPipeline( const SIRGLPipeline& ) noexcept = delete;
	SIRGLPipeline( SIRGLPipeline&& ) noexcept = delete;
	~SIRGLPipeline() noexcept override;

	SIRGLPipeline& operator=( const SIRGLPipeline& ) noexcept = delete;
	SIRGLPipeline& operator=( SIRGLPipeline&& ) noexcept = delete;

	void bind( void ) noexcept override;

private:
	SIRGLShaderConstantsCache m_ConstantsCache;

	const SIRRenderBlendState m_Blend;
	const SIRRenderRasterizerState m_Rasterizer;
	const SIRRenderDepthStencilState m_DepthStencil;

	GLuint m_hProgramID; // can also be a program pipeline object ID
	GLuint m_hVaoID;
};

#endif // __SIR_GL_PIPELINE_H__
