#include "SIRD3D11SharedBuffer.h"
#include "SIRD3D11Device.h"
#include <d3d11.h>

SIRD3D11SharedBuffer::SIRD3D11SharedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderSharedBuffer( pDevice, rDesc )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	const UINT eBindFlags = getBindFlags( rDesc.eType );

	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
	bufferDesc.BindFlags = eBindFlags;
	bufferDesc.ByteWidth = rDesc.nSizeBytes;
	bufferDesc.MiscFlags = 0;

	if ( ( eBindFlags & D3D11_BIND_UNORDERED_ACCESS ) != 0 ) {
		bufferDesc.MiscFlags |= D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
	} else if ( ( eBindFlags & ( D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_INDEX_BUFFER ) ) == 0 ) {
		bufferDesc.MiscFlags |= D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	}
	if ( rDesc.eType == SIRRenderBufferType::IndirectBuffer ) {
		bufferDesc.MiscFlags |= D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
	}

	D3D11_SUBRESOURCE_DATA subresource{};
	subresource.pSysMem = rDesc.data.data();
	subresource.SysMemPitch = rDesc.data.size();

	DXDevice.createBuffer( &bufferDesc, &subresource, m_pBuffer.GetAddressOf() );
}
