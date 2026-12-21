// SPDX-License-Identifier: MPL-2.0
// Include in the public section of SIRD3D9Device.
// Include <d3d9.h> at file scope before using this file.
// Optional Ex receiver must be supplied by the caller.

#ifndef SIR_D3D9_NATIVE_DEVICE
#define SIR_D3D9_NATIVE_DEVICE m_pDevice.Get()
#define SIR_D3D9_UNDEF_NATIVE_DEVICE
#endif

#define SIR_D3D_PROC( Method, Native, Receiver, ReturnType, Parameters, Arguments ) \
	inline ReturnType Method Parameters const noexcept \
	{ \
		return ( Receiver )->Native Arguments; \
	}

#include "SIRD3D9Procs.inl"

#undef SIR_D3D_PROC
#ifdef SIR_D3D9_UNDEF_NATIVE_DEVICE
#undef SIR_D3D9_NATIVE_DEVICE
#undef SIR_D3D9_UNDEF_NATIVE_DEVICE
#endif
