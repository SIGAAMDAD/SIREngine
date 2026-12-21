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

#ifndef __SIR_NATIVE_RENDERING_CONTEXT_D3D_SDL_H__
#define __SIR_NATIVE_RENDERING_CONTEXT_D3D_SDL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextSDL.h>

class SIRNativeWindowDriverSDL;

// DirectX rendering context for SDL backend.
// Placeholder for future DirectX 11/12 implementation.
// All methods run on the window owner thread.
class SIRNativeRenderingContextD3DSDL final : public SIRNativeRenderingContextSDL
{
public:
	explicit SIRNativeRenderingContextD3DSDL( void ) noexcept = default;
	explicit SIRNativeRenderingContextD3DSDL( const SIRNativeRenderingContextD3DSDL& ) noexcept = delete;
	explicit SIRNativeRenderingContextD3DSDL( SIRNativeRenderingContextD3DSDL&& ) noexcept = delete;
	~SIRNativeRenderingContextD3DSDL() noexcept override;

	SIRNativeRenderingContextD3DSDL& operator=( const SIRNativeRenderingContextD3DSDL& ) noexcept = delete;
	SIRNativeRenderingContextD3DSDL& operator=( SIRNativeRenderingContextD3DSDL&& ) noexcept = delete;

	[[nodiscard]] SIRNativeRenderingContextKind getKind( void ) const noexcept override;
	[[nodiscard]] SIRNativeRenderingContextResult initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept override;
	[[nodiscard]] bool makeCurrent( void ) noexcept override;
	[[nodiscard]] bool releaseCurrent( void ) noexcept override;
	[[nodiscard]] bool swapBuffers( void ) noexcept override;
	[[nodiscard]] SIRNativeRenderingContextResult shutdown( void ) noexcept override;

private:
	// Placeholder for future DirectX resources (device, swapchain, etc.)
};

#endif // __SIR_NATIVE_RENDERING_CONTEXT_D3D_SDL_H__