#include "SIRD3D11RenderPass.h"
#include "SIRD3D11Device.h"

SIRD3D11RenderPass::SIRD3D11RenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& rDesc ) noexcept
	: SIRRenderRenderPass( pDevice, rDesc )
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
}