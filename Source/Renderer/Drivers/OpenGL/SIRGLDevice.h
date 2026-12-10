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

#ifndef __SIR_GL_DEVICE_H__
#define __SIR_GL_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include "SIRGLState.h"
#include "SIRGLCommandBuffer.h"
#include <Renderer/RHI/SIRRenderDevice.h>
#include <Core/Diagnostics/Logging/SIRLogCategory.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>

enum class SIRGLExtension : uint32_t
{
	None = 0U,

	DirectStateAccess = 1U << 0U,
	MapBufferRange = 1U << 1U,
	BindlessTextures = 1U << 2U,
	ShaderStorageBufferObject = 1U << 3U,
	BufferStorage = 1U << 4U,

	TextureBufferObject = 1U << 5U,
	VertexArrayObject = 1U << 6U, // access to vbos/ibos
	VertexArray = 1U << 7U, // client-side arrays

	MultiDrawIndirect = 1U << 8U,
	FramebufferObjects = 1U << 9U,

	SparseBuffer = 1U << 10U,
	SparseTexture = 1U << 11U, // implies support for both GL_ARB_sparse_texture and GL_ARB_sparse_texture2

	GLSpirv = 1U << 12U
};

// A shared common interface for an OpenGL device context
class SIRGLDevice : public SIRRenderDevice
{
public:
	SIRGLDevice( const SIRGLDevice& ) noexcept = delete;
	SIRGLDevice( SIRGLDevice&& ) noexcept = delete;
	virtual ~SIRGLDevice() noexcept;

	bool supportsCapability( SIRGLExtension eCapability ) const noexcept;

	constexpr const SIRGLState& getState( void ) const noexcept;
	constexpr SIRGLState& getState( void ) noexcept;

#include "SIRGLProcMethods.inl"

protected:
	explicit SIRGLDevice( void ) noexcept;

	SIRGLExtension m_eCapabilities;
	SIRGLState m_State;
	SIRGLProcs m_Procs;
};

SIR_FORCEINLINE bool SIRGLDevice::supportsCapability( SIRGLExtension eCapability ) const noexcept
{
	return ( m_eCapabilities & eCapability ) != SIRGLExtension::None;
}

SIR_FORCEINLINE constexpr const SIRGLState& SIRGLDevice::getState( void ) const noexcept
{
	return m_State;
}

SIR_FORCEINLINE constexpr SIRGLState& SIRGLDevice::getState( void ) noexcept
{
	return m_State;
}

#endif // __SIR_GL_DEVICE_H__
