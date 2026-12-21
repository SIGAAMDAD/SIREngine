#include "SIRD3D12Buffer.h"
#include "SIRD3D12Device.h"
#include <d3d12.h>

SIRD3D12Buffer::SIRD3D12Buffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderBuffer( pDevice, rDesc )
{
	const SIRD3D12Device& dxDevice = getDevice<SIRD3D12Device>();

	D3D12_HEAP_PROPERTIES heapProperties{};
	heapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_WRITE_COMBINE;

	D3D12_RESOURCE_DESC resourceDesc{};

	D3D12_CLEAR_VALUE clearValue{};

	dxDevice.createCommittedResource(
		&heapProperties,
		D3D12_HEAP_FLAG_CREATE_NOT_RESIDENT,
		&resourceDesc,
		D3D12_RESOURCE_STATE_COMMON,
		&clearValue,
		__uuidof( ID3D12Resource ),
		reinterpret_cast<void **>( m_pBuffer.GetAddressOf() )
	);
}
