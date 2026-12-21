#include "SIRGLCommandBuffer.h"
#include "../SIRGLUtilities.h"

void SIRGLCommandBuffer::bindBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept
{
}

void SIRGLCommandBuffer::flushBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept
{
}

void SIRGLCommandBuffer::bindPipeline( const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept
{
	SIRResourceWritePtr<SIRRenderPipeline> pWrite = pPipeline.write();

	pWrite->bind();
}

void SIRGLCommandBuffer::beginRenderPass( const SIRResourcePtr<SIRRenderRenderPass>& pRenderPass ) noexcept
{
	SIRResourceWritePtr<SIRRenderRenderPass> pWrite = pRenderPass.write();

	pWrite->beginRender();
}

void SIRGLCommandBuffer::finishRenderPass( void ) noexcept
{
}

void SIRGLCommandBuffer::drawIndexed(
	uint32_t nIndexPerInstanceCount,
	uint32_t nInstanceCount,
	uint32_t nFirstIndex,
	int32_t nBaseVertex,
	uint32_t nFirstInstance
) noexcept
{
}

void SIRGLCommandBuffer::drawIndirect( const SIRRenderDrawIndirectCommandArgs& rCommands ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
}

void SIRGLCommandBuffer::setDynamicState( const SIRRenderPipelineDynamicState& rState ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();

	glDevice.viewport(
		static_cast<GLint>( rState.viewport.fX ),
		static_cast<GLint>( rState.viewport.fY ),
		static_cast<GLsizei>( rState.viewport.fWidth ),
		static_cast<GLsizei>( rState.viewport.fHeight )
	);
	glDevice.scissor(
		static_cast<GLint>( rState.scissor.fX ),
		static_cast<GLint>( rState.scissor.fY ),
		static_cast<GLsizei>( rState.scissor.fWidth ),
		static_cast<GLsizei>( rState.scissor.fHeight )
	);
	glDevice.depthRange( rState.viewport.fMinDepth, rState.viewport.fMaxDepth );
}

void SIRGLCommandBuffer::clearBuffers( const SIRRenderBufferMask eMask ) noexcept
{
	const SIRGLDevice& glDevice = getDevice<SIRGLDevice>();
	glDevice.clear( SIRGLUtilities::toGLBufferMask( eMask ) );
}

void SIRGLCommandBuffer::finish( void ) noexcept
{
}

void SIRGLCommandBuffer::flush( void ) noexcept
{
}
