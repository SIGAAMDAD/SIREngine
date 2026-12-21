#include "SIRNativeRenderingGLXContext.h"
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <cstdio>
#include <cstring>

static SIRMutex s_ContextLock;
static GLXContext s_hCurrentContext = nullptr;

SIRNativeRenderingGLXContext::SIRNativeRenderingGLXContext( Display *pDisplay, Window hWindow ) noexcept
	: m_pDisplay( pDisplay ), m_hWindow( hWindow )
{
}

bool SIRNativeRenderingGLXContext::initializeContext( const SIRGLContextConfig& config ) noexcept
{
	if ( !m_pDisplay || !m_hWindow ) {
		return false;
	}

	// Build FBConfig attributes
	int szAttributes[] = {
		GLX_X_RENDERABLE, True,
		GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT,
		GLX_RENDER_TYPE, GLX_RGBA_BIT,
		GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR,
		GLX_RED_SIZE, config.nRedSize,
		GLX_GREEN_SIZE, config.nGreenSize,
		GLX_BLUE_SIZE, config.nBlueSize,
		GLX_ALPHA_SIZE, config.nAlphaSize,
		GLX_DEPTH_SIZE, config.nDepthSize,
		GLX_STENCIL_SIZE, config.nStencilSize,
		GLX_DOUBLEBUFFER, config.bDoubleBuffer ? True : False,
		GLX_FRAMEBUFFER_SRGB_CAPABLE_ARB, config.bSRGBCapable ? True : False,
		None
	};

	int nCount = 0;
	const int nScreen = DefaultScreen( m_hWindow );
	GLXFBConfig *pConfigurations = glXChooseFBConfig( m_pDisplay, nScreen, szAttributes, &nCount );
	if ( pConfigurations == nullptr || nCount == 0 ) {
		return false;
	}

	XVisualInfo *pVisual = glXGetVisualFromFBConfig( m_pDisplay, pConfigurations[0] );
	if ( pVisual == nullptr ) {
		XFree( pConfigurations );
		return false;
	}

	m_hGLXWindow = glXCreateWindow( m_pDisplay, pConfigurations[0], m_hWindow, szAttributes );
	XFree( pConfigurations );
	XFree( pVisual );

	if ( !m_hGLXWindow ) {
		return false;
	}

	// Get GLX extension functions
	typedef GLXContext ( *PFNGLXCREATECONTEXTATTRIBSARBPROC )( Display*, GLXFBConfig, GLXContext, Bool, const int* );
	typedef GLXFBConfig* ( *PFNGLXCHOOSEFBCONFIGPROC )( Display*, int, const int*, int* );

	PFNGLXCREATECONTEXTATTRIBSARBPROC glXCreateContextAttribsARB =
		reinterpret_cast<PFNGLXCREATECONTEXTATTRIBSARBPROC>( glXGetProcAddress( reinterpret_cast<const GLubyte*>( "glXCreateContextAttribsARB" ) ) );

	// Build context attributes
	std::vector<int> contextAttribs;
	contextAttribs.push_back( GLX_CONTEXT_MAJOR_VERSION_ARB );
	contextAttribs.push_back( static_cast<int>( config.nVersionMajor ) );
	contextAttribs.push_back( GLX_CONTEXT_MINOR_VERSION_ARB );
	contextAttribs.push_back( static_cast<int>( config.nVersionMinor ) );

	if ( config.bDebug ) {
		contextAttribs.push_back( GLX_CONTEXT_FLAGS_ARB );
		contextAttribs.push_back( GLX_CONTEXT_DEBUG_BIT_ARB );
	}
	if ( config.bForwardCompatible ) {
		contextAttribs.push_back( GLX_CONTEXT_FLAGS_ARB );
		contextAttribs.push_back( GLX_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB );
	}

	int profile = 0;
	switch ( config.nVersionMajor ) {
	case 0: profile = GLX_CONTEXT_CORE_PROFILE_BIT_ARB; break;
	case 1: profile = GLX_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB; break;
	case 2: profile = GLX_CONTEXT_ES_PROFILE_BIT_ARB; break;
	default: profile = GLX_CONTEXT_CORE_PROFILE_BIT_ARB; break;
	}
	contextAttribs.push_back( GLX_CONTEXT_PROFILE_MASK_ARB );
	contextAttribs.push_back( profile );
	contextAttribs.push_back( 0 );

	// Create context
	if ( glXCreateContextAttribsARB ) {
		m_hContext = glXCreateContextAttribsARB( m_pDisplay, pConfigurations[0], 0, True, contextAttribs.data() );
	} else {
		// Fallback to legacy glXCreateNewContext
		m_hContext = glXCreateNewContext( m_pDisplay, pConfigurations[0], GLX_RGBA_TYPE, 0, True );
	}

	if ( !m_hContext ) {
		return false;
	}

	// Store legacy config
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

bool SIRNativeRenderingGLXContext::detectCapabilities( void ) noexcept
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

const SIRGLContextCaps& SIRNativeRenderingGLXContext::getCaps( void ) const noexcept
{
	return m_Caps;
}

bool SIRNativeRenderingGLXContext::hasExtension( const char *pszName ) const noexcept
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

bool SIRNativeRenderingGLXContext::hasProfile( SIRGLProfile profile ) const noexcept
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

bool SIRNativeRenderingGLXContext::makeCurrent( void ) noexcept
{
	Bool bSuccess = glXMakeContextCurrent( m_pDisplay, m_hGLXWindow, m_hGLXWindow, m_hContext );
	if ( !bSuccess ) {
		return false;
	}

	const SIRScopedLock<SIRMutex> lock( s_ContextLock );
	s_hCurrentContext = m_hContext;

	return bSuccess;
}

bool SIRNativeRenderingGLXContext::releaseCurrent( void ) noexcept
{
	const SIRScopedLock<SIRMutex> lock( s_ContextLock );
	if ( s_hCurrentContext == nullptr ) {
		return false;
	}

	glXMakeContextCurrent( m_pDisplay, m_hGLXWindow, m_hGLXWindow, nullptr );
	s_hCurrentContext = nullptr;

	return true;
}

bool SIRNativeRenderingGLXContext::swapBuffers( void ) noexcept
{
	glXSwapBuffers( m_pDisplay, m_hGLXWindow );
	return true;
}

bool SIRNativeRenderingGLXContext::isCurrent( void ) const noexcept
{
	const SIRScopedLock<SIRMutex> lock( s_ContextLock );
	return m_hContext == s_hCurrentContext;
}

glProc_t SIRNativeRenderingGLXContext::getProcFunc( void ) noexcept
{
	return m_hContext ? reinterpret_cast<glProc_t>( glXGetProcAddress ) : nullptr;
}

const SIRGLContext& SIRNativeRenderingGLXContext::getLegacyContext( void ) const noexcept
{
	return m_LegacyContext;
}

SIRNativeRenderingContextKind SIRNativeRenderingGLXContext::getKind( void ) const noexcept
{
	return SIRNativeRenderingContextKind::OpenGL;
}

SIRNativeRenderingContextState SIRNativeRenderingGLXContext::getState( void ) const noexcept
{
	return m_hContext ? SIRNativeRenderingContextState::Ready : SIRNativeRenderingContextState::Uninitialized;
}

SIRNativeRenderingGLXContext::~SIRNativeRenderingGLXContext() noexcept
{
	if ( m_hContext ) {
		glXMakeContextCurrent( m_pDisplay, 0, 0, 0 );
		glXDestroyContext( m_pDisplay, m_hContext );
		m_hContext = nullptr;
	}
	if ( m_hGLXWindow ) {
		glXDestroyWindow( m_pDisplay, m_hGLXWindow );
		m_hGLXWindow = 0;
	}
}
