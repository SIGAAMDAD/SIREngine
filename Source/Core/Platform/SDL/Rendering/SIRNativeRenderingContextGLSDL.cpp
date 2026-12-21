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

#include <Core/Platform/SDL/Rendering/SIRNativeRenderingContextGLSDL.h>
#include "SIRNativeWindowDriverSDL.h"
#include <SDL3/SDL.h>

SIRNativeRenderingContextGLSDL::~SIRNativeRenderingContextGLSDL() noexcept
{
	if ( shutdown() != SIRNativeRenderingContextResult::Success ) {
		abort();
	}
}

// SIRNativeRenderingGLContext interface
bool SIRNativeRenderingContextGLSDL::initializeContext( const SIRGLContextConfig& config ) noexcept
{
	if ( !SDL_IsMainThread() || ( SDL_WasInit( SDL_INIT_VIDEO ) & SDL_INIT_VIDEO ) == 0 ) {
		return false;
	}
	if ( config.nVersionMajor == 0 || config.nVersionMajor > INT32_MAX || config.nVersionMinor > INT32_MAX ) {
		return false;
	}

	// Map profile to SDL constant
	int32_t nProfile = 0;
	switch ( config.nVersionMajor ) {
	case 0: nProfile = SDL_GL_CONTEXT_PROFILE_CORE; break;
	case 1: nProfile = SDL_GL_CONTEXT_PROFILE_COMPATIBILITY; break;
	case 2: nProfile = SDL_GL_CONTEXT_PROFILE_ES; break;
	default: nProfile = SDL_GL_CONTEXT_PROFILE_CORE; break;
	}

	int32_t eFlags = 0;
	if ( config.bDebug ) {
		eFlags |= SDL_GL_CONTEXT_DEBUG_FLAG;
	}
	if ( config.bForwardCompatible ) {
		eFlags |= SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG;
	}
	if ( config.bRobustAccess ) {
		eFlags |= SDL_GL_CONTEXT_ROBUST_ACCESS_FLAG;
	}

	struct SIRAttribute
	{
		SDL_GLAttr eAttribute;
		int32_t nValue;
	};

	const SIRAttribute szAttributes[] = {
		{ SDL_GL_CONTEXT_MAJOR_VERSION, static_cast<int32_t>( config.nVersionMajor ) },
		{ SDL_GL_CONTEXT_MINOR_VERSION, static_cast<int32_t>( config.nVersionMinor ) },
		{ SDL_GL_CONTEXT_PROFILE_MASK, nProfile },
		{ SDL_GL_CONTEXT_FLAGS, eFlags },
		{ SDL_GL_CONTEXT_NO_ERROR, config.bNoError ? 1 : 0 },
		{ SDL_GL_DOUBLEBUFFER, config.bDoubleBuffer ? 1 : 0 },
		{ SDL_GL_RED_SIZE, config.nRedSize },
		{ SDL_GL_GREEN_SIZE, config.nGreenSize },
		{ SDL_GL_BLUE_SIZE, config.nBlueSize },
		{ SDL_GL_ALPHA_SIZE, config.nAlphaSize },
		{ SDL_GL_DEPTH_SIZE, config.nDepthSize },
		{ SDL_GL_STENCIL_SIZE, config.nStencilSize },
		{ SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, config.bSRGBCapable ? 1 : 0 }
	};

	SDL_GL_ResetAttributes();
	for ( uint32_t i = 0; i < sizeof( szAttributes ) / sizeof( szAttributes[0] ); ++i ) {
		if ( !SDL_GL_SetAttribute( szAttributes[i].eAttribute, szAttributes[i].nValue ) ) {
			SDL_GL_ResetAttributes();
			return false;
		}
	}

	// Create context (requires a window - will be created in initialize())
	// We defer actual context creation until initialize() which has the window
	// Store config for later use
	m_LegacyContext.nVersionMajor = config.nVersionMajor;
	m_LegacyContext.nVersionMinor = config.nVersionMinor;
	m_LegacyContext.nRedSize = config.nRedSize;
	m_LegacyContext.nGreenSize = config.nGreenSize;
	m_LegacyContext.nBlueSize = config.nBlueSize;
	m_LegacyContext.nAlphaSize = config.nAlphaSize;
	m_LegacyContext.nDepthSize = config.nDepthSize;
	m_LegacyContext.nStencilSize = config.nStencilSize;
	m_LegacyContext.bDebug = config.bDebug;
	m_LegacyContext.bForwardCompatibile = config.bForwardCompatible;
	m_LegacyContext.bRobustAccess = config.bRobustAccess;
	m_LegacyContext.bNoError = config.bNoError;
	m_LegacyContext.bDoubleBuffer = config.bDoubleBuffer;

	return true;
}

