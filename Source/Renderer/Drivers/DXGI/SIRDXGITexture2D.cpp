#include "SIRDXGITexture2D.h"
#include "SIRDXGIDevice.h"

template<typename TTraits>
SIRDXGITexture2D<TTraits>::SIRDXGITexture2D( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
{
	const SIRDXGIDevice<TTraits>& DXDevice = getDevice<SIRDXGIDevice<TTraits>>();
}
