#include "SIRD3D12Device.h"
#include <d3d12.h>

SIRD3D12Device::SIRD3D12Device( void ) noexcept
{
	D3D12_HEAP_DESC heapDesc{};
	heapDesc.Alignment = 16ULL;
	heapDesc.Flags = D3D12_HEAP_FLAG_CREATE_NOT_RESIDENT;
	heapDesc.SizeInBytes = 512ULL * 1024 * 1024;

	createHeap( &heapDesc, __uuidof( ID3D12Heap ), reinterpret_cast<void **>( m_pHeap.GetAddressOf() ) );
}
