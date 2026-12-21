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

#ifndef __SIR_D3D12_BUFFER_H__
#define __SIR_D3D12_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D12Shared.h"
#include <Renderer/RHI/SIRRenderBuffer.h>

class SIRD3D12Buffer : public virtual SIRRenderBuffer
{
public:
	explicit SIRD3D12Buffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept;
	SIRD3D12Buffer( const SIRD3D12Buffer& ) noexcept = delete;
	SIRD3D12Buffer( SIRD3D12Buffer&& ) noexcept = delete;
	~SIRD3D12Buffer() noexcept override = default;

	SIRD3D12Buffer& operator=( const SIRD3D12Buffer& ) noexcept = delete;
	SIRD3D12Buffer& operator=( SIRD3D12Buffer&& ) noexcept = delete;

	SIR_NODISCARD SIRRenderResult suballocate( const SIRRenderBufferRange& rRange ) noexcept override;

private:
	Microsoft::WRL::ComPtr<ID3D12Resource> m_pBuffer;
};

#endif // __SIR_D3D12_BUFFER_H__
