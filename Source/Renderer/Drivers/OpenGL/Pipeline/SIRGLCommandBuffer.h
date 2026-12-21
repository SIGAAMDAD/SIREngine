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

#ifndef __SIR_GL_COMMAND_BUFFER_H__
#define __SIR_GL_COMMAND_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRGLDevice.h"
#include <Renderer/RHI/SIRRenderCommandBuffer.h>

class SIRGLCommandBuffer final : public SIRRenderCommandBuffer
{
public:
	explicit SIRGLCommandBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept;
	SIRGLCommandBuffer( const SIRGLCommandBuffer& ) noexcept = delete;
	SIRGLCommandBuffer( SIRGLCommandBuffer&& ) noexcept = delete;
	~SIRGLCommandBuffer() noexcept override = default;

	SIRGLCommandBuffer& operator=( const SIRGLCommandBuffer& ) noexcept = delete;
	SIRGLCommandBuffer& operator=( SIRGLCommandBuffer&& ) noexcept = delete;

	/**
	 * @brief Binds a buffer to the current pipeline state.
	 */
	void bindBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept override;

	/**
	 * @brief Flushes a buffer's internal data storage to the GPU.
	 */
	void flushBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept override;

	/**
	 * @brief Binds a pipeline to the current command buffer.
	 * @param pPipeline The pipeline to bind.
	 */
	void bindPipeline( const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept override;

	/**
	 * @brief Begins a render pass.
	 * @param pRenderPass The render pass to begin.
	 */
	void beginRenderPass( const SIRResourcePtr<SIRRenderRenderPass>& pRenderPass ) noexcept override;

	/**
	 * @brief Finishes a render pass.
	 */
	void finishRenderPass( void ) noexcept override;

	/**
	 * @brief Submits a draw call to the GPU to draw the bound index buffer's indices starting at nFirstIndex and drawing nIndexPerInstanceCount indices
	 * for nInstanceCount instances.
	 * @param nIndexPerInstanceCount The number of indices to draw per instance.
	 * @param nInstanceCount The number of instances to draw.
	 * @param nFirstIndex The index of the first index to draw.
	 * @param nBaseVertex The base vertex offset to add to each index.
	 * @param nFirstInstance The index of the first instance to draw.
	 */
	void drawIndexed(
		uint32_t nIndexPerInstanceCount,
		uint32_t nInstanceCount,
		uint32_t nFirstIndex,
		int32_t nBaseVertex,
		uint32_t nFirstInstance
	) noexcept override;

	/**
	 * @brief
	 */
	void drawIndirect( const SIRRenderDrawIndirectCommandArgs& rCommands ) noexcept override;

	/**
	 * @brief Sets the dynamic  state for the pipeline.
	 * @param rState
	 */
	void setDynamicState( const SIRRenderPipelineDynamicState& rState ) noexcept override;

	/**
	 * @brief Clears the buffers designated by eMask in the currently attached render target.
	 */
	void clearBuffers( const SIRRenderBufferMask eMask ) noexcept override;

	/**
	 * @brief Finishes the command buffer.
	 */
	void finish( void ) noexcept override;

	/**
	 * @brief Flushes the command buffer to the GPU.
	 */
	void flush( void ) noexcept override;
};

#endif // __SIR_GL_COMMAND_BUFFER_H__
