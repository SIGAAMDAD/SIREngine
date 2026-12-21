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

#ifndef __SIR_NATIVERENDERINGWGLCONTEXT_H__
#define __SIR_NATIVERENDERINGWGLCONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Rendering/SIRNativeRenderingGLContext.h>

class SIRNativeRenderingWGLContext final : public SIRNativeRenderingGLContext
{
public:
	explicit SIRNativeRenderingWGLContext( SIRSPSCEventRing<SIREventData, 0>& eventQueue ) noexcept;
	~SIRNativeRenderingWGLContext() noexcept;

	// SIRNativeRenderingGLContext interface
	[[nodiscard]] bool initializeContext( const SIRGLContextConfig& config ) noexcept override;
	[[nodiscard]] const SIRGLContextCaps& getCaps( void ) const noexcept override;
	[[nodiscard]] bool hasExtension( const char *pszName ) const noexcept override;
	[[nodiscard]] bool hasProfile( SIRGLProfile profile ) const noexcept override;

	bool makeCurrent( void ) noexcept override;
	bool releaseCurrent( void ) noexcept override;
	bool swapBuffers( void ) noexcept override;
	bool isCurrent( void ) const noexcept override;

	glProc_t getProcFunc( void ) noexcept override;
	[[nodiscard]] const SIRGLContext& getLegacyContext( void ) const noexcept override;

	SIRNativeRenderingContextKind getKind( void ) const noexcept override;
	SIRNativeRenderingContextState getState( void ) const noexcept override;

private:
	HGLRC m_hContext;
	HDC m_hDC;
	SIRGLContextCaps m_Caps{};
	SIRGLContext m_LegacyContext{};
	SIRSPSCEventRing<SIREventData, 0>& m_EventQueue;
};

// Borrowed by the WGL context owner. The OS window and DC are created and
// destroyed exclusively by Core/Platform, never by the graphics driver.
struct SIRWGLBootstrapWindow
{
	HWND hWindow;
	HDC hDC;
};

bool sirCreateWGLBootstrapWindow( SIRWGLBootstrapWindow *pWindow ) noexcept;
void sirDestroyWGLBootstrapWindow( SIRWGLBootstrapWindow *pWindow ) noexcept;

#endif // __SIR_NATIVERENDERINGWGLCONTEXT_H__
