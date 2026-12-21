#include "SIRRenderingSystem.h"
#include <Drivers/D3D11/SIRD3D11Device.h>
#include <Drivers/DXGI/SIRDXGIDevice.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>
#include <Core/Console/SIRConsoleObject.h>

static SIRAutoConsoleVariable<uint32_t> CVarRenderingBackend(
	SIRAutoConsoleObjectDesc{
		"r.RenderingBackend",
		"The selected rendering driver backend",
		"Rendering",
		SIRConsoleObjectFlags::Archive | SIRConsoleObjectFlags::InitOnly,
		0
	},
	static_cast<uint32_t>( SIRRenderBackend::OpenGL )
);

void SIRRenderingSystem::initializeGLDriver( void ) noexcept
{
}

void SIRRenderingSystem::initializeDXGIDriver( void ) noexcept
{
}

SIRSystemResult SIRRenderingSystem::initialize( void ) noexcept
{
	// No configured backend currently exposes the native context, frame-slot,
	// submission, and completion seam required to create a usable device here.
	switch ( static_cast<SIRRenderBackend>( CVarRenderingBackend->get() ) ) {
		case SIRRenderBackend::Auto:
		case SIRRenderBackend::Vulkan:
		case SIRRenderBackend::D3D12:
		case SIRRenderBackend::D3D11:
		case SIRRenderBackend::D3D10:
#ifdef SIR_PLATFORM_WIN32
			m_pDeviceFactory = SIRMakeUnique<SIRDXGIFactory>();
#else
#endif
			break;
		case SIRRenderBackend::D3D9:
		case SIRRenderBackend::D3D8:
		case SIRRenderBackend::D3D7:
		case SIRRenderBackend::OpenGL:
		case SIRRenderBackend::Metal:
		case SIRRenderBackend::Software:
		case SIRRenderBackend::Null:
		case SIRRenderBackend::Custom:
			return SIRSystemResult::SystemError;
	}
	return SIRSystemResult::SystemError;
}

void SIRRenderingSystem::update( float fDeltaSeconds ) noexcept
{
	static_cast<void>( fDeltaSeconds );
	// A render update is intentionally unavailable until initialization can bind
	// a real device and its native frame-completion path.
}

SIRSystemResult SIRRenderingSystem::shutdown( void ) noexcept
{
	m_pDevice.reset();

	return SIRSystemResult::SystemOk;
}
