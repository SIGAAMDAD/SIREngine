#include "SIRD3D11Traits.h"
#include "SIRD3D11Utilities.h"
#include "SIRD3D11Device.h"

SIRRenderResult SIRD3D11Traits::createBuffer( SIRD3D11Device& dxDevice, const SIRRenderBufferDesc& rDesc, Microsoft::WRL::ComPtr<Buffer>& pBuffer ) noexcept
{
	D3D11_BUFFER_DESC bufferDesc{};

	bufferDesc.ByteWidth = rDesc.nSizeBytes;
	bufferDesc.StructureByteStride = rDesc.nStrideBytes;

	D3D11_BIND_FLAG eBindFlags{};
	switch ( rDesc.eType ) {
		case SIRRenderBufferType::IndexBuffer:
			eBindFlags = D3D11_BIND_INDEX_BUFFER;
			break;
		case SIRRenderBufferType::VertexBuffer:
			eBindFlags = D3D11_BIND_VERTEX_BUFFER;
			break;
		case SIRRenderBufferType::UniformBuffer:
			eBindFlags = D3D11_BIND_CONSTANT_BUFFER | D3D11_BIND_SHADER_RESOURCE;
			break;
		case SIRRenderBufferType::IndirectBuffer:
		case SIRRenderBufferType::StorageBuffer:
		case SIRRenderBufferType::QueryResultBuffer:
			eBindFlags = D3D11_BIND_SHADER_RESOURCE;
			break;
		case SIRRenderBufferType::StreamOutputBuffer:
			eBindFlags = D3D11_BIND_STREAM_OUTPUT;
			break;
	}

	bufferDesc.BindFlags = eBindFlags;

	D3D11_SUBRESOURCE_DATA subresource{};
	subresource.pSysMem = rDesc.data.data();
	subresource.SysMemPitch = rDesc.data.size();
	dxDevice.createBuffer( &bufferDesc, &subresource, pBuffer.GetAddressOf() );

	return SIRRenderResult::Success;
}

SIRRenderResult createTexture1D( SIRD3D11Device& dxDevice, const SIRRenderTextureDesc& rDesc ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult createTexture2D( SIRD3D11Device& dxDevice, const SIRRenderTextureDesc& rDesc ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult createTexture3D( SIRD3D11Device& dxDevice, const SIRRenderTextureDesc& rDesc ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult createDepthStencilView( SIRD3D11Device& dxDevice, const SIRRenderRenderPassAttachmentDesc& rDesc ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult createRenderTargetView( SIRD3D11Device& dxDevice, const SIRRenderRenderPassAttachmentDesc& rDesc ) noexcept
{
	return SIRRenderResult::Success;
}
