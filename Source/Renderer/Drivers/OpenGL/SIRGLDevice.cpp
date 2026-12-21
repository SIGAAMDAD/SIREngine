#include "SIRGLDevice.h"
#include <Core/Console/SIRConsoleObject.h>

SIR_DEFINE_LOG_CATEGORY( LogGLDriver );

static SIRAutoConsoleVariable<bool> s_bGLDebugMessagesEnabled();

static void glDebugMessageCallback( GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar *message, const void *userParam )
{
}

SIRGLDevice::SIRGLDevice( const SIRSharedPtr<SIRResourceGraph>& pGraph ) noexcept
	: SIRRenderDevice( pGraph ),
	  m_State( this, nullptr ),
	  m_eCapabilities( SIRGLExtension::None )
{
	SIR_LOG_INFO( LogGLDriver, "Initializing OpenGL Driver..." );
	debugMessageCallback( glDebugMessageCallback, nullptr );
}
