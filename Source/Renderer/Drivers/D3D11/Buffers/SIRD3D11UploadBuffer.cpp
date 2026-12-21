#include "SIRD3D11UploadBuffer.h"
#include "SIRD3D11Device.h"
#include <d3d11.h>

SIRD3D11UploadBuffer::SIRD3D11UploadBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  SIRRenderBuffer( pDevice, rDesc ),
	  SIRRenderMappedBuffer( pDevice, rDesc ),
	  SIRRenderUploadBuffer(),
	  SIRD3D11MappedBuffer( pDevice, rDesc, D3D11_MAP_WRITE_DISCARD )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = static_cast<UINT>( rDesc.nSizeBytes );
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;

	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = 0;

	DXDevice.createBuffer( &bufferDesc, nullptr, m_pBuffer.GetAddressOf() );
}
