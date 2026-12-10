#include "SIRGLProgram.h"
#include "Renderer/RHI/SIRRenderProgram.h"
#include "SIRGLDevice.h"

SIRGLProgram::SIRGLProgram( const SIRSharedPtr<SIRRenderDevice>& pDevice ) noexcept
	: SIRRenderProgram( pDevice ),
	  m_hProgramId( 0 )
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	m_hProgramId = glDevice.createProgram();
}

SIRGLProgram::~SIRGLProgram() noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	if ( m_hProgramId != 0 ) {
		glDevice.deleteProgram( m_hProgramId );
		m_hProgramId = 0;
	}
}