bool SIRNativeRenderingContextGLSDL::detectCapabilities( void ) noexcept
{
	if ( !m_hGLContext || !makeCurrent() ) {
		return false;
	}

	// Query actual version
	const char *pszVersion = reinterpret_cast<const char*>( glGetString( GL_VERSION ) );
	const char *pszVendor = reinterpret_cast<const char*>( glGetString( GL_VENDOR ) );
	const char *pszRenderer = reinterpret_cast<const char*>( glGetString( GL_RENDERER ) );
	const char *pszShadingLanguageVersion = reinterpret_cast<const char*>( glGetString( GL_SHADING_LANGUAGE_VERSION ) );

	m_Caps.pszVersion = pszVersion;
	m_Caps.pszVendor = pszVendor;
	m_Caps.pszRenderer = pszRenderer;
	m_Caps.pszShadingLanguageVersion = pszShadingLanguageVersion;

	// Parse version
	if ( pszVersion ) {
		sscanf( pszVersion, "%u.%u", &m_Caps.nVersionMajor, &m_Caps.nVersionMinor );
	}

	// Query profile
	int nProfileMask = 0;
	glGetIntegerv( GL_CONTEXT_PROFILE_MASK, &nProfileMask );
	if ( nProfileMask & GL_CONTEXT_CORE_PROFILE_BIT ) {
		m_Caps.eProfile = SIRGLProfile::Core;
		m_Caps.bIsCoreProfile = true;
	} else if ( nProfileMask & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT ) {
		m_Caps.eProfile = SIRGLProfile::Compatibility;
		m_Caps.bIsCompatibilityProfile = true;
	} else if ( nProfileMask & GL_CONTEXT_ES_PROFILE_BIT ) {
		m_Caps.eProfile = SIRGLProfile::Embedded;
		m_Caps.bIsESProfile = true;
	}

	// Query flags
	int nFlags = 0;
	glGetIntegerv( GL_CONTEXT_FLAGS, &nFlags );
	m_Caps.bDebug = ( nFlags & GL_CONTEXT_FLAG_DEBUG_BIT ) != 0;
	m_Caps.bForwardCompatible = ( nFlags & GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT ) != 0;
	m_Caps.bRobustAccess = ( nFlags & GL_CONTEXT_FLAG_ROBUST_ACCESS_BIT ) != 0;

	// Query buffer sizes
	glGetIntegerv( GL_RED_BITS, &m_Caps.nRedSize );
	glGetIntegerv( GL_GREEN_BITS, &m_Caps.nGreenSize );
	glGetIntegerv( GL_BLUE_BITS, &m_Caps.nBlueSize );
	glGetIntegerv( GL_ALPHA_BITS, &m_Caps.nAlphaSize );
	glGetIntegerv( GL_DEPTH_BITS, &m_Caps.nDepthSize );
	glGetIntegerv( GL_STENCIL_BITS, &m_Caps.nStencilSize );
	glGetIntegerv( GL_DOUBLEBUFFER, reinterpret_cast<GLint*>( &m_Caps.bDoubleBuffer ) );

	// Query extensions
	m_Caps.bKHRDebug = hasExtension( "GL_KHR_debug" );
	m_Caps.bARBRobustness = hasExtension( "GL_ARB_robustness" );
	m_Caps.bKHRRobustness = hasExtension( "GL_KHR_robustness" );
	m_Caps.bARBTextureStorage = hasExtension( "GL_ARB_texture_storage" );
	m_Caps.bARBVertexArrayObject = hasExtension( "GL_ARB_vertex_array_object" );
	m_Caps.bKHRContextFlushControl = hasExtension( "GL_KHR_context_flush_control" );

	// Check SRGB capability
	m_Caps.bSRGBCapable = hasExtension( "GL_EXT_sRGB" ) || hasExtension( "GL_ARB_framebuffer_sRGB" );

	releaseCurrent();
	return true;
}

const SIRGLContextCaps& SIRNativeRenderingContextGLSDL::getCaps( void ) const noexcept
{
	return m_Caps;
}

bool SIRNativeRenderingContextGLSDL::hasExtension( const char *pszName ) const noexcept
{
	if ( !pszName || !m_hGLContext ) return false;
	
	// Must be current to query extensions
	if ( !isCurrent() ) return false;

	GLint nExtensions = 0;
	glGetIntegerv( GL_NUM_EXTENSIONS, &nExtensions );
	for ( GLint i = 0; i < nExtensions; ++i ) {
		const char *pszExt = reinterpret_cast<const char*>( glGetStringi( GL_EXTENSIONS, static_cast<GLuint>( i ) ) );
		if ( pszExt && strcmp( pszExt, pszName ) == 0 ) {
			return true;
		}
	}
	return false;
}

