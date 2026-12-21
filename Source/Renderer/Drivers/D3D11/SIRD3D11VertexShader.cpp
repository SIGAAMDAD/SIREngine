#include "SIRD3D11VertexShader.h"
#include "SIRD3D11Device.h"

SIRD3D11VertexShader::SIRD3D11VertexShader( const SIRSharedPtr<SIRRenderDevice>& pDevice, slang::IBlob *pBlob ) noexcept
	: SIRD3D11Shader( pDevice )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	DXDevice.createVertexShader( pBlob->getBufferPointer(), pBlob->getBufferSize(), nullptr, m_pShader.GetAddressOf() );
}

void SIRD3D11VertexShader::bind( void ) const noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	DXDevice.vsSetShader( m_pShader.Get(), nullptr, 0 );
}