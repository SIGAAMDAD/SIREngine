#include "SIRGLMappedBuffer.h"
#include "Renderer/Drivers/OpenGL/SIRGLDevice.h"
#include "Renderer/RHI/SIRRenderTypes.h"

SIRGLMappedBuffer::SIRGLMappedBuffer(
	const SIRSharedPtr<SIRRenderDevice>& pDevice,
	const SIRRenderBufferDesc& rDesc,
	const GLbitfield eStorageFlags,
	const GLenum eUsageFlags,
	const GLenum eMapFlags
) noexcept
	: SIRRenderMappedBuffer( pDevice, rDesc ),
	  SIRGLBuffer( pDevice, rDesc ),
	  m_eMapFlags( eMapFlags )
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	const GLsizeiptr nBufferSize = static_cast<GLsizeiptr>( rDesc.nSizeBytes );

	if ( glDevice.supportsCapability( SIRGLExtension::BufferStorage ) ) {
		if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
			glDevice.namedBufferStorage( m_hBufferID, nBufferSize, rDesc.data.data(), eStorageFlags );
		} else {
			glDevice.getState().bindBuffer( m_eTarget, m_hBufferID );
			glDevice.bufferStorage( m_eTarget, nBufferSize, rDesc.data.data(), eStorageFlags );
		}
	} else {
		if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
			glDevice.namedBufferData( m_hBufferID, nBufferSize, rDesc.data.data(), eUsageFlags );
		} else {
			glDevice.getState().bindBuffer( m_eTarget, m_hBufferID );
			glDevice.bufferData( m_eTarget, nBufferSize, rDesc.data.data(), eUsageFlags );
		}
	}
}

SIRGLMappedBuffer::~SIRGLMappedBuffer() noexcept
{
	if ( m_pMapping == nullptr ) {
		return;
	}

	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
		glDevice.unmapNamedBuffer( m_hBufferID );
	} else {
		glDevice.getState().bindBuffer( m_eTarget, m_hBufferID );
		glDevice.unmapBuffer( m_eTarget );
	}
	m_pMapping = nullptr;
}

SIRRenderResult SIRGLMappedBuffer::map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
		glDevice.mapNamedBuffer( m_hBufferID, m_eMapFlags );
	} else {
		glDevice.getState().bindBuffer( m_eTarget, m_hBufferID );
		glDevice.mapBuffer( m_eTarget, m_eMapFlags );
	}

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flush( const SIRRenderBufferRange& rRange ) noexcept
{
	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	m_pfnFlushInternal( glDevice, rRange );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::invalidate( const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushCoherent( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushMappedUnsynchronized( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushMappedInvalidateRange( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushInvalidate( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushOrphan( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushMappedUnsynchronizedDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushMappedInvalidateRangeDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushInvalidateDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLMappedBuffer::flushOrphanDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept
{
	return SIRRenderResult::Success;
}
