#include "SIRD3D9VertexBuffer.h"
#include "SIRD3D9Device.h"

SIRD3D9VertexBuffer::SIRD3D9VertexBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderVertexBuffer( pDevice, rDesc )
{
	const SIRD3D9Device& dxDevice = getDevice<SIRD3D9Device>();

	dxDevice.createVertexBuffer(
		rDesc.nSizeBytes,
		D3DUSAGE_DYNAMIC,
		D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX0 | D3DFVF_TEX1,
		D3DPOOL_MANAGED,
		m_pBuffer.GetAddressOf(),
		nullptr
	);
}

SIRRenderResult SIRD3D9VertexBuffer::map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept
{
	const SIRD3D9Device& dxDevice = getDevice<SIRD3D9Device>();

	m_pBuffer->Lock( rRange.nOffset, rRange.nSize, ppMapping, 0 );

	return SIRRenderResult::Success;
}
