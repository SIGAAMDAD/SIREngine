#include "SIRGLState.h"
#include "SIRGLDevice.h"
#include "SIRGLUtilities.h"
#include <gl/glext.h>

SIRGLState::SIRGLState( const SIRGLDevice *pGLDevice, const SIRContainerAllocator *pALlocator ) noexcept
	: m_pGLDevice( pGLDevice )
{
	m_BoundBuffers[GL_ARRAY_BUFFER] = 0;
	m_BoundBuffers[GL_ELEMENT_ARRAY_BUFFER] = 0;
	m_BoundBuffers[GL_UNIFORM_BUFFER] = 0;
	m_BoundBuffers[GL_SHADER_STORAGE_BUFFER] = 0;
	m_BoundBuffers[GL_DRAW_INDIRECT_BUFFER] = 0;
	m_BoundBuffers[GL_TRANSFORM_FEEDBACK_BUFFER] = 0;
	m_BoundBuffers[GL_QUERY_BUFFER] = 0;
}

void SIRGLState::bindProgram( const GLuint hProgramID ) noexcept
{
	if ( m_hCurrentProgramObject == hProgramID ) {
		return;
	}

	m_hCurrentProgramObject = hProgramID;
	if ( m_pGLDevice->supportsCapability( SIRGLExtension::SeparateShaderObjects ) ) {
		m_pGLDevice->bindProgramPipeline( hProgramID );
	} else {
		m_pGLDevice->useProgram( hProgramID );
	}
}

void SIRGLState::bindVertexArray( const GLuint hVaoID ) noexcept
{
	if ( m_hCurrentVertexArrayObject == hVaoID ) {
		return;
	}

	m_hCurrentVertexArrayObject = hVaoID;
	m_pGLDevice->bindVertexArray( hVaoID );
}

void SIRGLState::bindBuffer( const GLenum eSlot, const GLuint hBufferID ) noexcept
{
	GLuint *pBoundBuffer = m_BoundBuffers.find( eSlot );
	if ( pBoundBuffer == nullptr ) {
		SIR_LOG_ERROR( LogGLDriver, "Invalid GL buffer slot {}", eSlot );
		return;
	}

	if ( *pBoundBuffer == hBufferID ) {
		return;
	}

	SIR_LOG_DEBUG( LogGLDriver, "Binding GL buffer slot {} to buffer {}", eSlot, hBufferID );
	*pBoundBuffer = hBufferID;
	m_pGLDevice->bindBuffer( eSlot, hBufferID );
}

void SIRGLState::setCapability( GLenum eCapability, bool bEnabled ) noexcept
{
	if ( bEnabled ) {
		m_pGLDevice->enable( eCapability );
	} else {
		m_pGLDevice->disable( eCapability );
	}
}

void SIRGLState::bindDrawFramebuffer( const GLuint hFramebufferID ) noexcept
{
	if ( m_hCurrentDrawFramebufferObject == hFramebufferID ) {
		return;
	}

	m_hCurrentDrawFramebufferObject = hFramebufferID;
	m_pGLDevice->bindFramebuffer( GL_DRAW_FRAMEBUFFER, hFramebufferID );
}

void SIRGLState::bindReadFramebuffer( const GLuint hFramebufferID ) noexcept
{
	if ( m_hCurrentReadFramebufferObject == hFramebufferID ) {
		return;
	}

	m_hCurrentReadFramebufferObject = hFramebufferID;
	m_pGLDevice->bindFramebuffer( GL_READ_FRAMEBUFFER, hFramebufferID );
}

void SIRGLState::bindFramebuffer( const GLuint hFramebufferID ) noexcept
{
	if ( m_hCurrentFramebufferObject == hFramebufferID ) {
		return;
	}

	m_hCurrentFramebufferObject = hFramebufferID;
	m_pGLDevice->bindFramebuffer( GL_FRAMEBUFFER, hFramebufferID );
}

void SIRGLState::applyRasterizer( void ) noexcept
{
	if ( ( m_Dirty.eRasterizerMask & SIRGLRasterizerStateMask::CullMode ) != SIRGLRasterizerStateMask::None ) {
		const bool bCullEnabled = m_Dirty.rasterizer.eCullMode != SIRRenderCullMode::None;

		setCapability( GL_CULL_FACE, bCullEnabled );
		if ( bCullEnabled ) {
			m_pGLDevice->cullFace( m_Dirty.rasterizer.eCullMode == SIRRenderCullMode::Front ? GL_FRONT : GL_BACK );
		}

		m_Active.rasterizer.eCullMode = m_Dirty.rasterizer.eCullMode;
	}
	if ( ( m_Dirty.eRasterizerMask & SIRGLRasterizerStateMask::FillMode ) != SIRGLRasterizerStateMask::None ) {
		m_pGLDevice->polygonMode( GL_FRONT_AND_BACK, m_Dirty.rasterizer.eFillMode == SIRRenderFillMode::Wireframe ? GL_LINE : GL_FILL );

		m_Active.rasterizer.eFillMode = m_Dirty.rasterizer.eFillMode;
	}
	if ( ( m_Dirty.eRasterizerMask & SIRGLRasterizerStateMask::DepthBias ) != SIRGLRasterizerStateMask::None ) {
		m_pGLDevice->polygonOffsetClamp( m_Dirty.rasterizer.fSlopeScaledDepthBias, m_Dirty.rasterizer.fDepthBias, m_Dirty.rasterizer.fDepthBiasClamp );

		m_Active.rasterizer.fSlopeScaledDepthBias = m_Dirty.rasterizer.fSlopeScaledDepthBias;
		m_Active.rasterizer.fDepthBias = m_Dirty.rasterizer.fDepthBias;
		m_Active.rasterizer.fDepthBiasClamp = m_Dirty.rasterizer.fDepthBiasClamp;
	}
	if ( ( m_Dirty.eRasterizerMask & SIRGLRasterizerStateMask::DepthClip ) != SIRGLRasterizerStateMask::None ) {
		setCapability( GL_DEPTH_CLAMP, m_Dirty.rasterizer.bDepthClipEnabled );

		m_Active.rasterizer.bDepthClipEnabled = m_Dirty.rasterizer.bDepthClipEnabled;
	}
	if ( ( m_Dirty.eRasterizerMask & SIRGLRasterizerStateMask::FrontFace ) != SIRGLRasterizerStateMask::None ) {
		m_pGLDevice->frontFace( m_Dirty.rasterizer.eFrontFace == SIRRenderFrontFace::CounterClockwise ? GL_CCW : GL_CW );

		m_Active.rasterizer.eFrontFace = m_Dirty.rasterizer.eFrontFace;
	}

	m_Dirty.eRasterizerMask = SIRGLRasterizerStateMask::None;
}

