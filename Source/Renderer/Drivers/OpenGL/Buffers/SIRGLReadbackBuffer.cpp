#include "SIRGLReadbackBuffer.h"

SIRGLReadbackBuffer::SIRGLReadbackBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  SIRRenderBuffer( pDevice, rDesc ),
	  SIRRenderMappedBuffer( pDevice, rDesc ),
	  SIRRenderReadbackBuffer(),
	  SIRGLMappedBuffer(
		  pDevice,
		  rDesc,
		  GL_CLIENT_STORAGE_BIT | GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT,
		  GL_DYNAMIC_DRAW,
		  GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT
	  )
{
}
