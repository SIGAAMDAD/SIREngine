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

#ifndef __SIR_NATIVE_RENDERING_CONTEXT_VK_SDL_H__
#define __SIR_NATIVE_RENDERING_CONTEXT_VK_SDL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Rendering/SIRNativeRenderingVKContext.h>
#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextSDL.h>
#include <SDL3/SDL_vulkan.h>

class SIRNativeWindowDriverSDL;

// Vulkan rendering context for SDL backend.
// Owns a VkSurfaceKHR; does not own a VkInstance, device, or swapchain.
// The caller owns the VkInstance and allocator callbacks and must keep both
// alive until shutdown. All methods run on the window owner thread.
// Inherits from both SIRNativeRenderingVKContext (VK-specific interface)
// and SIRNativeRenderingContextSDL (SDL-specific base) using virtual inheritance
// from SIRNativeRenderingContext to avoid diamond problem.
class SIRNativeRenderingContextVKSDL final : public SIRNativeRenderingVKContext, public SIRNativeRenderingContextSDL
{
public:
	explicit SIRNativeRenderingContextVKSDL( void ) noexcept = default;
	explicit SIRNativeRenderingContextVKSDL( const SIRNativeRenderingContextVKSDL& ) noexcept = delete;
	explicit SIRNativeRenderingContextVKSDL( SIRNativeRenderingContextVKSDL&& ) noexcept = delete;
	~SIRNativeRenderingContextVKSDL() noexcept override;

	SIRNativeRenderingContextVKSDL& operator=( const SIRNativeRenderingContextVKSDL& ) noexcept = delete;
	SIRNativeRenderingContextVKSDL& operator=( SIRNativeRenderingContextVKSDL&& ) noexcept = delete;

	// SIRNativeRenderingContextSDL interface
	[[nodiscard]] SIRNativeRenderingContextResult initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept override;
	[[nodiscard]] bool makeCurrent( void ) noexcept override;
	[[nodiscard]] bool releaseCurrent( void ) noexcept override;
	[[nodiscard]] bool swapBuffers( void ) noexcept override;
	[[nodiscard]] SIRNativeRenderingContextResult shutdown( void ) noexcept override;
	[[nodiscard]] VkSurfaceKHR getSurface( void ) const noexcept override;

	// VKSDL-specific
	[[nodiscard]] const char *const *getVulkanInstanceExtensions( uint32_t& rnCount ) noexcept;

	// For Vulkan, initialize requires additional parameters
	[[nodiscard]] SIRNativeRenderingContextResult initializeVulkan(
		SIRNativeWindowDriverSDL& rDriver,
		SIRWindowHandle hWindow,
		VkInstance hInstance,
		const VkAllocationCallbacks *pAllocator
	) noexcept;

private:
	VkInstance m_hInstance{};
	VkSurfaceKHR m_hSurface{};
	const VkAllocationCallbacks *m_pAllocator{};
};

#endif // __SIR_NATIVE_RENDERING_CONTEXT_VK_SDL_H__