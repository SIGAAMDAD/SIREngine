// BEGINNER'S GUIDE: this is the OpenGL implementation of the common memory
// interface. With staging SIREnabled, the CPU writes a persistently mapped buffer
// and OpenGL copies it into the arena. Without staging, OpenGL accepts the CPU
// bytes directly. Optional sparse pages control backing, not cache residency.
//
// OpenGL memory arena: one native buffer, optional sparse pages, and a
// bounded persistently mapped COPY_READ staging buffer. The GL executor owns
// the context, GLsync objects, monotonic completion sequence, and barriers.
// Logical-page residency belongs to SIRGPUPageCache. Sparse commitment controls
// physical backing only; it does not publish a shader-visible page-table entry.

#include "SIRGLMemoryManager.h"
#include "SIRGLDevice.h"
#include <Core/Console/SIRConsoleObject.h>

SIRGLMemoryManager::SIRGLMemoryManager( const SIRGLDevice& glDevice ) noexcept
	: m_GLDevice( glDevice )
{
}

SIRRenderMemoryStorage *SIRGLMemoryManager::allocate( const SIRRenderMemoryBudget eBudget, const uint64_t nSizeBytes ) noexcept
{
	SIRRenderMemoryStorage *pStorage = nullptr;

	return pStorage;
}

void SIRGLMemoryManager::createArena( SIRRenderMemoryStorage *const pStorage, const uint64_t nSizeBytes, const bool bGPUOnly ) noexcept
{
	GLuint hBufferID = 0;
	m_GLDevice.createBuffers( 1, &hBufferID );

	const GLbitfield eMapFlags = bGPUOnly ? 0 : GL_MAP_WRITE_BIT | GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_CLIENT_STORAGE_BIT;
	m_GLDevice.namedBufferStorage( hBufferID, static_cast<GLsizeiptr>( nSizeBytes ), nullptr, eMapFlags );
	if ( !bGPUOnly ) {
		pStorage->pMapping = m_GLDevice.mapNamedBufferRange(
			hBufferID, 0, static_cast<GLsizeiptr>( nSizeBytes ), GL_MAP_WRITE_BIT | GL_MAP_READ_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_PERSISTENT_BIT
		);
	}

	pStorage->pNativeHandle = reinterpret_cast<void *>( static_cast<uintptr_t>( hBufferID ) );
	pStorage->nSizeBytes = nSizeBytes;
}

