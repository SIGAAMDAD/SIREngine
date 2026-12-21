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

#ifndef __SIR_GL_UTILITIES_H__
#define __SIR_GL_UTILITIES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRGLShared.h"
#include <Renderer/RHI/SIRRenderTypes.h>

class SIRGLUtilities
{
public:
	SIRGLUtilities( void ) = delete;

	static GLenum toGLFilter( const SIRRenderFilter eFilter, const SIRRenderMipFilter eMipFilter ) noexcept;
	static GLenum toGLFilter( const SIRRenderFilter eFilter ) noexcept;
	static GLenum toGLFilter( const SIRRenderTextureFilter eFilter ) noexcept;
	static GLenum toGLFormat( const SIRRenderFormat eFormat ) noexcept;
	static GLenum toGLWrap( const SIRRenderAddressMode eAddressMode ) noexcept;
	static GLenum toGLCompareFunc( const SIRRenderCompareOp eCompareOp ) noexcept;
	static GLenum toGLStencilOp( const SIRRenderStencilOp eStencilOp ) noexcept;
	static GLbitfield toGLBufferMask( const SIRRenderBufferMask eMask ) noexcept;
};

#endif // __SIR_GL_UTILITIES_H__
