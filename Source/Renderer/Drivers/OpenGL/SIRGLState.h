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
#include <Core/Containers/Associative/Hashed/SIRFrozenHashMap.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include "SIRGLShared.h"

enum class SIRGLCapability : uint16_t
{
	DepthTest = 1U << 0U,
	StencilTest = 1U << 1U,
	FramebufferSRGB = 1U << 2U,
	Dither = 1U << 3U,
	Blend = 1U << 4U,
	CullFace = 1U << 5U,
	Multisample = 1U << 6U,

	DepthClamp = 1U << 7U,
	LineSmooth = 1U << 8U,

	PolygonOffsetFill = 1U << 9U,
	PolygonOffsetLine = 1U << 10U,
	PolygonOffsetPoint = 1U << 11U,
	PolygonSmooth = 1U << 12U,

	Count = 13
};

class SIRGLDevice;

class SIRGLState final
{
public:
	explicit SIRGLState( const SIRGLDevice *pGLDevice, const SIRContainerAllocator *pAllocator ) noexcept;
	~SIRGLState() noexcept;

	void enable( SIRGLCapability eCapability ) noexcept;
	void disable( SIRGLCapability eCapability ) noexcept;

	bool isEnabled( SIRGLCapability eCapability ) const noexcept;
	bool isDisabled( SIRGLCapability eCapability ) const noexcept;

	void bind( GLenum slot, GLuint hBufferID ) noexcept;
	void unbind( GLenum slot ) noexcept;
	bool isBound( GLenum slot ) const noexcept;

	void bindProgram( GLuint hProgramID ) noexcept;

	void bindFramebuffer( GLenum slot, GLuint hFramebufferID ) noexcept;
	void bindVao( GLuint hVaoID ) noexcept;
	void unbindVao( void ) noexcept;

private:
	SIRFrozenHashMap<SIRGLCapability, GLenum, static_cast<size_t>( SIRGLCapability::Count )> m_Capabilities;
	SIRFlatHashMap<GLenum, GLuint> m_BoundBuffers;

	const SIRGLDevice *m_pGLDevice;
	GLuint m_hActiveProgram;
	GLuint m_hActiveVao;
};

#endif // __SIR_GL_STATE_H__
