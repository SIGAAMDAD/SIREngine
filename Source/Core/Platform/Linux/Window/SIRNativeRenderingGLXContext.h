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

#ifndef __SIR_NATIVERENDERINGGLXCONTEXT_H__
#define __SIR_NATIVERENDERINGGLXCONTEXT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Rendering/SIRNativeRenderingGLContext.h>
#include <GL/glx.h>

class SIRNativeRenderingGLXContext final : public SIRNativeRenderingGLContext
{
public:
	explicit SIRNativeRenderingGLXContext( Display *pDisplay, Window hWindow ) noexcept;
	~SIRNativeRenderingGLXContext() noexcept;

	// SIRNativeRenderingGLContext interface
	[[nodiscard]] bool initializeContext( const SIRGLContextConfig& config ) noexcept override;
	[[nodiscard]] const SIRGLContextCaps& getCaps( void ) const noexcept override;
	[[nodiscard]] bool hasExtension( const char *pszName ) const noexcept override;
	[[nodiscard]] bool hasProfile( SIRGLProfile profile ) const noexcept override;

	virtual bool makeCurrent( void ) noexcept override;
	virtual bool releaseCurrent( void ) noexcept override;
	virtual bool swapBuffers( void ) noexcept override;
	virtual bool isCurrent( void ) const noexcept override;

	virtual glProc_t getProcFunc( void ) noexcept override;
	[[nodiscard]] const SIRGLContext& getLegacyContext( void ) const noexcept override;

	SIRNativeRenderingContextKind getKind( void ) const noexcept override;
	SIRNativeRenderingContextState getState( void ) const noexcept override;

private:
	Display *m_pDisplay;
	Window m_hWindow;
	GLXContext m_hContext;
	GLXDrawable m_hGLXWindow;
	SIRGLContextCaps m_Caps{};
	SIRGLContext m_LegacyContext{};
};

#endif // __SIR_NATIVERENDERINGGLXCONTEXT_H__
