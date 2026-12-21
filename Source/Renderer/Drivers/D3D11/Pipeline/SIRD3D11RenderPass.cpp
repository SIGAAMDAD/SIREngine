#include "SIRD3D11RenderPass.h"
#include "SIRD3D11Device.h"

SIRD3D11RenderPass::SIRD3D11RenderPass( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderRenderPassDesc& rDesc ) noexcept
	: SIRRenderRenderPass( pDevice, rDesc )
{
}

SIRRenderResult SIRD3D11RenderPass::beginRender( void ) noexcept
{
	const SIRD3D11Device& DXDevice = getDevice<SIRD3D11Device>();

	DXDevice.omSetRenderTargets( m_nColorAttachmentCount, , m_pDsv.GetAddressOf() );

	return SIRRenderResult::Success;
}
