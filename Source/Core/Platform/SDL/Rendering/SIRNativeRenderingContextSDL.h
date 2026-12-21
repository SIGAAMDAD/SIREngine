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

#ifndef __SIR_NATIVE_RENDERING_CONTEXT_SDL_H__
#define __SIR_NATIVE_RENDERING_CONTEXT_SDL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Rendering/SIRNativeRenderingContext.h>
#include <Core/Platform/Shared/Rendering/SIRNativeRenderingGLContext.h>
#include <SDL3/SDL_vulkan.h>

class SIRNativeWindowDriverSDL;

// Base class for SDL rendering contexts.
// Owns shared state; backend-specific resources live in derived classes.
// All methods run on the window owner thread.
class SIRNativeRenderingContextSDL : public virtual SIRNativeRenderingContext
{
public:
	explicit SIRNativeRenderingContextSDL( void ) noexcept = default;
	explicit SIRNativeRenderingContextSDL( const SIRNativeRenderingContextSDL& ) noexcept = delete;
	explicit SIRNativeRenderingContextSDL( SIRNativeRenderingContextSDL&& ) noexcept = delete;
	virtual ~SIRNativeRenderingContextSDL() noexcept;

	SIRNativeRenderingContextSDL& operator=( const SIRNativeRenderingContextSDL& ) noexcept = delete;
	SIRNativeRenderingContextSDL& operator=( SIRNativeRenderingContextSDL&& ) noexcept = delete;

	SIR_NODISCARD SIRNativeRenderingContextKind getKind( void ) const noexcept override;
	SIR_NODISCARD SIRNativeRenderingContextState getState( void ) const noexcept override;
	SIR_NODISCARD virtual VkSurfaceKHR getSurface( void ) const noexcept;
	SIR_NODISCARD virtual SDL_FunctionPointer getProcAddress( const char *pszName ) const noexcept;

	SIR_NODISCARD virtual SIRNativeRenderingContextResult initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept = 0;
	SIR_NODISCARD virtual bool makeCurrent( void ) noexcept = 0;
	SIR_NODISCARD virtual bool releaseCurrent( void ) noexcept = 0;
	SIR_NODISCARD virtual bool swapBuffers( void ) noexcept = 0;
	SIR_NODISCARD virtual SIRNativeRenderingContextResult shutdown( void ) noexcept = 0;

protected:
	SIR_NODISCARD bool hasOwnerWindow( void ) const noexcept;

	SIRNativeWindowDriverSDL *m_pDriver{};
	SIRWindowHandle m_hWindow{};

	SIRNativeRenderingContextKind m_eKind{ SIRNativeRenderingContextKind::OpenGL };
	SIRNativeRenderingContextState m_eState{ SIRNativeRenderingContextState::Uninitialized };
};

#endif // __SIR_NATIVE_RENDERING_CONTEXT_SDL_H__
