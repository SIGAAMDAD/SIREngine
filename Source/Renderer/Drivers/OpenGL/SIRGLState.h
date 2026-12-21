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

#ifndef __SIR_GL_STATE_H__
#define __SIR_GL_STATE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRArray.h>
#include <Core/Containers/Associative/Hashed/SIRHashMap.h>
#include <Renderer/RHI/SIRRenderTypes.h>
#include "SIRGLShared.h"

enum class SIRGLRasterizerStateMask : uint8_t
{
	None = 0U,

	FillMode = 1U << 0U,
	CullMode = 1U << 1U,
	FrontFace = 1U << 2U,
	DepthClip = 1U << 3U,
	Scissor = 1U << 4U,
	DepthBias = 1U << 5U
};

enum class SIRGLDepthStencilStateMask : uint8_t
{
	None = 0U,

	DepthTestWrite = 1U << 0U,
	DepthWrite = 1U << 1U,
	StencilTest = 1U << 2U,
	DepthFunc = 1U << 3U,
	StencilWriteMask = 1U << 4U,
	StencilFrontFaceOp = 1U << 5U,
	StencilBackFaceOp = 1U << 6U
};

enum class SIRGLDynamicStateMask : uint8_t
{
	None = 0U,

	Viewport,
	Scissor,
};

struct SIRGLStateCache
{
	SIRGLRasterizerStateMask eRasterizerMask;
	SIRRenderRasterizerState rasterizer;

	SIRGLDepthStencilStateMask eDepthStencilMask;
	SIRRenderDepthStencilState depthStencil;

	SIRGLDynamicStateMask eDynamicStateMask;
	SIRRenderPipelineDynamicState dynamicState;
};

class SIRGLDevice;
class SIRGLPipeline;

class SIRGLState final
{
public:
	explicit SIRGLState( const SIRGLDevice *pGLDevice, const SIRContainerAllocator *pAllocator ) noexcept;
	SIRGLState( const SIRGLState& ) noexcept = delete;
	SIRGLState( SIRGLState&& ) noexcept = delete;
	~SIRGLState() noexcept;

	void bindBuffer( const GLenum eSlot, const GLuint hBufferID ) noexcept;
	void bindVertexArray( const GLuint hVaoID ) noexcept;
	void bindProgram( const GLuint hProgramID ) noexcept;

	void setRasterizerState( const SIRRenderRasterizerState& rState ) noexcept;
	void setDepthStencilState( const SIRRenderDepthStencilState& rState ) noexcept;
	void setDynamicState( const SIRRenderPipelineDynamicState& rState ) noexcept;

	void bindDrawFramebuffer( const GLuint hFramebufferID ) noexcept;
	void bindReadFramebuffer( const GLuint hFramebufferID ) noexcept;
	void bindFramebuffer( const GLuint hFramebufferID ) noexcept;

	void applyState( void ) noexcept;

private:
	void setCapability( GLenum eCapability, bool bEnabled ) noexcept;

	void setBufferBindings( void ) noexcept;
	void applyRasterizer( void ) noexcept;
	void applyDepthStencil( void ) noexcept;

	SIRHashMap<GLenum, GLuint> m_BoundBuffers;

	const SIRGLDevice *m_pGLDevice;

	SIRGLStateCache m_Active;
	SIRGLStateCache m_Dirty;

	GLuint m_hCurrentProgramObject;
	GLuint m_hCurrentVertexArrayObject;
	GLuint m_hCurrentFramebufferObject;
	GLuint m_hCurrentDrawFramebufferObject;
	GLuint m_hCurrentReadFramebufferObject;
};

#endif // __SIR_GL_STATE_H__
