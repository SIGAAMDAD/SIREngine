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

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLDevice.h"
#include <Renderer/RHI/SIRRenderCommandBuffer.h>

class SIRGLCommandBuffer final : public SIRRenderCommandBuffer
{
public:
	explicit SIRGLCommandBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
		: SIRRenderCommandBuffer( pDevice )
	{
	}

	SIRGLCommandBuffer( const SIRGLCommandBuffer& ) noexcept = delete;
	SIRGLCommandBuffer( SIRGLCommandBuffer&& ) noexcept = delete;
	~SIRGLCommandBuffer() noexcept override = default;

	void bindBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept override;
	void flushBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept override;
	void bindPipeline( const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept override;

	void beginRenderPass( const SIRResourcePtr<SIRRenderRenderPass>& pRenderPass ) noexcept override;
	void finishRenderPass( void ) noexcept override;

	void draw( uint32_t nVertexCount, uint32_t nInstanceCount = 1, uint32_t nFirstVertex = 0, uint32_t nFirstInstance = 0 ) noexcept override;

	void drawIndexed(
		uint32_t nIndexCount,
		uint32_t nInstanceCount = 1,
		uint32_t nFirstIndex = 0,
		int32_t nVertexOffset = 0,
		uint32_t nFirstInstance = 0
	) noexcept override;

	void drawIndirect( const SIRResourcePtr<SIRRenderBuffer>& pBuffer, uint64_t nArgumentOffset, uint32_t nDrawCount ) noexcept override;

	void setViewportState( const SIRRenderRect& rViewportRect, const SIRRenderRect& rScissorRect, float fMinDepth, float fMaxDepth ) noexcept override;
	void clearBuffers( const SIRRenderBufferMask eMask ) noexcept override;
	void finish( void ) noexcept override;
	void flush( void ) noexcept override;

	//
	// Internal GL commands
	//

	void bindBuffer( GLenum eTarget, GLuint hBufferID ) noexcept;
	void bindVao( GLuint hVaoObjectID ) noexcept;
	void bindProgram( GLuint hProgramID ) noexcept;

private:
};

#endif // __SIR_GL_COMMAND_BUFFER_H__
