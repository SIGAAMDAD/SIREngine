#include "SIRD3D11MappedBuffer.h"
#include "SIRD3D11Device.h"

SIRD3D11MappedBuffer::SIRD3D11MappedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc, const D3D11_MAP eMapFlags ) noexcept
	: SIRRenderMappedBuffer( pDevice, rDesc ),
	  SIRD3D11Buffer( pDevice, rDesc ),
	  m_eMapFlags( eMapFlags )
{
}

SIRRenderResult SIRD3D11MappedBuffer::map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	*ppMapping = reinterpret_cast<uint8_t *>( m_pMapping ) + rRange.nOffset;

	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11MappedBuffer::flush( const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_MAPPED_SUBRESOURCE subresource{};
	subresource.RowPitch = rotate();
	DXDevice.map( static_cast<ID3D11Resource *>( m_pBuffer.Get() ), 0, m_eMapFlags, 0, &subresource );

	memcpy( subresource.pData, m_pMapping, m_nSize );

	DXDevice.unmap( static_cast<ID3D11Resource *>( m_pBuffer.Get() ), 0 );

	return SIRRenderResult::Success;
}

SIRRenderResult SIRD3D11MappedBuffer::invalidate( const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	return SIRRenderResult::Success;
}
