/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_D3D12_DEVICE_H__
#define __SIR_D3D12_DEVICE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D12Shared.h"
#include "../DXGI/SIRDXGIDevice.h"

class SIRD3D12Device final : public SIRDXGIDevice<D3D12Traits>
{
public:
	SIRD3D12Device() noexcept;
	SIRD3D12Device( const SIRD3D12Device& ) noexcept = delete;
	SIRD3D12Device( SIRD3D12Device&& ) noexcept = delete;
	~SIRD3D12Device() noexcept = default;

	SIRD3D12Device& operator=( const SIRD3D12Device& ) noexcept = delete;
	SIRD3D12Device& operator=( SIRD3D12Device&& ) noexcept = delete;

	SIR_NODISCARD constexpr Microsoft::WRL::ComPtr<ID3D12Heap>& getHeap( void ) noexcept;
	SIR_NODISCARD constexpr const Microsoft::WRL::ComPtr<ID3D12Heap>& getHeap( void ) const noexcept;

#include "SIRD3D12DeviceProcMethods.inl"

private:
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_pSwapChain;
	Microsoft::WRL::ComPtr<ID3D12Device> m_pDevice;
	Microsoft::WRL::ComPtr<ID3D12Heap> m_pHeap;
};

SIR_FORCEINLINE constexpr Microsoft::WRL::ComPtr<ID3D12Heap>& SIRD3D12Device::getHeap( void ) noexcept
{
	return m_pHeap;
}

SIR_FORCEINLINE constexpr const Microsoft::WRL::ComPtr<ID3D12Heap>& SIRD3D12Device::getHeap( void ) const noexcept
{
	return m_pHeap;
}

#endif // __SIR_D3D12_DEVICE_H__
