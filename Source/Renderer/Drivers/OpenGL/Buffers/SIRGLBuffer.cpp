#include "SIRGLBuffer.h"

SIRGLBuffer::SIRGLBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderBuffer( pDevice, rDesc )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
}

SIRGLBuffer::~SIRGLBuffer() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hBufferID != 0 ) {
		if ( m_pStorage != nullptr ) {
			glDevice.unmapNamedBuffer( m_hBufferID );
			m_pStorage = nullptr;
		}
		glDevice.deleteBuffers( 1, &m_hBufferID );
		m_hBufferID = 0;
	}
}

SIRRenderResult SIRGLBuffer::map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept
{
	if ( rRange.nSize == 0 ) {
		return SIRRenderResult::Success;
	}
	if ( rRange.nSize + rRange.nOffset >= m_nSize ) {
		return SIRRenderResult::InvalidArgument;
	}

	*ppMapping = reinterpret_cast<void *>( reinterpret_cast<uint8_t *>( m_pStorage ) + rRange.nOffset );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLBuffer::unmap( void ) noexcept
{
	// consider using GL_MAP_FLUSH_EXPLICIT_BIT?

	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLBuffer::invalidate( uint64_t nSizeBytes, uint64_t nOffsetBytes ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLBuffer::bind( void ) noexcept
{
	if ( m_hBufferID == 0 ) {
		// no buffer to bind
		return SIRRenderResult::Success;
	}

	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
		return SIRRenderResult::Success;
	}

	glDevice.getState().bind( m_eTarget, m_hBufferID );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRGLBuffer::unbind( void ) noexcept
{
	if ( m_hBufferID == 0 ) {
		// no buffer to bind
		return SIRRenderResult::Success;
	}

	SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( glDevice.supportsCapability( SIRGLExtension::DirectStateAccess ) ) {
		return SIRRenderResult::Success;
	}

	glDevice.getState().bind( m_eTarget, 0 );

	return SIRRenderResult::Success;
}
