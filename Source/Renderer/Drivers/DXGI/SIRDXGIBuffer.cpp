#include "SIRDXGIBuffer.h"
#include "SIRDXGIDevice.h"

template<typename TTraits>
SIRDXGIBuffer<TTraits>::SIRDXGIBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
	: SIRRenderBuffer( pDevice, rDesc )
{
	SIRDXGIDevice<TTraits>& DXDevice = getDevice<SIRDXGIDevice>();

	const SIRRenderResult eResult = TTraits::createBuffer( DXDevice, rDesc, m_pBuffer );
	if ( eResult != SIRRenderResult::Success ) {
		SIR_LOG_ERROR( LogDXGIDriver, "" );
		return;
	}
}
