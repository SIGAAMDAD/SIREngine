#include "SIRGLPipeline.h"
#include "SIRGLDevice.h"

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
	  m_hVaoID( 0 )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.createProgramPipelines( 1, &m_hPipelineObject );

	// If we've got no traditional vertex input attributes, don't bother creating the VAO.
	if ( rDesc.vertexInput.bindings.size() > 0 ) {
		if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
			glDevice.createVertexArrays( 1, &m_hVaoID );
		} else {
			glDevice.genVertexArrays( 1, &m_hVaoID );
			glDevice.bindVertexArray( m_hVaoID );
		}

		for ( uint32_t iAttribute = 0; iAttribute < rDesc.vertexInput.bindings.size(); iAttribute++ ) {
			const SIRRenderVertexAttributeBinding& rAttribute = rDesc.vertexInput.bindings[iAttribute];
			GLenum eType = GL_INVALID_ENUM;
			GLint nSize = GL_INVALID_VALUE;
			GLboolean bIntegral = GL_FALSE;

			if ( !toGLAttribute( rAttribute.eType, eType, nSize, bIntegral ) ) {
				continue; // should this be fatal?
			}

			if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
				glDevice.enableVertexArrayAttrib( m_hVaoID, iAttribute );
				if ( bIntegral ) {
					glDevice.vertexArrayAttribIFormat( m_hVaoID, iAttribute, nSize, eType, rAttribute.nOffset );
				} else {
					glDevice.vertexArrayAttribFormat( m_hVaoID, iAttribute, nSize, eType, rAttribute.bNormalized, rAttribute.nOffset );
				}
				glDevice.vertexArrayAttribBinding( m_hVaoID, iAttribute, rAttribute.nBinding );
			} else {
				glDevice.enableVertexAttribArray( iAttribute );

				if ( bIntegral ) {
					glDevice.vertexAttribPointer(
						iAttribute,
						nSize,
						eType,
						rAttribute.bNormalized,
						static_cast<GLsizei>( rAttribute.nStride ),
						reinterpret_cast<const void *>( static_cast<uintptr_t>( rAttribute.nOffset ) )
					);
				} else {
					glDevice.vertexAttribIPointer(
						iAttribute,
						nSize,
						eType,
						static_cast<GLsizei>( rAttribute.nStride ),
						reinterpret_cast<const void *>( static_cast<uintptr_t>( rAttribute.nOffset ) )
					);
				}
				glDevice.vertexAttribBinding( iAttribute, rAttribute.nBinding );
			}
		}
	}
}

SIRGLPipeline::~SIRGLPipeline() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hVaoID != 0 ) {
		glDevice.deleteVertexArrays( 1, &m_hVaoID );
		m_hVaoID = 0;
	}
}

void SIRGLPipeline::bind( void ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.clipControl( GL_LOWER_LEFT, GL_ZERO_TO_ONE );
	glDevice.clearDepth( 0.0f );
	glDevice.depthFunc( GL_GREATER );

	if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
		return;
	}

	glDevice.getState().bindVao( m_hVaoID );
	glDevice.bindProgramPipeline( m_hPipelineObject );
}

void SIRGLPipeline::unbind( void ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
		return;
	}

	glDevice.getState().unbindVao();
}
