#include "SIRGLRenderPassAttachment.h"

SIRGLRenderRenderPassAttachment::SIRGLRenderRenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
	: SIRRenderRenderPassAttachment( pDevice, rDesc ),
	  SIRGLTexture( pDevice, rDesc )
{
}