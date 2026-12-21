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

#ifndef __SIR_D3D11_BUFFER_H__
#define __SIR_D3D11_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderBuffer.h>
#include <Renderer/RHI/SIRRenderSharedBuffer.h>
#include "SIRD3D11Shared.h"

/**
 * @brief A DirectX11 generic buffer implementationtation. Manages just the buffer resource
 * by itself.
 */
class SIRD3D11Buffer : public virtual SIRRenderBuffer
{
public:
	SIRD3D11Buffer( const SIRD3D11Buffer& ) noexcept = delete;
	SIRD3D11Buffer( SIRD3D11Buffer&& ) noexcept = delete;
	~SIRD3D11Buffer() noexcept override = default;

	SIRD3D11Buffer& operator=( const SIRD3D11Buffer& ) noexcept = delete;
	SIRD3D11Buffer& operator=( SIRD3D11Buffer&& ) noexcept = delete;

	SIRRenderResult suballocate( const SIRRenderBufferRange& rRange ) noexcept override;

protected:
	explicit SIRD3D11Buffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& desc ) noexcept;

	SIR_NODISCARD UINT getBindFlags( const SIRRenderBufferType eType ) const noexcept;

	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pBuffer;
};

#endif // __SIR_D3D11_BUFFER_H__