void SIRGLState::applyDepthStencil( void ) noexcept
{
	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::DepthWrite ) != SIRGLDepthStencilStateMask::None ) {
		setCapability( GL_DEPTH_TEST, m_Dirty.depthStencil.bDepthWriteEnable );

		m_Active.depthStencil.bDepthWriteEnable = m_Dirty.depthStencil.bDepthWriteEnable;
	}
	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::DepthTestWrite ) != SIRGLDepthStencilStateMask::None ) {
		m_pGLDevice->depthMask( m_Dirty.depthStencil.bDepthTestWriteEnable ? GL_TRUE : GL_FALSE );

		m_Active.depthStencil.bDepthTestWriteEnable = m_Dirty.depthStencil.bDepthTestWriteEnable;
	}
	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::DepthFunc ) != SIRGLDepthStencilStateMask::None ) {
		m_pGLDevice->depthFunc( SIRGLUtilities::toGLCompareFunc( m_Dirty.depthStencil.eDepthCompareOp ) );

		m_Active.depthStencil.eDepthCompareOp = m_Dirty.depthStencil.eDepthCompareOp;
	}

	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::StencilTest ) != SIRGLDepthStencilStateMask::None ) {
		setCapability( GL_STENCIL_TEST, m_Dirty.depthStencil.bStencilTestEnable );

		m_Active.depthStencil.bStencilTestEnable = m_Dirty.depthStencil.bStencilTestEnable;
	}
	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::StencilWriteMask ) != SIRGLDepthStencilStateMask::None ) {
		m_pGLDevice->stencilMask( m_Dirty.depthStencil.eStencilWriteMask );

		m_Active.depthStencil.eStencilWriteMask = m_Dirty.depthStencil.eStencilWriteMask;
	}
	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::StencilFrontFaceOp ) != SIRGLDepthStencilStateMask::None ) {
		m_pGLDevice->stencilFuncSeparate(
			GL_FRONT,
			SIRGLUtilities::toGLCompareFunc( m_Dirty.depthStencil.eFrontFace.eCompareOp ),
			m_Dirty.dynamicState.eStencilReference,
			m_Dirty.depthStencil.eStencilReadMask
		);

		m_pGLDevice->stencilOpSeparate(
			GL_FRONT,
			SIRGLUtilities::toGLStencilOp( m_Dirty.depthStencil.eFrontFace.eFailOp ),
			SIRGLUtilities::toGLStencilOp( m_Dirty.depthStencil.eFrontFace.eDepthFailOp ),
			SIRGLUtilities::toGLStencilOp( m_Dirty.depthStencil.eFrontFace.ePassOp )
		);

		m_Active.depthStencil.eFrontFace = m_Dirty.depthStencil.eFrontFace;
	}
	if ( ( m_Dirty.eDepthStencilMask & SIRGLDepthStencilStateMask::StencilBackFaceOp ) != SIRGLDepthStencilStateMask::None ) {
		m_pGLDevice->stencilFuncSeparate(
			GL_BACK,
			SIRGLUtilities::toGLCompareFunc( m_Dirty.depthStencil.eBackFace.eCompareOp ),
			m_Dirty.dynamicState.eStencilReference,
			m_Dirty.depthStencil.eStencilReadMask
		);

		m_pGLDevice->stencilOpSeparate(
			GL_BACK,
			SIRGLUtilities::toGLStencilOp( m_Dirty.depthStencil.eBackFace.eFailOp ),
			SIRGLUtilities::toGLStencilOp( m_Dirty.depthStencil.eBackFace.eDepthFailOp ),
			SIRGLUtilities::toGLStencilOp( m_Dirty.depthStencil.eBackFace.ePassOp )
		);

		m_Active.depthStencil.eBackFace = m_Dirty.depthStencil.eBackFace;
	}

	m_Dirty.eDepthStencilMask = SIRGLDepthStencilStateMask::None;
}

void SIRGLState::applyState( void ) noexcept
{
	applyRasterizer();
	applyDepthStencil();
}
