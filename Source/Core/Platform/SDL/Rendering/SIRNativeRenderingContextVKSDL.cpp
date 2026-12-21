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

#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextVKSDL.h>
#include "SIRNativeWindowDriverSDL.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

SIRNativeRenderingContextVKSDL::~SIRNativeRenderingContextVKSDL() noexcept
{
	if ( shutdown() != SIRNativeRenderingContextResult::Success ) {
		abort();
	}

// SIRNativeRenderingContextSDL interface
SIRNativeRenderingContextResult SIRNativeRenderingContextVKSDL::initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept
{
	( void )rDriver;
	( void )hWindow;
	return SIRNativeRenderingContextResult::Unsupported;
}

bool SIRNativeRenderingContextVKSDL::makeCurrent( void ) noexcept
{
	return false;
}

bool SIRNativeRenderingContextVKSDL::releaseCurrent( void ) noexcept
{
	return false;
}

bool SIRNativeRenderingContextVKSDL::swapBuffers( void ) noexcept
{
	return false;
}

SIRNativeRenderingContextResult SIRNativeRenderingContextVKSDL::shutdown( void ) noexcept
{
	if ( !m_pDriver ) {
		return SIRNativeRenderingContextResult::Success;
	}
	if ( !hasOwnerWindow() ) {
		return SIRNativeRenderingContextResult::InvalidWindow;
	}
	if ( m_hSurface ) {
		SDL_Vulkan_DestroySurface( m_hInstance, m_hSurface, m_pAllocator );
		m_hSurface = {};
		m_hInstance = {};
		m_pAllocator = nullptr;
	}
	m_pDriver->m_bRenderAttached = false;
	m_pDriver = nullptr;
	m_hWindow = {};
	m_eState = SIRNativeRenderingContextState::Destroyed;
	return SIRNativeRenderingContextResult::Success;
}

VkSurfaceKHR SIRNativeRenderingContextVKSDL::getSurface( void ) const noexcept
{
	return m_hSurface;
}

// VKSDL-specific
const char *const *SIRNativeRenderingContextVKSDL::getVulkanInstanceExtensions( uint32_t& rnCount ) noexcept
{
	rnCount = 0;
	return SDL_IsMainThread() ? SDL_Vulkan_GetInstanceExtensions( &rnCount ) : nullptr;
}

SIRNativeRenderingContextResult SIRNativeRenderingContextVKSDL::initializeVulkan(
	SIRNativeWindowDriverSDL& rDriver,
	SIRWindowHandle hWindow,
	VkInstance hInstance,
	const VkAllocationCallbacks *pAllocator
) noexcept
{
	if ( m_pDriver || rDriver.m_bRenderAttached ) {
		return SIRNativeRenderingContextResult::NotReady;
	}
	if ( !hInstance ) {
		return SIRNativeRenderingContextResult::InvalidArgument;
	}
	SDL_Window *pWindow = rDriver.getNativeWindow();
	if ( !pWindow || ( SDL_GetWindowFlags( pWindow ) & SDL_WINDOW_VULKAN ) == 0 ) {
		return SIRNativeRenderingContextResult::InvalidWindow;
	}
	VkSurfaceKHR hSurface{};
	if ( !SDL_Vulkan_CreateSurface( pWindow, hInstance, pAllocator, &hSurface ) ) {
		return SIRNativeRenderingContextResult::Failure;
	}
	m_hInstance = hInstance;
	m_hSurface = hSurface;
	m_pAllocator = pAllocator;
	m_hWindow = hWindow;
	m_pDriver = &rDriver;
	rDriver.m_bRenderAttached = true;
	m_eKind = SIRNativeRenderingContextKind::Vulkan;
	m_eState = SIRNativeRenderingContextState::Ready;
	return SIRNativeRenderingContextResult::Success;
}