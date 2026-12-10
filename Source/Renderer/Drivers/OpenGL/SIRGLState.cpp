#include "SIRGLState.h"
#include "SIRGLDevice.h"

SIRGLState::SIRGLState( const SIRGLDevice *pGLDevice, const SIRContainerAllocator *pALlocator ) noexcept
	: m_pGLDevice( pGLDevice ),
	  m_Capabilities( { { SIRGLCapability::DepthTest, GL_TRUE } } ),
	  m_BoundBuffers( pALlocator )
{
}

void SIRGLState::bindProgram( GLuint hProgramID ) noexcept
{
	if ( m_hActiveProgram == hProgramID ) {
		return;
	}

	m_pGLDevice->useProgram( hProgramID );
	m_hActiveProgram = hProgramID;
}

void SIRGLState::bindVao( GLuint hVaoID ) noexcept
{
	if ( m_hActiveVao == hVaoID ) {
		return;
	}

	m_pGLDevice->bindVertexArray( m_hActiveVao );
	m_hActiveVao = hVaoID;
}

void SIRGLState::bindFramebuffer( GLenum slot, GLuint hFramebufferID ) noexcept
{
	GLuint *pBufferID = m_BoundBuffers.find( slot );
	if ( pBufferID == nullptr || *pBufferID == hFramebufferID ) {
		return;
	}
	*pBufferID = hFramebufferID;
	m_pGLDevice->bindFramebuffer( slot, hFramebufferID );
}

void SIRGLState::enable( SIRGLCapability eCapability ) noexcept
{
	if ( isEnabled( eCapability ) ) {
		return;
	}

	GLenum eGLCapability = m_Capabilities[eCapability];
	m_pGLDevice->enable( eGLCapability );
}

void SIRGLState::disable( SIRGLCapability eCapability ) noexcept
{
	if ( isDisabled( eCapability ) ) {
		return;
	}

	GLenum *pGLCapability = m_Capabilities.get( eCapability );
	m_pGLDevice->disable( eGLCapability );
}

bool SIRGLState::isEnabled( SIRGLCapability eCapability ) const noexcept
{
	return m_Capabilities[eCapability] == GL_TRUE;
}

bool SIRGLState::isDisabled( SIRGLCapability eCapability ) const noexcept
{
	return m_Capabilities[eCapability] == GL_FALSE;
}

void SIRGLState::bind( GLenum slot, GLuint hBufferID ) noexcept
{
	GLuint *pBufferID = m_BoundBuffers.find( slot );
	if ( pBufferID == nullptr || *pBufferID == hBufferID ) {
		return;
	}
	*pBufferID = hBufferID;
	m_pGLDevice->bindBuffer( slot, hBufferID );
}

void SIRGLState::unbind( GLenum slot ) noexcept
{
	GLuint *pBufferID = m_BoundBuffers.find( slot );
	if ( pBufferID == nullptr || *pBufferID == 0 ) {
		return;
	}
	*pBufferID = 0;
	m_pGLDevice->bindBuffer( slot, 0 );
}

bool SIRGLState::isBound( GLenum slot ) const noexcept
{
	const GLuint *pBufferID = m_BoundBuffers.find( slot );
	return pBufferID == nullptr || *pBufferID == 0 ? false : true;
}