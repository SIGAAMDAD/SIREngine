#include "SIRD3D11PixelShader.h"
#include <slang.h>
#include <slang-com-helper.h>
#include <slang-com-ptr.h>

SIRD3D11PixelShader::SIRD3D11PixelShader( const SIRD3D11Device& dxDevice ) noexcept
	: SIRD3D11Shader<ID3D11PixelShader>( dxDevice )
{
	Slang::ComPtr<slang::IModule> pModule;
}

void SIRD3D11PixelShader::bind( void ) const noexcept
{
	m_DXDevice.psSetShader( m_pShader, nullptr, 0 );
}