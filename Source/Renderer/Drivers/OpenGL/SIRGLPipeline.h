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

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include <Renderer/RHI/SIRRenderPipeline.h>
#include "SIRGLBuffer.h"

class SIRGLPipeline final : public SIRRenderPipeline
{
public:
	explicit SIRGLPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept;
	~SIRGLPipeline() noexcept override;

	void bind( void ) noexcept override;
	void unbind( void ) noexcept override;

private:
	GLuint m_hVaoID;
	GLuint m_hPipelineObject;
};

#endif // __SIR_GL_PIPELINE_H__
