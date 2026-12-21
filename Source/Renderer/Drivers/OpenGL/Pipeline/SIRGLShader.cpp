#include "SIRGLShader.h"
#include "SIRGLDevice.h"
#include <Core/Strings/SIRString.h>
#include <Core/Diagnostics/Logging/SIRLogMacros.h>

SIR_DEFINE_LOG_CATEGORY( LogGLShader );

static GLenum getShaderStage( const SIRRenderShaderStage eStage )
{
	switch ( eStage ) {
	case SIRRenderShaderStage::Vertex:
		return GL_VERTEX_SHADER;
	case SIRRenderShaderStage::Fragment:
		return GL_FRAGMENT_SHADER;
	case SIRRenderShaderStage::Compute:
		return GL_COMPUTE_SHADER;
	case SIRRenderShaderStage::Geometry:
		return GL_GEOMETRY_SHADER;
	case SIRRenderShaderStage::Mesh:
		return GL_MESH_SHADER_EXT;
	case SIRRenderShaderStage::TessellationControl:
		return GL_TESS_CONTROL_SHADER;
	case SIRRenderShaderStage::TessellationEvaluation:
		return GL_TESS_EVALUATION_SHADER;

		// ray tracing shaders not supported in OpenGL
	case SIRRenderShaderStage::Task:
	case SIRRenderShaderStage::AnyHit:
	case SIRRenderShaderStage::Callable:
	case SIRRenderShaderStage::ClosestHit:
	case SIRRenderShaderStage::Intersection:
	case SIRRenderShaderStage::Miss:
	case SIRRenderShaderStage::RayGeneration:

	default:
		break;
	}
	return GL_INVALID_ENUM;
}

static bool loadShader( const SIRGLDevice& glDevice, const SIRRenderShaderDesc& rDesc )
{
	GLuint hShaderID = 0;
	const uint8_t *pData = rDesc.code.data();

	SIR_LOG_INFO( LogGLShader, "Compiling GLShader from source..." );
	glDevice.shaderSource( hShaderID, 1, reinterpret_cast<const GLchar *const *>( &pData ), nullptr );
	glDevice.compileShader( hShaderID );

	GLint eCompileStatus{};
	glDevice.getShaderiv( hShaderID, GL_COMPILE_STATUS, &eCompileStatus );
	if ( eCompileStatus != GL_NO_ERROR ) {
		char szErrorString[256];
		GLsizei nLength{};

		glDevice.getShaderInfoLog( hShaderID, sizeof( szErrorString ), &nLength, szErrorString );
		SIR_LOG_ERROR( LogGLShader, "GLShader compilation error (status:{}), {}", eCompileStatus, szErrorString );

		return false;
	}

	return true;
}

SIRGLShader::SIRGLShader( const SIRSharedPtr<SIRRenderDevice>& device, const SIRRenderShaderDesc& rDesc ) noexcept
	: SIRRenderShader( device, rDesc )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	SIR_LOG_INFO( LogGLShader, "Loading GLShader {}.", rDesc.name );

	const GLenum eStage = getShaderStage( rDesc.eStage );
	const uint8_t *pData = rDesc.code.data();

	m_hShaderID = glDevice.createShaderProgramv( eStage, 1, reinterpret_cast<const GLchar *const *>( &pData ) );

	if ( glDevice.supportsCapability( SIRGLExtension::GLSpirv ) ) {
		glDevice.shaderBinary( 1, &m_hShaderID, GL_SHADER_BINARY_FORMAT_SPIR_V, rDesc.code.data(), static_cast<GLsizei>( rDesc.code.size() ) );
	} else if ( !loadShader( glDevice, rDesc ) ) {
		SIR_LOG_ERROR( LogGLShader, "Failed to load GLShader {}.", rDesc.name );
		return;
	}

	SIR_LOG_INFO( LogGLShader, "...Finished loading GLShader {}.", rDesc.name );
}

SIRGLShader::~SIRGLShader() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hShaderID != 0 ) {
		glDevice.deleteShader( m_hShaderID );
		m_hShaderID = 0;
	}
}
