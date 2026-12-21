#include "SIRGLSharedBuffer.h"

SIRGLSharedBuffer::SIRGLSharedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderSharedBuffer( pDevice, rDesc ),
	  SIRGLMappedBuffer(
		  pDevice,
		  rDesc,
		  GL_CLIENT_STORAGE_BIT | GL_MAP_WRITE_BIT | GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT,
		  GL_DYNAMIC_DRAW,
		  GL_MAP_READ_BIT | GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT
	  )
{
}
