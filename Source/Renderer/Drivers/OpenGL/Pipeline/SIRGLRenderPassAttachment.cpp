#include "SIRGLRenderPassAttachment.h"
#include "../SIRGLDevice.h"

SIRGLRenderPassAttachment::SIRGLRenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassAttachmentDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  SIRRenderRenderPassAttachment( pDevice, rDesc ),
	  SIRGLTexture( pDevice, rDesc.texture )
{
}

SIRRenderResult SIRGLRenderPassAttachment::attach( const GLuint hFramebufferID ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_eSlot != SIRRenderRenderPassAttachmentSlot::DepthStencil ) {
		glDevice.namedFramebufferTexture( hFramebufferID, GL_COLOR_ATTACHMENT0 + static_cast<GLenum>( m_eSlot ), m_hTextureID, 0 );
	} else {
		glDevice.namedFramebufferTexture( hFramebufferID, GL_DEPTH_STENCIL_ATTACHMENT, m_hTextureID, 0 );
	}

	return SIRRenderResult::Success;
}
