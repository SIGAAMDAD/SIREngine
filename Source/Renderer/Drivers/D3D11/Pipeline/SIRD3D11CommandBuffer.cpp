#include "SIRD3D11CommandBuffer.h"
#include "Renderer/RHI/SIRRenderTypes.h"
#include "SIRD3D11Device.h"

void SIRD3D11CommandBuffer::bindBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept
{
}

void SIRD3D11CommandBuffer::flushBuffer( const SIRResourcePtr<SIRRenderBuffer>& pBuffer ) noexcept
{
}

void SIRD3D11CommandBuffer::bindPipeline( const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept
{
}

void SIRD3D11CommandBuffer::beginRenderPass( const SIRResourcePtr<SIRRenderRenderPass>& pRenderPass ) noexcept
{
}

void SIRD3D11CommandBuffer::finishRenderPass( void ) noexcept
{
}

void SIRD3D11CommandBuffer::drawIndexed(
	uint32_t nIndexPerInstanceCount,
	uint32_t nInstanceCount,
	uint32_t nFirstIndex,
	int32_t nBaseVertex,
	uint32_t nFirstInstance
) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	DXDevice.drawIndexedInstanced( nIndexPerInstanceCount, nInstanceCount, nFirstIndex, nBaseVertex, nFirstInstance );
}

void SIRD3D11CommandBuffer::drawIndirect( const SIRRenderDrawIndirectCommandArgs *pCommands ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();
}

void SIRD3D11CommandBuffer::setDynamicState( const SIRRenderPipelineDynamicState& rState ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<FLOAT>( rState.viewport.fWidth );
	viewport.Height = static_cast<FLOAT>( rState.viewport.fHeight );
	viewport.MinDepth = rState.viewport.fMinDepth;
	viewport.MaxDepth = rState.viewport.fMaxDepth;
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;

	DXDevice.rsSetViewports( 1, &viewport );

	D3D11_RECT scissorRect{};
	scissorRect.top = static_cast<LONG>( rState.scissor.fY );
	scissorRect.bottom = static_cast<LONG>( rState.scissor.fY + rState.scissor.fHeight );
	scissorRect.left = static_cast<LONG>( rState.scissor.fX );
	scissorRect.right = static_cast<LONG>( rState.scissor.fX + rState.scissor.fWidth );

	DXDevice.rsSetScissorRects( 1, &scissorRect );
}

void SIRD3D11CommandBuffer::clearBuffers( const SIRRenderBufferMask eMask ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();
}

void SIRD3D11CommandBuffer::finish( void ) noexcept
{
}

void SIRD3D11CommandBuffer::flush( void ) noexcept
{
}
