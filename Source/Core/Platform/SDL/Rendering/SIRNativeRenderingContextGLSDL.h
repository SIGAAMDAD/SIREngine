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

#ifndef __SIR_NATIVE_RENDERING_CONTEXT_GL_SDL_H__
#define __SIR_NATIVE_RENDERING_CONTEXT_GL_SDL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Rendering/SIRNativeRenderingGLContext.h>
#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextSDL.h>
#include <SDL3/SDL.h>

class SIRNativeWindowDriverSDL;

// OpenGL rendering context for SDL backend.
// Owns an SDL_GLContext; does not own a device or swapchain.
// All methods run on the window owner thread.
// Inherits from both SIRNativeRenderingGLContext (GL-specific interface)
// and SIRNativeRenderingContextSDL (SDL-specific base) using virtual inheritance
// from SIRNativeRenderingContext to avoid diamond problem.
class SIRNativeRenderingContextGLSDL final : public SIRNativeRenderingGLContext, public SIRNativeRenderingContextSDL
{
public:
	explicit SIRNativeRenderingContextGLSDL( void ) noexcept = default;
	explicit SIRNativeRenderingContextGLSDL( const SIRNativeRenderingContextGLSDL& ) noexcept = delete;
	explicit SIRNativeRenderingContextGLSDL( SIRNativeRenderingContextGLSDL&& ) noexcept = delete;
	~SIRNativeRenderingContextGLSDL() noexcept override;

	SIRNativeRenderingContextGLSDL& operator=( const SIRNativeRenderingContextGLSDL& ) noexcept = delete;
	SIRNativeRenderingContextGLSDL& operator=( SIRNativeRenderingContextGLSDL&& ) noexcept = delete;

	// SIRNativeRenderingGLContext interface
	SIR_NODISCARD bool initializeContext( const SIRGLContextConfig& config ) noexcept override;
	SIR_NODISCARD const SIRGLContextCaps& getCaps( void ) const noexcept override;
	SIR_NODISCARD bool hasExtension( const char *pszName ) const noexcept override;
	SIR_NODISCARD bool hasProfile( SIRGLProfile profile ) const noexcept override;

	SIR_NODISCARD bool makeCurrent( void ) noexcept override;
	SIR_NODISCARD bool releaseCurrent( void ) noexcept override;
	SIR_NODISCARD bool swapBuffers( void ) noexcept override;
	SIR_NODISCARD bool isCurrent( void ) const noexcept override;
	SIR_NODISCARD glProc_t getProcFunc( void ) noexcept override;
	SIR_NODISCARD const SIRGLContext& getLegacyContext( void ) const noexcept override;

	// SIRNativeRenderingContextSDL interface
	SIR_NODISCARD SIRNativeRenderingContextResult initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept override;
	SIR_NODISCARD SIRNativeRenderingContextResult shutdown( void ) noexcept override;
	SIR_NODISCARD SDL_FunctionPointer getProcAddress( const char *pszName ) const noexcept override;

	// GLSDL-specific legacy API
	SIR_NODISCARD bool configureOpenGL( const SIRGLContext& rConfig, SIRGLProfile eProfile ) noexcept;

private:
	SDL_GLContext m_hGLContext{};
	SIRGLContextCaps m_Caps{};
	SIRGLContext m_LegacyContext{};
};

#endif // __SIR_NATIVE_RENDERING_CONTEXT_GL_SDL_H__