/*
void SIRGLMemoryManager::createArena( SIRMemoryArenaDesc& rDesc )
{
}

class SIRGLMemoryManager final : public SIRGPUMemoryManager
{
public:
	explicit SIRGLMemoryManager( SIRGLExtension eExtensions )
		: m_features( eExtensions )
	{
	}

	~SIRGLMemoryManager() override
	{
		DestroyArena();
	}

	SIRMemoryCapabilities Capabilities() const override
	{
		SIRMemoryCapabilities result{};
		result.supportsSparsePages = m_features.sparseBuffer;
		result.supportsShaderAddressing = true;
		result.supportsPersistentCPUMap = m_features.persistentMapping;
		result.supportsDynamicStreaming = true;
		result.nativeSparsePageBytes = m_sparsePageSize;
		return result;
	}

	SIRGPUMemoryResult CreateArena( const SIRMemoryArenaDesc& desc ) override
	{
		if ( m_buffer != 0 || desc.capacityBytes == 0 || desc.logicalPageBytes == 0 || desc.capacityBytes > std::numeric_limits<uint64_t>::max() ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		if ( desc.backing == SIRMemoryBacking::Sparse && ( !m_features.sparseBuffer || !m_features.immutableBufferStorage ) ) {
			return SIRGPUMemoryResult::Unsupported;
		}
		const bool staging = desc.uploadRingBytes != 0;
		if ( staging && ( !m_features.persistentMapping || !m_features.immutableBufferStorage ) ) {
			return SIRGPUMemoryResult::Unsupported;
		}

		if ( desc.backing == SIRMemoryBacking::Sparse ) {
			GLint page = 0;
			glGetIntegerv( GL_SPARSE_BUFFER_PAGE_SIZE_ARB, &page );
			if ( page <= 0 || desc.capacityBytes % static_cast<uint64_t>( page ) != 0 ) {
				return SIRGPUMemoryResult::InvalidArgument;
			}
			m_sparsePageSize = static_cast<uint64_t>( page );
			m_committedPages.assign( static_cast<size_t>( desc.capacityBytes / m_sparsePageSize ), 0 );
		}

		if ( m_features.directStateAccess ) {
			glCreateBuffers( 1, &m_buffer );
		} else {
			glGenBuffers( 1, &m_buffer );
		}
		if ( !m_buffer ) {
			return SIRGPUMemoryResult::BackendFailure;
		}
		const GLbitfield flags = GL_DYNAMIC_STORAGE_BIT | ( desc.backing == SIRMemoryBacking::Sparse ? GL_SPARSE_STORAGE_BIT_ARB : 0 );
		if ( m_features.directStateAccess && m_features.immutableBufferStorage ) {
			glNamedBufferStorage( m_buffer, static_cast<GLsizeiptr>( desc.capacityBytes ), nullptr, flags );
		} else {
			glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
			if ( m_features.immutableBufferStorage ) {
				glBufferStorage( GL_ARRAY_BUFFER, static_cast<GLsizeiptr>( desc.capacityBytes ), nullptr, flags );
			} else {
				glBufferData( GL_ARRAY_BUFFER, static_cast<GLsizeiptr>( desc.capacityBytes ), nullptr, GL_DYNAMIC_DRAW );
			}
			glBindBuffer( GL_ARRAY_BUFFER, 0 );
		}
		if ( glGetError() != GL_NO_ERROR ) {
			DestroyArena();
			return SIRGPUMemoryResult::BackendFailure;
		}

		if ( staging ) {
			const SIRGPUMemoryResult result = CreateUploadBuffer( desc.uploadRingBytes );
			if ( result != SIRGPUMemoryResult::Ok ) {
				DestroyArena();
				return result;
			}
		}
		m_desc = desc;
		m_committedBytes = desc.backing == SIRMemoryBacking::Fixed ? desc.capacityBytes : 0;
		return SIRGPUMemoryResult::Ok;
	}

	SIRGPUMemoryResult UploadRange( SIRMemoryRange range, const void *bytes, SIRGPUTransferTicket *ticket ) override
	{
		if ( ticket ) {
			*ticket = {};
		}
		if ( !m_buffer || !bytes || !SIRRangeInside( m_desc.capacityBytes, range ) || range.sizeBytes > SIZE_MAX ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		if ( !AllPagesCommitted( range ) ) {
			return SIRGPUMemoryResult::InvalidState;
		}

		if ( m_uploadBuffer != 0 ) {
			if ( !ticket ) {
				return SIRGPUMemoryResult::InvalidArgument;
			}
			SIRGPUUploadRing::SIRReservation reservation{};
			const SIRGPUMemoryResult allocated = m_ring->Reserve( range.sizeBytes, 4, reservation );
			if ( allocated != SIRGPUMemoryResult::Ok ) {
				return allocated;
			}
			std::memcpy( m_uploadMemory + reservation.range.offsetBytes, bytes, static_cast<size_t>( range.sizeBytes ) );
			// Coherent mapping: CPU writes preceding this command are visible.
			if ( m_features.directStateAccess ) {
				glCopyNamedBufferSubData(
					m_uploadBuffer,
					m_buffer,
					static_cast<GLintptr>( reservation.range.offsetBytes ),
					static_cast<GLintptr>( range.offsetBytes ),
					static_cast<GLsizeiptr>( range.sizeBytes )
				);
			} else {
				glBindBuffer( GL_COPY_READ_BUFFER, m_uploadBuffer );
				glBindBuffer( GL_COPY_WRITE_BUFFER, m_buffer );
				glCopyBufferSubData(
					GL_COPY_READ_BUFFER,
					GL_COPY_WRITE_BUFFER,
					static_cast<GLintptr>( reservation.range.offsetBytes ),
					static_cast<GLintptr>( range.offsetBytes ),
					static_cast<GLsizeiptr>( range.sizeBytes )
				);
				glBindBuffer( GL_COPY_READ_BUFFER, 0 );
				glBindBuffer( GL_COPY_WRITE_BUFFER, 0 );
			}
			if ( glGetError() != GL_NO_ERROR ) {
				m_ring->Cancel( reservation.ticket );
				return SIRGPUMemoryResult::BackendFailure;
			}
			*ticket = reservation.ticket;
			return SIRGPUMemoryResult::Queued;
		}

		if ( m_features.directStateAccess ) {
			glNamedBufferSubData( m_buffer, static_cast<GLintptr>( range.offsetBytes ), static_cast<GLsizeiptr>( range.sizeBytes ), bytes );
		} else {
			glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
			glBufferSubData( GL_ARRAY_BUFFER, static_cast<GLintptr>( range.offsetBytes ), static_cast<GLsizeiptr>( range.sizeBytes ), bytes );
			glBindBuffer( GL_ARRAY_BUFFER, 0 );
		}
		return glGetError() == GL_NO_ERROR ? SIRGPUMemoryResult::Ok : SIRGPUMemoryResult::BackendFailure;
	}

	SIRGPUMemoryResult MarkUploadSubmitted( SIRGPUTransferTicket ticket, SIRGPUFencePoint point ) override
	{
		return m_ring ? m_ring->MarkSubmitted( ticket, point ) : SIRGPUMemoryResult::Unsupported;
	}

	void CollectUploads( const SIRGPUQueueProgress& completed ) override
	{
		if ( m_ring ) {
			m_ring->Collect( completed );
		}
	}

	SIRGPUMemoryResult CommitSparseRange( SIRMemoryRange range, bool committed ) override
	{
		if ( !m_buffer || m_desc.backing != SIRMemoryBacking::Sparse ) {
			return SIRGPUMemoryResult::Unsupported;
		}
		if ( !SIRRangeInside( m_desc.capacityBytes, range ) || !SIRIsAligned( range.offsetBytes, m_sparsePageSize ) ||
			 !SIRIsAligned( range.sizeBytes, m_sparsePageSize ) ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		glBindBuffer( GL_ARRAY_BUFFER, m_buffer );
		glBufferPageCommitmentARB(
			GL_ARRAY_BUFFER, static_cast<GLintptr>( range.offsetBytes ), static_cast<GLsizeiptr>( range.sizeBytes ), committed ? GL_TRUE : GL_FALSE
		);
		glBindBuffer( GL_ARRAY_BUFFER, 0 );
		if ( glGetError() != GL_NO_ERROR ) {
			return SIRGPUMemoryResult::BackendFailure;
		}
		const size_t first = static_cast<size_t>( range.offsetBytes / m_sparsePageSize );
		const size_t count = static_cast<size_t>( range.sizeBytes / m_sparsePageSize );
		for ( size_t i = first; i < first + count; ++i ) {
			if ( m_committedPages[i] != static_cast<uint8_t>( committed ) ) {
				if ( committed ) {
					m_committedBytes += m_sparsePageSize;
				} else {
					m_committedBytes -= m_sparsePageSize;
				}
				m_committedPages[i] = static_cast<uint8_t>( committed );
			}
		}
		return SIRGPUMemoryResult::Ok;
	}

	SIRMemoryPoolStats GetStats() const override
	{
		return { m_desc.capacityBytes, m_committedBytes + m_uploadBytes, m_committedBytes, m_uploadBytes };
	}

	void DestroyArena() override
	{
		// External GL executor must first wait for all GLsync users and copies.
		m_ring.reset();
		if ( m_uploadBuffer && m_uploadMemory ) {
			if ( m_features.directStateAccess ) {
				glUnmapNamedBuffer( m_uploadBuffer );
			} else {
				glBindBuffer( GL_ARRAY_BUFFER, m_uploadBuffer );
				glUnmapBuffer( GL_ARRAY_BUFFER );
				glBindBuffer( GL_ARRAY_BUFFER, 0 );
			}
		}
		m_uploadMemory = nullptr;
		if ( m_uploadBuffer ) {
			glDeleteBuffers( 1, &m_uploadBuffer );
		}
		if ( m_buffer ) {
			glDeleteBuffers( 1, &m_buffer );
		}
		m_uploadBuffer = 0;
		m_buffer = 0;
		m_uploadBytes = 0;
		m_committedBytes = 0;
		m_sparsePageSize = 0;
		m_committedPages.clear();
		m_desc = {};
	}

	GLuint Buffer() const
	{
		return m_buffer;
	}

private:
	SIRGPUMemoryResult CreateUploadBuffer( uint64_t bytes )
	{
		if ( bytes > static_cast<uint64_t>( std::numeric_limits<GLsizeiptr>::max() ) ) {
			return SIRGPUMemoryResult::InvalidArgument;
		}
		if ( m_features.directStateAccess ) {
			glCreateBuffers( 1, &m_uploadBuffer );
		} else {
			glGenBuffers( 1, &m_uploadBuffer );
		}
		if ( !m_uploadBuffer ) {
			return SIRGPUMemoryResult::BackendFailure;
		}
		constexpr GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
		if ( m_features.directStateAccess ) {
			glNamedBufferStorage( m_uploadBuffer, static_cast<GLsizeiptr>( bytes ), nullptr, flags );
			if ( glGetError() == GL_NO_ERROR ) {
				m_uploadMemory = static_cast<uint8_t *>( glMapNamedBufferRange( m_uploadBuffer, 0, static_cast<GLsizeiptr>( bytes ), flags ) );
			}
		} else {
			glBindBuffer( GL_ARRAY_BUFFER, m_uploadBuffer );
			glBufferStorage( GL_ARRAY_BUFFER, static_cast<GLsizeiptr>( bytes ), nullptr, flags );
			if ( glGetError() == GL_NO_ERROR ) {
				m_uploadMemory = static_cast<uint8_t *>( glMapBufferRange( GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>( bytes ), flags ) );
			}
			glBindBuffer( GL_ARRAY_BUFFER, 0 );
		}
		if ( !m_uploadMemory || glGetError() != GL_NO_ERROR ) {
			return SIRGPUMemoryResult::BackendFailure;
		}
		m_ring.reset( new SIRGPUUploadRing( bytes ) );
		m_uploadBytes = bytes;
		return SIRGPUMemoryResult::Ok;
	}

	bool AllPagesCommitted( SIRMemoryRange range ) const
	{
		if ( m_desc.backing == SIRMemoryBacking::Fixed ) {
			return true;
		}
		const uint64_t first = range.offsetBytes / m_sparsePageSize;
		const uint64_t last = ( range.offsetBytes + range.sizeBytes - 1 ) / m_sparsePageSize;
		for ( uint64_t i = first; i <= last; ++i ) {
			if ( !m_committedPages[static_cast<size_t>( i )] ) {
				return false;
			}
		}
		return true;
	}

	SIRGLMemoryFeatures m_features{};
	SIRMemoryArenaDesc m_desc{};
	GLuint m_buffer = 0;
	GLuint m_uploadBuffer = 0;
	uint8_t *m_uploadMemory = nullptr;
	uint64_t m_uploadBytes = 0;
	uint64_t m_committedBytes = 0;
	uint64_t m_sparsePageSize = 0;
	std::vector<uint8_t> m_committedPages;
	std::unique_ptr<SIRGPUUploadRing> m_ring;
};

*/