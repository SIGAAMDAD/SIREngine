#include "SIRNativeRenderingWGLContext.h"
#include <wingdi.h>
#include <GL/glext.h>
#include <vector>

SIRNativeRenderingWGLContext::SIRNativeRenderingWGLContext( SIRSPSCEventRing<SIREventData, 0>& eventQueue ) noexcept
	: m_EventQueue( eventQueue )
{
}

bool SIRNativeRenderingWGLContext::initializeContext( const SIRGLContextConfig& config ) noexcept
{
	// Create bootstrap window for WGL context creation
	SIRWGLBootstrapWindow bootstrap;
	if ( !sirCreateWGLBootstrapWindow( &bootstrap ) ) {
		return false;
	}

	m_hDC = bootstrap.hDC;

	// Set up pixel format
	PIXELFORMATDESCRIPTOR pfd{};
	pfd.nSize = sizeof( pfd );
	pfd.nVersion = 1;
	pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | ( config.bDoubleBuffer ? PFD_DOUBLEBUFFER : 0 );
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cColorBits = static_cast<BYTE>( config.nRedSize + config.nGreenSize + config.nBlueSize + config.nAlphaSize );
	pfd.cDepthBits = static_cast<BYTE>( config.nDepthSize );
	pfd.cStencilBits = static_cast<BYTE>( config.nStencilSize );
	pfd.iLayerType = PFD_MAIN_PLANE;

	const int nPixelFormat = ChoosePixelFormat( m_hDC, &pfd );
	if ( nPixelFormat == 0 ) {
		sirDestroyWGLBootstrapWindow( &bootstrap );
		return false;
	}

	if ( !SetPixelFormat( m_hDC, nPixelFormat, &pfd ) ) {
		sirDestroyWGLBootstrapWindow( &bootstrap );
		return false;
	}

	// Create legacy context to get WGL extensions
	HGLRC hLegacyContext = wglCreateContext( m_hDC );
	if ( !hLegacyContext ) {
		sirDestroyWGLBootstrapWindow( &bootstrap );
		return false;
	}

	if ( !wglMakeCurrent( m_hDC, hLegacyContext ) ) {
		wglDeleteContext( hLegacyContext );
		sirDestroyWGLBootstrapWindow( &bootstrap );
		return false;
	}

	// Get WGL extension functions
	PFNWGLCREATECONTEXTATTRIBSARBPROC pfnCreateContextAttribsARB =
		reinterpret_cast<PFNWGLCREATECONTEXTATTRIBSARBPROC>( wglGetProcAddress( "wglCreateContextAttribsARB" ) );

	PFNWGLCHOOSEPIXELFORMATARBPROC pfnChoosePixelFormatARB =
		reinterpret_cast<PFNWGLCHOOSEPIXELFORMATARBPROC>( wglGetProcAddress( "wglChoosePixelFormatARB" ) );

	// Build attributes for modern context
	std::vector<int> attribList;
	attribList.push_back( WGL_CONTEXT_MAJOR_VERSION_ARB );
	attribList.push_back( static_cast<int>( config.nVersionMajor ) );
	attribList.push_back( WGL_CONTEXT_MINOR_VERSION_ARB );
	attribList.push_back( static_cast<int>( config.nVersionMinor ) );

	if ( config.bDebug ) {
		attribList.push_back( WGL_CONTEXT_FLAGS_ARB );
		attribList.push_back( WGL_CONTEXT_DEBUG_BIT_ARB );
	}
	if ( config.bForwardCompatible ) {
		attribList.push_back( WGL_CONTEXT_FLAGS_ARB );
		attribList.push_back( WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB );
	}

	// Note: Profile should be passed separately; for now default to Core
	int profile = WGL_CONTEXT_CORE_PROFILE_BIT_ARB;
	attribList.push_back( WGL_CONTEXT_PROFILE_MASK_ARB );
	attribList.push_back( profile );
	attribList.push_back( 0 );

	// Create modern context if extension available
	if ( pfnCreateContextAttribsARB ) {
		m_hContext = pfnCreateContextAttribsARB( m_hDC, 0, attribList.data() );
		if ( m_hContext ) {
			wglMakeCurrent( m_hDC, m_hContext );
			wglDeleteContext( hLegacyContext );
		}
	}

	if ( !m_hContext ) {
		// Fallback to legacy context
		m_hContext = hLegacyContext;
	}

	// Store legacy context config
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

	// Detect capabilities
	return detectCapabilities();
}

bool SIRNativeRenderingWGLContext::detectCapabilities( void ) noexcept
{
	if ( !m_hContext || !makeCurrent() ) {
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

const SIRGLContextCaps& SIRNativeRenderingWGLContext::getCaps( void ) const noexcept
{
	return m_Caps;
}

bool SIRNativeRenderingWGLContext::hasExtension( const char *pszName ) const noexcept
{
	if ( !pszName || !m_hContext ) return false;
	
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

bool SIRNativeRenderingWGLContext::hasProfile( SIRGLProfile profile ) const noexcept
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

bool SIRNativeRenderingWGLContext::makeCurrent( void ) noexcept
{
	return m_hContext && wglMakeCurrent( m_hDC, m_hContext );
}

bool SIRNativeRenderingWGLContext::releaseCurrent( void ) noexcept
{
	return wglMakeCurrent( nullptr, nullptr );
}

bool SIRNativeRenderingWGLContext::swapBuffers( void ) noexcept
{
	return m_hDC && SwapBuffers( m_hDC );
}

bool SIRNativeRenderingWGLContext::isCurrent( void ) const noexcept
{
	return m_hContext && wglGetCurrentContext() == m_hContext;
}

glProc_t SIRNativeRenderingWGLContext::getProcFunc( void ) noexcept
{
	return m_hContext ? reinterpret_cast<glProc_t>( wglGetProcAddress ) : nullptr;
}

const SIRGLContext& SIRNativeRenderingWGLContext::getLegacyContext( void ) const noexcept
{
	return m_LegacyContext;
}

SIRNativeRenderingContextKind SIRNativeRenderingWGLContext::getKind( void ) const noexcept
{
	return SIRNativeRenderingContextKind::OpenGL;
}

SIRNativeRenderingContextState SIRNativeRenderingWGLContext::getState( void ) const noexcept
{
	return m_hContext ? SIRNativeRenderingContextState::Ready : SIRNativeRenderingContextState::Uninitialized;
}

SIRNativeRenderingWGLContext::~SIRNativeRenderingWGLContext() noexcept
{
	if ( m_hContext ) {
		wglMakeCurrent( nullptr, nullptr );
		wglDeleteContext( m_hContext );
		m_hContext = nullptr;
	}
	if ( m_hDC ) {
		// Bootstrap window cleanup would be handled by caller
		m_hDC = nullptr;
	}
}
}