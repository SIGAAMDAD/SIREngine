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

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderBuffer.h>
#include "Renderer/RHI/SIRRenderTypes.h"
#include "SIRD3D11Shared.h"

class SIRD3D11Buffer final : public SIRRenderBuffer
{
public:
	explicit SIRD3D11Buffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& desc ) noexcept;
	~SIRD3D11Buffer() noexcept override = default;

	SIRRenderResult map( uint32_t nSizeBytes, uint32_t nOffsetBytes, void **ppMapping ) noexcept override;
	SIRRenderResult unmap( void ) noexcept override;
	SIRRenderResult invalidate( uint32_t nSizeBytes, uint32_t nOffsetBytes ) noexcept override;
	SIRRenderResult clear( void ) noexcept override;
	SIRRenderResult bind( void ) noexcept override;
	SIRRenderResult unbind( void ) noexcept override;

private:
	Microsoft::WRL::ComPtr<ID3D11Resource> m_pBuffer;
	void *m_pMapped;
};

#endif // __SIR_D3D11_BUFFER_H__
