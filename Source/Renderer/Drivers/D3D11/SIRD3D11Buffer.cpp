#include "SIRD3D11Buffer.h"
#include "Renderer/RHI/SIRRenderTypes.h"
#include "SIRD3D11Device.h"
#include <d3d11.h>

static UINT toBindFlags( SIRRenderBufferType eType )
{
	switch ( eType ) {
	case SIRRenderBufferType::IndexBuffer:
		return D3D11_BIND_INDEX_BUFFER;
	case SIRRenderBufferType::VertexBuffer:
		return D3D11_BIND_VERTEX_BUFFER;
	case SIRRenderBufferType::UniformBuffer:
		return D3D11_BIND_CONSTANT_BUFFER;
	case SIRRenderBufferType::StorageBuffer:
	case SIRRenderBufferType::IndirectBuffer:
		return D3D11_BIND_UNORDERED_ACCESS;
	case SIRRenderBufferType::ReadbackBuffer:
		return D3D11_BIND_STREAM_OUTPUT;
	}
}

static UINT toCPUAccessFlags( SIRRenderBufferLockMode eLockMode )
{
	UINT eFlags = 0;

	if ( ( eLockMode & SIRRenderBufferLockMode::Read ) != SIRRenderBufferLockMode::None ) {
		eFlags |= static_cast<UINT>( D3D11_CPU_ACCESS_READ );
	}
	if ( ( eLockMode & SIRRenderBufferLockMode::Write ) != SIRRenderBufferLockMode::Write ) {
		eFlags |= static_cast<UINT>( D3D11_CPU_ACCESS_WRITE );
	}

	return eFlags;
}

static UINT getMiscFlags( SIRRenderBufferType eType )
{
	UINT eFlags = 0;

	if ( eType == SIRRenderBufferType::IndirectBuffer ) {
		eFlags |= static_cast<UINT>( D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS );
	}

	return eFlags;
}

SIRD3D11Buffer::SIRD3D11Buffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderBuffer( pDevice, rDesc ),
	  m_pMapped( nullptr )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = rDesc.nSizeBytes;
	bufferDesc.BindFlags = toBindFlags( rDesc.eType );
	bufferDesc.StructureByteStride = rDesc.nStrideBytes;
	bufferDesc.CPUAccessFlags = toCPUAccessFlags( rDesc.eSupportedLockModes );
	bufferDesc.MiscFlags = getMiscFlags( rDesc.eType );
	if ( rDesc.nStrideBytes > 0 ) {
		bufferDesc.MiscFlags |= static_cast<UINT>( D3D11_RESOURCE_MISC_BUFFER_STRUCTURED );
	}
}

SIRRenderResult SIRD3D11Buffer::map( uint32_t nSizeBytes, uint32_t nOffsetBytes, void **ppMapping ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11Buffer::unmap( void ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11Buffer::invalidate( uint32_t nSizeBytes, uint32_t nOffsetBytes ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11Buffer::clear( void ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11Buffer::bind( void ) noexcept
{
	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11Buffer::unbind( void ) noexcept
{
	return SIRRenderResult::Success;
}
