#include "SIRD3D11RenderPassAttachment.h"

SIRD3D11RenderPassAttachment::SIRD3D11RenderPassAttachment( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
	: SIRRenderRenderPassAttachment( pDevice, rDesc )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = rDesc.nWidth;
	textureDesc.Height = rDesc.nHeight;
	textureDesc.SampleDesc.Count = rDesc.nMultisampleSamples;
	textureDesc.SampleDesc.Quality = 1;
	textureDesc.ArraySize = 1;
	textureDesc.MipLevels = 1;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.CPUAccessFlags = 0;

	DXDevice.createTexture2D( &textureDesc, nullptr, m_pTexture.GetAddressOf() );
}
