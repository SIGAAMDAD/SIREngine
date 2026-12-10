/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_D3D11_DEVICE_H__
#define __SIR_D3D11_DEVICE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRD3D11Shared.h"
#include <Renderer/RHI/SIRRenderDevice.h>

// The driver owns one bounded, in-place native device (no heap allocation).
// Public headers contain no COM/DXGI/Windows SDK declarations.
class SIRD3D11Device final : public SIRRenderDevice
{
public:
	SIRD3D11Device( const SIRSharedPtr<SIRResourceGraph>& pGraph, HWND hWindow, const SIRRenderVersion& iVersion, ) noexcept
		: SIRProgrammableRenderDevice( pGraph, SIRRenderBackend::D3D11, iVersion ),
		  m_hWindow( hWindow ),
		  m_pDevice( nullptr ),
		  m_pSwapChain( nullptr )
	{
	}

	~SIRD3D11Device( void ) noexcept override;

#include "SIRD3D11DeviceProcMethods.inl"

protected:
	// Native initialization must roll back partial allocations on failure. The generation
	// is assigned before native initialization, and is never reused, even on failure.
	SIRRenderResult initializeNative( void ) noexcept override;
	SIRRenderResult waitNativeIdle( void ) noexcept override;

	// Success and DeviceLost mean the native state has been released. Other results
	// leave the device owned and permit retry; never report success before retirement.
	SIRRenderResult shutdownNative( void ) noexcept override;

private:
	HWND m_hWindow;

	Microsoft::WRL::ComPtr<ID3D11Device> m_pDevice;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_pImmediateContext;
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_pSwapChain;

	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_pRenderTarget;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_pDepthStencilView;
};

#endif // __SIR_D3D11_DEVICE_H__
