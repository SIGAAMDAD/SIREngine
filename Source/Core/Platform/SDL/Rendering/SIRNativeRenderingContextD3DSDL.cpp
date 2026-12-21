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

#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextD3DSDL.h>
#include "SIRNativeWindowDriverSDL.h"
#include <SDL3/SDL.h>

SIRNativeRenderingContextD3DSDL::~SIRNativeRenderingContextD3DSDL() noexcept = default;

SIRNativeRenderingContextKind SIRNativeRenderingContextD3DSDL::getKind( void ) const noexcept
{
	return SIRNativeRenderingContextKind::Direct3D9;
}

SIRNativeRenderingContextResult SIRNativeRenderingContextD3DSDL::initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept
{
	( void )rDriver;
	( void )hWindow;
	return SIRNativeRenderingContextResult::Unsupported;
}

bool SIRNativeRenderingContextD3DSDL::makeCurrent( void ) noexcept
{
	return false;
}

bool SIRNativeRenderingContextD3DSDL::releaseCurrent( void ) noexcept
{
	return false;
}

bool SIRNativeRenderingContextD3DSDL::swapBuffers( void ) noexcept
{
	return false;
}

SIRNativeRenderingContextResult SIRNativeRenderingContextD3DSDL::shutdown( void ) noexcept
{
	if ( !m_pDriver ) {
		return SIRNativeRenderingContextResult::Success;
	}
	m_pDriver->m_bRenderAttached = false;
	m_pDriver = nullptr;
	m_hWindow = {};
	m_eState = SIRNativeRenderingContextState::Destroyed;
	return SIRNativeRenderingContextResult::Success;
}