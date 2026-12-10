#include "SIRGLBuffer.h"
#include "Core/Platform/SIRCompiler.h"
#include "Renderer/RHI/SIRRenderTypes.h"
#include "SIRGLDevice.h"
#include <gl/glext.h>

static GLenum toGLBufferTarget( SIRRenderBufferType eType )
{
	switch ( eType ) {
	case SIRRenderBufferType::VertexBuffer:
		return GL_ARRAY_BUFFER;
	case SIRRenderBufferType::IndexBuffer:
		return GL_ELEMENT_ARRAY_BUFFER;
	case SIRRenderBufferType::IndirectBuffer:
		return GL_DRAW_INDIRECT_BUFFER;
	case SIRRenderBufferType::StorageBuffer:
		return GL_SHADER_STORAGE_BUFFER;
	case SIRRenderBufferType::UniformBuffer:
		return GL_UNIFORM_BUFFER;
	case SIRRenderBufferType::QueryBuffer:
		return GL_QUERY_BUFFER;
	case SIRRenderBufferType::ReadbackBuffer:
		return GL_TRANSFORM_FEEDBACK_BUFFER;
	}
	return GL_INVALID_ENUM;
}

static GLbitfield toGLMapFlags( SIRRenderBufferMapFlags eMapFlags )
{
	GLbitfield eFlags = 0;

	if ( ( eMapFlags & SIRRenderBufferMapFlags::Read ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_READ_BIT;
	}
	if ( ( eMapFlags & SIRRenderBufferMapFlags::Write ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_WRITE_BIT;
	}
	if ( ( eMapFlags & SIRRenderBufferMapFlags::Coherent ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_COHERENT_BIT;
	}
	if ( ( eMapFlags & SIRRenderBufferMapFlags::Persistent ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_PERSISTENT_BIT | GL_MAP_UNSYNCHRONIZED_BIT;
	}

	return eFlags;
}

static GLbitfield toGLStorageFlags( const SIRRenderBufferMemory eMemory, SIRRenderBufferMapFlags eMapFlags )
{
	GLenum eFlags = 0;

	if ( ( eMapFlags & SIRRenderBufferMapFlags::Read ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_READ_BIT;
	}
	if ( ( eMapFlags & SIRRenderBufferMapFlags::Write ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_WRITE_BIT;
	}
	if ( ( eMapFlags & SIRRenderBufferMapFlags::Coherent ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_COHERENT_BIT;
	}
	if ( ( eMapFlags & SIRRenderBufferMapFlags::Persistent ) != SIRRenderBufferMapFlags::None ) {
		eFlags |= GL_MAP_PERSISTENT_BIT;
	}

	switch ( eMemory ) {
	case SIRRenderBufferMemory::Automatic:
	case SIRRenderBufferMemory::DevicePreferred:
		break;

	case SIRRenderBufferMemory::HostCachedPreferred:
	case SIRRenderBufferMemory::HostPreferred:
	case SIRRenderBufferMemory::HostWriteCombinedPreferred:
		eFlags |= GL_CLIENT_STORAGE_BIT;
		break;
	}

	return eFlags;
}

SIRGLBuffer::SIRGLBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderBuffer( pDevice, rDesc ),
	  m_hBufferID( 0 ),
	  m_eTarget( toGLBufferTarget( rDesc.eType ) ),
	  m_eMapFlags( toGLMapFlags( rDesc.eMemoryAccess, rDesc.eSupportedLockModes ) )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	const GLbitfield eStorageFlags = toGLStorageFlags( rDesc.eMemory, rDesc.eMapFlags );

	glDevice.createBuffers( 1, &m_hBufferID );
	glDevice.namedBufferStorage( m_hBufferID, static_cast<GLsizeiptr>( rDesc.nSizeBytes ), rDesc.data.data(), eStorageFlags );

	m_pStorage = glDevice.mapNamedBuffer( m_hBufferID, toGLMapFlags( rDesc.eMapFlags ) );
	if ( m_pStorage == nullptr ) {
	}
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

SIRRenderResult SIRGLBuffer::map( uint64_t nSizeBytes, uint64_t nOffsetBytes, void **ppMapping ) noexcept
{
	if ( nSizeBytes == 0 ) {
		return SIRRenderResult::Success;
	}
	if ( nSizeBytes + nOffsetBytes >= m_nSize ) {
		return SIRRenderResult::InvalidArgument;
	}

	*ppMapping = reinterpret_cast<void *>( reinterpret_cast<uint8_t *>( m_pStorage ) + nOffsetBytes );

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
