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
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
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
 * @brief Used for recording commands to be sent to the GPU. In more advanced/modern API's (such as Vulkan or D3D12), this is a driver object
 * instead of a queue maintained solely on the CPU. However for older programmable pipelines, such as OpenGL or D3D11 (without a deferred
 * context), the actual implementation is simply that of a lock-free singly-linked list.
 */
class SIRRenderCommandBuffer : public SIRRenderResource
{
public:
	SIRRenderCommandBuffer( const SIRRenderCommandBuffer& ) noexcept = delete;
	SIRRenderCommandBuffer( SIRRenderCommandBuffer&& ) noexcept = delete;
	virtual ~SIRRenderCommandBuffer() noexcept;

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
	 * @brief Draws non-indexed geometry.
	 * @param nVertexCount The number of vertices to draw.
	 * @param nInstanceCount The number of instances to draw.
	 * @param nFirstVertex The index of the first vertex to draw.
	 * @param nFirstInstance The index of the first instance to draw.
	 */
	virtual void draw( uint32_t nVertexCount, uint32_t nInstanceCount = 1, uint32_t nFirstVertex = 0, uint32_t nFirstInstance = 0 ) noexcept = 0;

	/**
	 * @brief Draws indexed geometry.
	 * @param nIndexCount The number of indices to draw.
	 * @param nInstanceCount The number of instances to draw.
	 * @param nFirstIndex The index of the first index to draw.
	 * @param nVertexOffset The offset within the vertex buffer to start drawing from.
	 * @param nFirstInstance The index of the first instance to draw.
	 */
	virtual void drawIndexed(
		uint32_t nIndexCount,
		uint32_t nInstanceCount = 1,
		uint32_t nFirstIndex = 0,
		int32_t nVertexOffset = 0,
		uint32_t nFirstInstance = 0
	) noexcept = 0;

	/**
	 * @brief Draws geometry using indirect parameters.
	 * @param pBuffer The buffer containing the draw parameters.
	 * @param nArgumentOffset The offset within the buffer to the draw parameters.
	 * @param nDrawCount The number of draw calls to execute.
	 */
	virtual void drawIndirect( const SIRResourcePtr<SIRRenderBuffer>& pBuffer, uint64_t nArgumentOffset, uint32_t nDrawCount ) noexcept = 0;

	/**
	 * @brief Sets the viewport state for the pipeline.
	 * @param rViewportRect The viewport rectangle.
	 * @param rScissorRect The scissor rectangle.
	 * @param fMinDepth The minimum depth value.
	 * @param fMaxDepth The maximum depth value.
	 */
	virtual void setViewportState( const SIRRenderRect& rViewportRect, const SIRRenderRect& rScissorRect, float fMinDepth, float fMaxDepth ) noexcept = 0;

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
