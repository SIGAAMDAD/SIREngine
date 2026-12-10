#include "SIRGLDevice.h"
#include <Core/Console/SIRConsoleObject.h>

SIR_DEFINE_LOG_CATEGORY( LogGLDriver );

static SIRAutoConsoleVariable<bool> s_bGLDebugMessagesEnabled();

static void glDebugMessageCallback( GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar *message, const void *userParam )
{
}

SIRGLDevice::SIRGLDevice( void ) noexcept
{
	debugMessageCallback( glDebugMessageCallback, nullptr );
	debugMessageControl( GL_DEBUG_SOURCE_API, GL_DEBUG_TYPE_, GLenum severity, GLsizei count, const GLuint *ids, GLboolean SIREnabled );
}

SIRGLDevice::~SIRGLDevice() noexcept
{
}
