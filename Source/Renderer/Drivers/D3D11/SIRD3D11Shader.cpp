#include "SIRD3D11Shader.h"

template <typename TShader>
SIRD3D11Shader<TShader>::SIRD3D11Shader( const SIRD3D11Device& DXDevice ) noexcept
	: m_DXDevice( DXDevice ),
	  m_pShader( nullptr )
{
}
