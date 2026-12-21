// SPDX-License-Identifier: MPL-2.0
// Include in the public section of the D3D12 rendering device.
// Include d3d12.h and dxgi1_6.h at file scope first; C++ COM interfaces required.
// ComPtr receivers are borrowed interface pointers; Get() is required here.
// No wrapper-added QueryInterface, AddRef, Release or synchronization.
// Caller owns capability checks, command-list/queue selection, lifetime and errors.
// Optional: define SIR_D3D12_NATIVE_COMMAND_LIST to a borrowed graphics-list
// expression before inclusion to enable implicit command-list overloads.
// Queues and all versioned interfaces always require explicit receivers.

#ifndef SIR_D3D12_NATIVE_DEVICE
#define SIR_D3D12_NATIVE_DEVICE m_pDevice.Get()
#define SIR_D3D12_UNDEF_NATIVE_DEVICE
#endif

#define SIR_D3D_PROC( Method, Native, Receiver, ReturnType, Parameters, Arguments ) \
    inline ReturnType Method Parameters const noexcept \
    { \
        return ( Receiver )->Native Arguments; \
    }

#include "SIRD3D12Procs.inl"

#undef SIR_D3D_PROC
#ifdef SIR_D3D12_UNDEF_NATIVE_DEVICE
#undef SIR_D3D12_NATIVE_DEVICE
#undef SIR_D3D12_UNDEF_NATIVE_DEVICE
#endif
