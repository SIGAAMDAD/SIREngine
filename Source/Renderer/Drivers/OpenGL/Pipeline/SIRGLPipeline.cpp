#include "SIRGLPipeline.h"
#include "SIRGLDevice.h"
#include "SIRGLUtilities.h"

static bool toGLAttribute( SIRRenderPipelinePrimitiveType eType, GLenum& rType, GLint& rSize, GLboolean& rIntegral )
{
	rIntegral = GL_FALSE;

	switch ( eType ) {
		case SIRRenderPipelinePrimitiveType::Float32:
			rType = GL_FLOAT;
			rSize = 1;
			break;

		case SIRRenderPipelinePrimitiveType::Int16:
			rType = GL_SHORT;
			rSize = 1;
			rIntegral = GL_TRUE;
			break;

		case SIRRenderPipelinePrimitiveType::Int32:
			rType = GL_INT;
			rSize = 1;
			rIntegral = GL_TRUE;
			break;

		case SIRRenderPipelinePrimitiveType::UInt16:
			rType = GL_UNSIGNED_SHORT;
			rSize = 1;
			rIntegral = GL_TRUE;
			break;

		case SIRRenderPipelinePrimitiveType::UInt32:
			rType = GL_UNSIGNED_INT;
			rSize = 1;
			rIntegral = GL_TRUE;
			break;

		case SIRRenderPipelinePrimitiveType::Vec2:
			rType = GL_FLOAT;
			rSize = 2;
			break;

		case SIRRenderPipelinePrimitiveType::Vec3:
			rType = GL_FLOAT;
			rSize = 3;
			break;

		case SIRRenderPipelinePrimitiveType::Vec4:
			rType = GL_FLOAT;
			rSize = 4;
			break;

		case SIRRenderPipelinePrimitiveType::UVec2:
			rType = GL_UNSIGNED_INT;
			rIntegral = GL_TRUE;
			rSize = 2;
			break;

		case SIRRenderPipelinePrimitiveType::UVec3:
			rType = GL_UNSIGNED_INT;
			rIntegral = GL_TRUE;
			rSize = 3;
			break;

		case SIRRenderPipelinePrimitiveType::UVec4:
			rType = GL_UNSIGNED_INT;
			rIntegral = GL_TRUE;
			rSize = 4;
			break;

		case SIRRenderPipelinePrimitiveType::IVec2:
			rType = GL_INT;
			rIntegral = GL_TRUE;
			rSize = 2;
			break;

		case SIRRenderPipelinePrimitiveType::IVec3:
			rType = GL_INT;
			rIntegral = GL_TRUE;
			rSize = 3;
			break;

		case SIRRenderPipelinePrimitiveType::IVec4:
			rType = GL_INT;
			rIntegral = GL_TRUE;
			rSize = 4;
			break;

		default:
			return false;
	}
	return true;
}

SIRGLPipeline::SIRGLPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept
	: SIRRenderPipeline( pDevice, rDesc ),
	  m_hVaoID( 0 ),
	  m_hProgramID( 0 )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.createProgramPipelines( 1, &m_hProgramID );

	// If we've got no traditional vertex input attributes, don't bother creating the VAO.
	if ( rDesc.shaderInput.bindings.size() == 0 ) {
		return;
	}

	glDevice.createVertexArrays( 1, &m_hVaoID );

	for ( uint32_t iAttribute = 0; iAttribute < rDesc.shaderInput.bindings.size(); iAttribute++ ) {
		const SIRRenderVertexAttributeBinding& rAttribute = rDesc.shaderInput.bindings[iAttribute];
		GLenum eType = GL_INVALID_ENUM;
		GLint nSize = GL_INVALID_VALUE;
		GLboolean bIntegral = GL_FALSE;

		if ( !toGLAttribute( rAttribute.eType, eType, nSize, bIntegral ) ) {
			continue; // should this be fatal?
		}

		glDevice.enableVertexArrayAttrib( m_hVaoID, iAttribute );
		if ( bIntegral ) {
			glDevice.vertexArrayAttribIFormat( m_hVaoID, iAttribute, nSize, eType, rAttribute.nOffset );
		} else {
			glDevice.vertexArrayAttribFormat( m_hVaoID, iAttribute, nSize, eType, rAttribute.bNormalized, rAttribute.nOffset );
		}
		glDevice.vertexArrayAttribBinding( m_hVaoID, iAttribute, rAttribute.nBinding );
	}
}

SIRGLPipeline::~SIRGLPipeline() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hVaoID != 0 ) {
		glDevice.deleteVertexArrays( 1, &m_hVaoID );
		m_hVaoID = 0;
	}
	if ( m_hProgramID != 0 ) {
		if ( glDevice.supportsCapability( SIRGLExtension::SeparateShaderObjects ) ) {
			glDevice.deleteProgramPipelines( 1, &m_hProgramID );
		} else {
			glDevice.deleteProgram( m_hProgramID );
		}
		m_hProgramID = 0;
	}
}

void SIRGLPipeline::bind( void ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.getState().bindVertexArray( m_hVaoID );
	glDevice.getState().bindProgram( m_hProgramID );

	m_pConstantsCache->flush();

	glDevice.getState().setDepthStencilState( m_DepthStencil );
	glDevice.getState().setRasterizerState( m_Rasterizer );
}