bool SIRNativeRenderingContextGLSDL::hasProfile( SIRGLProfile profile ) const noexcept
{
	switch ( profile ) {
	case SIRGLProfile::Core:
		return m_Caps.bIsCoreProfile;
	case SIRGLProfile::Compatibility:
		return m_Caps.bIsCompatibilityProfile;
	case SIRGLProfile::Embedded:
		return m_Caps.bIsESProfile;
	default:
		return false;
	}
}

// SIRNativeRenderingGLContext interface
bool SIRNativeRenderingContextGLSDL::makeCurrent( void ) noexcept
{
	return hasOwnerWindow() && m_hGLContext && SDL_GL_MakeCurrent( m_pDriver->getNativeWindow(), m_hGLContext );
}

bool SIRNativeRenderingContextGLSDL::releaseCurrent( void ) noexcept
{
	return hasOwnerWindow() && m_hGLContext && SDL_GL_GetCurrentContext() == m_hGLContext && SDL_GL_MakeCurrent( m_pDriver->getNativeWindow(), nullptr );
}

bool SIRNativeRenderingContextGLSDL::swapBuffers( void ) noexcept
{
	return hasOwnerWindow() && m_hGLContext && SDL_GL_GetCurrentContext() == m_hGLContext && SDL_GL_SwapWindow( m_pDriver->getNativeWindow() );
}

bool SIRNativeRenderingContextGLSDL::isCurrent( void ) const noexcept
{
	return m_hGLContext && SDL_GL_GetCurrentContext() == m_hGLContext;
}

glProc_t SIRNativeRenderingContextGLSDL::getProcFunc( void ) noexcept
{
	return m_hGLContext ? reinterpret_cast<glProc_t>( SDL_GL_GetProcAddress ) : nullptr;
}

const SIRGLContext& SIRNativeRenderingContextGLSDL::getLegacyContext( void ) const noexcept
{
	return m_LegacyContext;
}

// SIRNativeRenderingContextSDL interface
SIRNativeRenderingContextResult SIRNativeRenderingContextGLSDL::initialize( SIRNativeWindowDriverSDL& rDriver, SIRWindowHandle hWindow ) noexcept
{
	if ( m_pDriver || rDriver.m_bRenderAttached ) {
		return SIRNativeRenderingContextResult::NotReady;
	}
	SDL_Window *pWindow = rDriver.getNativeWindow();
	if ( !pWindow || ( SDL_GetWindowFlags( pWindow ) & SDL_WINDOW_OPENGL ) == 0 ) {
		return SIRNativeRenderingContextResult::InvalidWindow;
	}
	SDL_GLContext hContext = SDL_GL_CreateContext( pWindow );
	if ( !hContext ) {
		return SIRNativeRenderingContextResult::Failure;
	}
	m_hGLContext = hContext;
	m_hWindow = hWindow;
	m_pDriver = &rDriver;
	rDriver.m_bRenderAttached = true;
	m_eKind = SIRNativeRenderingContextKind::OpenGL;
	m_eState = SIRNativeRenderingContextState::Ready;

	// Detect capabilities after context creation
	if ( !detectCapabilities() ) {
		shutdown();
		return SIRNativeRenderingContextResult::Failure;
	}

	return SIRNativeRenderingContextResult::Success;
}

SIRNativeRenderingContextResult SIRNativeRenderingContextGLSDL::shutdown( void ) noexcept
{
	if ( !m_pDriver ) {
		return SIRNativeRenderingContextResult::Success;
	}
	if ( !hasOwnerWindow() ) {
		return SIRNativeRenderingContextResult::InvalidWindow;
	}
	if ( m_hGLContext ) {
		if ( !SDL_GL_DestroyContext( m_hGLContext ) ) {
			return SIRNativeRenderingContextResult::Failure;
		}
		m_hGLContext = nullptr;
	}
	m_pDriver->m_bRenderAttached = false;
	m_pDriver = nullptr;
	m_hWindow = {};
	m_eState = SIRNativeRenderingContextState::Destroyed;
	return SIRNativeRenderingContextResult::Success;
}

SDL_FunctionPointer SIRNativeRenderingContextGLSDL::getProcAddress( const char *pszName ) const noexcept
{
	return m_hGLContext && pszName && SDL_GL_GetCurrentContext() == m_hGLContext ? SDL_GL_GetProcAddress( pszName ) : nullptr;
}

// GLSDL-specific legacy API
bool SIRNativeRenderingContextGLSDL::configureOpenGL( const SIRGLContext& rConfig, SIRGLProfile eProfile ) noexcept
{
	SIRGLContextConfig config = rConfig;
	// Note: profile mapping from SIRGLProfile to config
	return initializeContext( config );
}