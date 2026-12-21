#include "SIRGLUploadBuffer.h"

SIRGLUploadBuffer::SIRGLUploadBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  SIRRenderBuffer( pDevice, rDesc ),
	  SIRRenderMappedBuffer( pDevice, rDesc ),
	  SIRRenderUploadBuffer(),
	  SIRGLMappedBuffer(
		  pDevice,
		  rDesc,
		  GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT,
		  GL_DYNAMIC_DRAW,
		  GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT
	  )
{
}
