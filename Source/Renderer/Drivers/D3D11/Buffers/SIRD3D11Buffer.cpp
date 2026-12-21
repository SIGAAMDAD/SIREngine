#include "SIRD3D11Buffer.h"
#include <d3d11.h>

SIRD3D11Buffer::SIRD3D11Buffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderBuffer( pDevice, rDesc )
{
	const UINT eBindFlags = getBindFlags( rDesc.eType );

	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = rDesc.nSizeBytes;
	bufferDesc.StructureByteStride = rDesc.nStrideBytes;
	bufferDesc.BindFlags = eBindFlags;

	if ( eBindFlags == D3D11_BIND_UNORDERED_ACCESS ) {
		D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc{};
		uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	}
}

UINT SIRD3D11Buffer::getBindFlags( const SIRRenderBufferType eType ) const noexcept
{
	switch ( eType ) {
		case SIRRenderBufferType::VertexBuffer:
			return D3D11_BIND_VERTEX_BUFFER;
		case SIRRenderBufferType::IndexBuffer:
			return D3D11_BIND_INDEX_BUFFER;
		case SIRRenderBufferType::StreamOutputBuffer:
			return D3D11_BIND_STREAM_OUTPUT;
		case SIRRenderBufferType::UniformBuffer:
			return D3D11_BIND_CONSTANT_BUFFER;
		case SIRRenderBufferType::StorageBuffer:
		case SIRRenderBufferType::IndirectBuffer:
		case SIRRenderBufferType::QueryResultBuffer:
			return D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
	}
	return static_cast<UINT>( -1 );
}
