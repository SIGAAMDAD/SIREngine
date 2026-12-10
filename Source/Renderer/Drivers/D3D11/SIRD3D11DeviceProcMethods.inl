// SPDX-License-Identifier: MPL-2.0
// Include in the public section of the D3d11 rendering device.
// SDK headers must already be included at file scope. C++ COM interfaces are required.
// ComPtr receivers are passed as borrowed interface pointers; Get() is required here.
// No QueryInterface, AddRef, Release or implicit synchronization.
// Caller owns capability checks, context/queue selection, lifetime and error handling.

#ifndef SIR_D3D11_NATIVE_DEVICE
#define SIR_D3D11_NATIVE_DEVICE m_pDevice.Get()
#define SIR_D3D11_UNDEF_NATIVE_DEVICE
#endif

#ifndef SIR_D3D11_NATIVE_CONTEXT
#define SIR_D3D11_NATIVE_CONTEXT m_pImmediateContext.Get()
#define SIR_D3D11_UNDEF_NATIVE_CONTEXT
#endif

#define SIR_D3D_PROC( Method, Native, Receiver, ReturnType, Parameters, Arguments ) \
	inline ReturnType Method Parameters const noexcept \
	{ \
		return ( Receiver )->Native Arguments; \
	}

#include "SIRD3D11Procs.inl"

#undef SIR_D3D_PROC
#ifdef SIR_D3D11_UNDEF_NATIVE_DEVICE
#undef SIR_D3D11_NATIVE_DEVICE
#undef SIR_D3D11_UNDEF_NATIVE_DEVICE
#endif
#ifdef SIR_D3D11_UNDEF_NATIVE_CONTEXT
#undef SIR_D3D11_NATIVE_CONTEXT
#undef SIR_D3D11_UNDEF_NATIVE_CONTEXT
#endif
