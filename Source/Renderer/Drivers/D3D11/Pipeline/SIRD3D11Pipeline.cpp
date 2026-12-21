#include "SIRD3D11Pipeline.h"
#include "../SIRD3D11Utilities.h"

static constexpr const char *s_pszShaderSemanticVertexAttributeNames[SIR_MAX_VERTEX_ATTRIBUTE_BINDINGS] =
	{ "POSITION0", "TEXCOORD1", "TEXCOORD2", "NORMAL", "COLOR0" };

SIRD3D11Pipeline::SIRD3D11Pipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept
	: SIRRenderPipeline( pDevice, rDesc )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_INPUT_ELEMENT_DESC szInputElementDesc[SIR_MAX_VERTEX_ATTRIBUTE_BINDINGS]{};
	for ( uint32_t i = 0; i < rDesc.shaderInput.bindings.size(); i++ ) {
		D3D11_INPUT_ELEMENT_DESC& rInputElement = szInputElementDesc[i];

		rInputElement.InputSlot = rDesc.shaderInput.bindings[i].nBinding;
		rInputElement.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
		rInputElement.InstanceDataStepRate = 0;
		rInputElement.AlignedByteOffset = ;
	}

	D3D11_RASTERIZER_DESC rasterizerDesc;
	memset( &rasterizerDesc, 0, sizeof( rasterizerDesc ) );
	rasterizerDesc.FillMode = rDesc.rasterizer.eFillMode == SIRRenderFillMode::Solid ? D3D11_FILL_SOLID : D3D11_FILL_WIREFRAME;
	rasterizerDesc.CullMode = rDesc.rasterizer.eCullMode == SIRRenderCullMode::Front ? D3D11_CULL_FRONT
		: rDesc.rasterizer.eCullMode == SIRRenderCullMode::Back						 ? D3D11_CULL_BACK
																					 : D3D11_CULL_NONE;
	rasterizerDesc.DepthBiasClamp = rDesc.rasterizer.fDepthBiasClamp;
	rasterizerDesc.SlopeScaledDepthBias = rDesc.rasterizer.fSlopeScaledDepthBias;
	rasterizerDesc.DepthClipEnable = rDesc.rasterizer.bDepthClipEnabled;
	rasterizerDesc.ScissorEnable = rDesc.rasterizer.bScissorEnabled;
	rasterizerDesc.MultisampleEnable = TRUE;

	DXDevice.createRasterizerState( &rasterizerDesc, m_pRasterizerState.GetAddressOf() );

	D3D11_DEPTH_STENCIL_DESC depthStencilDesc;
	memset( &depthStencilDesc, 0, sizeof( depthStencilDesc ) );
	depthStencilDesc.DepthFunc = SIRD3D11Utilities::toComparisonFunc( rDesc.depthStencil.eDepthCompareOp );
	depthStencilDesc.DepthEnable = rDesc.depthStencil.bDepthTestWriteEnable;
	depthStencilDesc.DepthWriteMask = rDesc.depthStencil.bDepthWriteEnable ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
	depthStencilDesc.StencilEnable = rDesc.depthStencil.bStencilTestEnable;
	depthStencilDesc.StencilWriteMask = rDesc.depthStencil.eStencilWriteMask;
	depthStencilDesc.StencilReadMask = rDesc.depthStencil.eStencilReadMask;

	DXDevice.createDepthStencilState( &depthStencilDesc, m_pDepthStencilState.GetAddressOf() );

	D3D11_BLEND_DESC blendDesc;
	memset( &blendDesc, 0, sizeof( blendDesc ) );
	blendDesc.AlphaToCoverageEnable = TRUE;
	for ( uint8_t i = 0; i < rDesc.blend.nAttachmentCount; i++ ) {
		D3D11_RENDER_TARGET_BLEND_DESC& rRtvBlend = blendDesc.RenderTarget[i];
		const SIRRenderBlendAttachmentState& rAttachmentBlend = rDesc.blend.szAttachments[i];

		rRtvBlend.BlendEnable = rAttachmentBlend.bBlendEnable;
		rRtvBlend.BlendOpAlpha = SIRD3D11Utilities::toBlendOp( rAttachmentBlend.eAlphaOp );
		rRtvBlend.DestBlend = SIRD3D11Utilities::toBlendFunction( rAttachmentBlend.eDstColor );
		rRtvBlend.SrcBlend = SIRD3D11Utilities::toBlendFunction( rAttachmentBlend.eSrcColor );
		rRtvBlend.BlendOp = SIRD3D11Utilities::toBlendOp( rAttachmentBlend.eColorOp );
		rRtvBlend.DestBlendAlpha = SIRD3D11Utilities::toBlendFunction( rAttachmentBlend.eDstAlpha );
		rRtvBlend.SrcBlendAlpha = SIRD3D11Utilities::toBlendFunction( rAttachmentBlend.eSrcAlpha );
	}
	DXDevice.createBlendState( &blendDesc, m_pBlendState.GetAddressOf() );
}

void SIRD3D11Pipeline::bind( void ) const noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	DXDevice.rsSetState( m_pRasterizerState.Get() );
	DXDevice.omSetDepthStencilState( m_pDepthStencilState.Get(), 0 );
	DXDevice.omSetBlendState( m_pBlendState.Get(), nullptr, 0xFFFFFFFF );
	DXDevice.iaSetInputLayout( m_pInputLayout.Get() );
}
