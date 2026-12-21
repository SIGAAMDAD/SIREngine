#include "SIRGLSynchronization.h"
#include "SIRGLDevice.h"

SIRGLSynchronization::SIRGLSynchronization( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
	: SIRRenderSynchronization( pDevice )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	m_hSyncObject = glDevice.fenceSync( GL_SYNC_GPU_COMMANDS_COMPLETE, 0 );
}

SIRGLSynchronization::~SIRGLSynchronization() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hSyncObject != nullptr ) {
		glDevice.deleteSync( m_hSyncObject );
		m_hSyncObject = nullptr;
	}
}

void SIRGLSynchronization::wait( uint64_t nTimeoutNS ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	SIR_ASSERT( m_hSyncObject != nullptr );

	while ( glDevice.clientWaitSync( m_hSyncObject, GL_SYNC_FLUSH_COMMANDS_BIT, static_cast<GLuint64>( nTimeoutNS ) ) == GL_TIMEOUT_EXPIRED ) {
		SIR_LOG_WARNING( LogGLDriver, "Long wait for GL buffer" );
	}
}

bool SIRGLSynchronization::poll( void ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hSyncObject != nullptr ) {
		GLenum eResult{};
		glDevice.getSynciv( m_hSyncObject, GL_SYNC_STATUS, 0, nullptr, nullptr );
		return eResult == GL_SIGNALED;
	}

	return false;
}

void SIRGLSynchronization::signal( void ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hSyncObject != nullptr ) {
		glDevice.deleteSync( m_hSyncObject );
		m_hSyncObject = nullptr;
	}

	m_hSyncObject = glDevice.fenceSync( GL_SYNC_GPU_COMMANDS_COMPLETE, 0 );
}
