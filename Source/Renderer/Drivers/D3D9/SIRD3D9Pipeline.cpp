#include "SIRD3D9Pipeline.h"
#include "SIRD3D9Device.h"

static BYTE toD3D9VertexType( const SIRRenderPipelinePrimitiveType eType )
{
	switch ( eType ) {
		case SIRRenderPipelinePrimitiveType::Vec2:
			return D3DDECLTYPE_FLOAT2;
		case SIRRenderPipelinePrimitiveType::Vec3:
			return D3DDECLTYPE_FLOAT3;
		case SIRRenderPipelinePrimitiveType::Vec4:
			return D3DDECLTYPE_FLOAT4;
	}

	SIR_ASSERT( false );
	return static_cast<BYTE>( -1 );
}

SIRD3D9Pipeline::SIRD3D9Pipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept
	: SIRRenderPipeline( pDevice, rDesc )
{
	const SIRD3D9Device& dxDevice = getDevice<SIRD3D9Device>();

	D3DVERTEXELEMENT9 *pszElements = reinterpret_cast<D3DVERTEXELEMENT9 *>( alloca( sizeof( *pszElements ) * rDesc.shaderInput.bindings.size() ) );
	for ( uint32_t i = 0; i < rDesc.shaderInput.bindings.size(); i++ ) {
		const SIRRenderVertexAttributeBinding& rAttribute = rDesc.shaderInput.bindings[i];
		D3DVERTEXELEMENT9& rElement = pszElements[i];

		rElement.Stream = 0;
		rElement.Offset = rAttribute.nOffset;
		rElement.Method = D3DDECLMETHOD_DEFAULT;
		rElement.Type = rAttribute.eType;
	}

	dxDevice.createVertexDeclaration( pszElements, m_pBindings.GetAddressOf() );
}
