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

#ifndef __SIR_RENDER_COMMAND_BUFFER_H__
#define __SIR_RENDER_COMMAND_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include "SIRRenderTypes.h"
#include "SIRRenderBuffer.h"
#include "SIRRenderShader.h"
#include "SIRRenderPipeline.h"
#include "SIRRenderRenderPass.h"
#include <Resources/SIRResourceReadPtr.h>

/**
 * @brief An SoA implementation of indirect draw command arguments. Represented this way for cache performance.
 */
struct SIRRenderDrawIndirectCommandArgs
{
	/**
	 * @brief The number of vertices to draw per instance.
	 */
	uint32_t *pszVertexCount;

	/**
	 * @brief The number of instances to draw.
	 */
	uint32_t *pszInstanceCount;

	/**
	 * @brief The index of the first vertex to draw.
	 */
	uint32_t *pszFirstVertex;

	/**
	 * @brief The index of the first instance to draw.
	 */
	uint32_t *pszFirstIntance;

	/**
	 * @brief The number of commands to process.
	 */
	uint32_t nCommandCount;
};

/**
 * @brief Used for recording commands to be sent to the GPU. In more advanced/modern API's (such as Vulkan or D3D12), this is a driver object
 * instead of a queue maintained solely on the CPU. However for older programmable pipelines, such as OpenGL or D3D11 (without a deferred
 * context), the actual implementation is simply that of a lock-free singly-linked list.
 */
class SIRRenderCommandBuffer : public SIRRenderResource
{
public:
	SIRRenderCommandBuffer( const SIRRenderCommandBuffer& ) noexcept = delete;
	SIRRenderCommandBuffer( SIRRenderCommandBuffer&& ) noexcept = delete;
	~SIRRenderCommandBuffer() noexcept override = default;

	SIRRenderCommandBuffer& operator=( const SIRRenderCommandBuffer& ) noexcept = delete;
	SIRRenderCommandBuffer& operator=( SIRRenderCommandBuffer&& ) noexcept = delete;

	/**
	 * @brief Binds a buffer to the current pipeline state.
	 */
	virtual void bindBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept = 0;

	/**
	 * @brief Flushes a buffer's internal data storage to the GPU.
	 */
	virtual void flushBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept = 0;

	/**
	 * @brief Binds a pipeline to the current command buffer.
	 * @param pPipeline The pipeline to bind.
	 */
	virtual void bindPipeline( const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept = 0;

	/**
	 * @brief Begins a render pass.
	 * @param pRenderPass The render pass to begin.
	 */
	virtual void beginRenderPass( const SIRResourcePtr<SIRRenderRenderPass>& pRenderPass ) noexcept = 0;

	/**
	 * @brief Finishes a render pass.
	 */
	virtual void finishRenderPass( void ) noexcept = 0;

	/**
	 * @brief Submits a draw call to the GPU to draw the bound index buffer's indices starting at nFirstIndex and drawing nIndexPerInstanceCount indices
	 * for nInstanceCount instances.
	 * @param nIndexPerInstanceCount The number of indices to draw per instance.
	 * @param nInstanceCount The number of instances to draw.
	 * @param nFirstIndex The index of the first index to draw.
	 * @param nBaseVertex The base vertex offset to add to each index.
	 * @param nFirstInstance The index of the first instance to draw.
	 */
	virtual void drawIndexed(
		uint32_t nIndexPerInstanceCount,
		uint32_t nInstanceCount,
		uint32_t nFirstIndex,
		int32_t nBaseVertex,
		uint32_t nFirstInstance
	) noexcept = 0;

	/**
	 * @brief
	 */
	virtual void drawIndirect( const SIRRenderDrawIndirectCommandArgs& rCommands ) noexcept = 0;

	/**
	 * @brief Sets the dynamic state for the pipeline.
	 * @param rState
	 */
	virtual void setDynamicState( const SIRRenderPipelineDynamicState& rState ) noexcept = 0;

	/**
	 * @brief Clears the buffers designated by eMask in the currently attached render target.
	 */
	virtual void clearBuffers( const SIRRenderBufferMask eMask ) noexcept = 0;

	/**
	 * @brief Finishes the command buffer.
	 */
	virtual void finish( void ) noexcept = 0;

	/**
	 * @brief Flushes the command buffer to the GPU.
	 */
	virtual void flush( void ) noexcept = 0;

protected:
	explicit SIRRenderCommandBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: SIRRenderResource( pDevice )
	{
	}
};

#endif // __SIR_RENDER_COMMAND_BUFFER_H__
