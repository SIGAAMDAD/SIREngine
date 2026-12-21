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

#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextSDL.h>
#include "SIRNativeWindowDriverSDL.h"
#include <SDL3/SDL.h>

SIRNativeRenderingContextSDL::~SIRNativeRenderingContextSDL() noexcept = default;

SIRNativeRenderingContextKind SIRNativeRenderingContextSDL::getKind( void ) const noexcept
{
	return m_eKind;
}

SIRNativeRenderingContextState SIRNativeRenderingContextSDL::getState( void ) const noexcept
{
	return m_eState;
}

bool SIRNativeRenderingContextSDL::hasOwnerWindow( void ) const noexcept
{
	return m_pDriver && m_pDriver->getNativeWindow();
}

VkSurfaceKHR SIRNativeRenderingContextSDL::getSurface( void ) const noexcept
{
	return VK_NULL_HANDLE;
}

SDL_FunctionPointer SIRNativeRenderingContextSDL::getProcAddress( const char *pszName ) const noexcept
{
	( void )pszName;
	return nullptr;
}
