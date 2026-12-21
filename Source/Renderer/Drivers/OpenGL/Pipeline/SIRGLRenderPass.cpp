#include "SIRGLRenderPass.h"
#include <Core/Diagnostics/Logging/SIRLogMacros.h>
#include <Renderer/RHI/SIRRenderRenderPass.h>
#include <Renderer/RHI/SIRRenderRenderPassAttachment.h>
#include "SIRGLDevice.h"
#include "SIRGLUtilities.h"
#include "SIRGLRenderPassAttachment.h"

static const char *framebufferStatusToString( const GLenum eStatus )
{
	switch ( eStatus ) {
		case GL_FRAMEBUFFER_UNDEFINED:
			return "GL_FRAMEBUFFER_UNDEFINED";
		case GL_FRAMEBUFFER_UNSUPPORTED:
			return "GL_FRAMEBUFFER_UNSUPPORTED";
		case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE:
			return "GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE";
		case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT:
			return "GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT";
		case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT:
			return "GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT";
		case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER:
			return "GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER";
		case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER:
			return "GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER";
		case GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS:
			return "GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS";
		default:
			break;
	}
	return "Unknown... Oh fuck";
}

SIRGLRenderPass::SIRGLRenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& rDesc ) noexcept
	: SIRRenderRenderPass( pDevice, rDesc ),
	  m_hFramebufferID( 0 )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.createFramebuffers( 1, &m_hFramebufferID );

	for ( uint32_t iAttachment = 0; iAttachment < rDesc.colorAttachments.size(); iAttachment++ ) {
		SIRResourceWritePtr<SIRRenderRenderPassAttachment> pAttachment( *pDevice->getGraph().get(), rDesc.colorAttachments[iAttachment] );
		static_cast<SIRGLRenderPassAttachment&>( *pAttachment.get() ).attach( m_hFramebufferID );
	}

	const GLenum eStatus = glDevice.checkNamedFramebufferStatus( m_hFramebufferID, GL_FRAMEBUFFER );
	if ( eStatus != GL_FRAMEBUFFER_COMPLETE ) {
		SIR_LOG_ERROR( LogGLDriver, "GLFramebuffer validation failed: {}", framebufferStatusToString( eStatus ) );
	}
}

SIRGLRenderPass::~SIRGLRenderPass() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hFramebufferID != 0 ) {
		glDevice.deleteFramebuffers( 1, &m_hFramebufferID );
		m_hFramebufferID = 0;
	}
}

SIRRenderResult SIRGLRenderPass::beginRender( void ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.bindFramebuffer( GL_FRAMEBUFFER, m_hFramebufferID );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLRenderPass::clear( const SIRRenderBufferMask eMask ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.bindFramebuffer( GL_FRAMEBUFFER, m_hFramebufferID );
	glDevice.clear( SIRGLUtilities::toGLBufferMask( eMask ) );
	glDevice.bufferPageCommitmentARB( GLenum target, GLintptr offset, GLsizeiptr size, GLboolean commit );
	glDevice.texPageCommitmentARB(
		GLenum target,
		GLint level,
		GLint xoffset,
		GLint yoffset,
		GLint zoffset,
		GLsizei width,
		GLsizei height,
		GLsizei depth,
		GLboolean commit
	);

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLRenderPass::endRender(
	SIRResourceWritePtr<SIRRenderRenderPass>& pResolve,
	const SIRRenderRect& rSrcRect,
	const SIRRenderRect& rDstRect
) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.bindFramebuffer( GL_FRAMEBUFFER, 0 );

	return SIRRenderResult::Success;
}
