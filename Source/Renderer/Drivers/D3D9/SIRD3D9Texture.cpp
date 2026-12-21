#include "SIRD3D9Texture.h"

SIRD3D9Texture::SIRD3D9Texture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
	: SIRRenderResource( pDevice ),
	  SIRRenderTexture( pDevice, rDesc )
{
}
