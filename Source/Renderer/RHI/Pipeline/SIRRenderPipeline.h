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

#ifndef __SIR_RENDER_PIPELINE_H__
#define __SIR_RENDER_PIPELINE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRRenderTypes.h"
#include "../SIRRenderResource.h"
#include "../Buffers/SIRRenderBuffer.h"
#include "SIRRenderShaderConstantsCache.h"
#include <Core/Containers/Sequences/SIRArray.h>
#include <Core/Memory/Pointers/SIRUniquePtr.h>

/**
 * @brief An immutable pipeline object that describes a fixed-state representation of a GPU's rendering pipeline that can be
 * bound to a command buffer for rendering at runtime. The resources bound to the pipeline can be changed, however the pipeline's
 * internal state cannot be changed once it has been created for performance reasons.
 *
 * This technically covers the concept of a shader "program", given that resource type simply does not exist in DirectX. OpenGL programs
 * utilize the GL_ARB_separate_shader_objects extension to reduce shader resource duplication. Pipeline objects in the RHI simply
 * Combine different compiled specialized shader variants.
 */
class SIRRenderPipeline : public SIRRenderResource
{
public:
	SIRRenderPipeline( const SIRRenderPipeline& ) noexcept = delete;
	SIRRenderPipeline( SIRRenderPipeline&& ) noexcept = delete;
	~SIRRenderPipeline() noexcept override = default;

	SIRRenderPipeline& operator=( const SIRRenderPipeline& ) noexcept = delete;
	SIRRenderPipeline& operator=( SIRRenderPipeline&& ) noexcept = delete;

	SIR_NODISCARD constexpr const SIRUniquePtr<SIRRenderShaderConstantsCache>& getConstantsCache( void ) const noexcept;
	SIR_NODISCARD constexpr SIRUniquePtr<SIRRenderShaderConstantsCache>& getConstantsCache( void ) noexcept;

	virtual void bind( void ) noexcept = 0;

protected:
	explicit SIRRenderPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice )
	{
	}

	SIRUniquePtr<SIRRenderShaderConstantsCache> m_pConstantsCache;
};

SIR_FORCEINLINE constexpr const SIRUniquePtr<SIRRenderShaderConstantsCache>& SIRRenderPipeline::getConstantsCache( void ) const noexcept
{
	return m_pConstantsCache;
}

SIR_FORCEINLINE constexpr SIRUniquePtr<SIRRenderShaderConstantsCache>& SIRRenderPipeline::getConstantsCache( void ) noexcept
{
	return m_pConstantsCache;
}

#endif // __SIR_RENDER_PIPELINE_H__
