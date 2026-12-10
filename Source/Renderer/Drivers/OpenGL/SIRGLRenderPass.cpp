#include "SIRGLRenderPass.h"
#include "SIRGLDevice.h"
#include "SIRGLRenderPassAttachment.h"

static GLbitfield toGLBufferMask( const SIRRenderBufferMask eMask )
{
	GLbitfield eFlags = 0;

	if ( ( eMask & SIRRenderBufferMask::Color ) != SIRRenderBufferMask::None ) {
		eFlags |= GL_COLOR_BUFFER_BIT;
	}
	if ( ( eMask & SIRRenderBufferMask::Depth ) != SIRRenderBufferMask::None ) {
		eFlags |= GL_DEPTH_BUFFER_BIT;
	}
	if ( ( eMask & SIRRenderBufferMask::Stencil ) != SIRRenderBufferMask::None ) {
		eFlags |= GL_STENCIL_BUFFER_BIT;
	}

	return eFlags;
}

SIRGLRenderPass::SIRGLRenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& rDesc ) noexcept
	: SIRRenderRenderPass( pDevice, rDesc )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.createFramebuffers( 1, &m_hFramebufferID );

	SIRResourceReadPtr<SIRRenderRenderPassAttachment> pDepthStencilAttachment;
	pDevice->getGraph()->lease( rDesc.hDepthStencilAttachment, SIRResourceGroup::Renderer, pDepthStencilAttachment, nullptr );
	if ( pDepthStencilAttachment->valid() ) {
		glDevice.framebufferTexture2D( GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, pDepthStencilAttachment->, 0 );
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

	glDevice.getState().bindFramebuffer( GL_FRAMEBUFFER, m_hFramebufferID );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLRenderPass::clear( const SIRRenderBufferMask eMask ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.getState().bindFramebuffer( GL_FRAMEBUFFER, m_hFramebufferID );
	glDevice.clear( toGLBufferMask( eMask ) );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLRenderPass::endRender( void ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.bindFramebuffer( GL_FRAMEBUFFER, 0 );

	return SIRRenderResult::Success;
}
