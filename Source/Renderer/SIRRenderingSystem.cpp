#include "SIRRenderingSystem.h"
#include "Core/Memory/Pointers/SIRSharedPtr.h"
#include <Core/Memory/Shared/SIRSharedGeneralHeapAdapter.h>
#include "Renderer/Drivers/D3D11/SIRD3D11Device.h"

SIRSharedPtr<SIRRenderDevice> SIRRenderingSystem::createGLDevice( void ) const noexcept
{
	SIRSharedPtr<SIRRenderDevice> pDevice;

	return pDevice;
}

SIRSystemResult SIRRenderingSystem::initialize( void ) noexcept
{
	const SIRSharedAllocationCallbacks pCallbacks;

	switch ( m_Config.eBackend ) {
	case SIRRenderBackend::OpenGL:
		m_pDevice = createGLDevice();
		break;

	case SIRRenderBackend::Vulkan:

#ifdef SIR_PLATFORM_WIN32
	case SIRRenderBackend::D3D12:
	case SIRRenderBackend::D3D11:
		m_pDevice = SIRMakeShared<SIRD3D11Device>( SIRSharedGeneralHeapAdapter::getCallbacks() );
	case SIRRenderBackend::D3D10:
	case SIRRenderBackend::D3D9:
		break;
#else
	case SIRRenderBackend::D3D12:
	case SIRRenderBackend::D3D11:
	case SIRRenderBackend::D3D10:
	case SIRRenderBackend::D3D9:
	case SIRRenderBackend::D3D8:
		break;
#endif
	}
	return SIRSystemResult::SystemOk;
}

void SIRRenderingSystem::update( float fDeltaSeconds ) noexcept
{
}

SIRSystemResult SIRRenderingSystem::shutdown( void ) noexcept
{
	return SIRSystemResult::SystemOk;
}
