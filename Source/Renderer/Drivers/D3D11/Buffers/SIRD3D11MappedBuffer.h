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

#ifndef __SIR_D3D11_MAPPED_BUFFER_H__
#define __SIR_D3D11_MAPPED_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderMappedBuffer.h>
#include "SIRD3D11Buffer.h"

class SIRD3D11MappedBuffer : public virtual SIRRenderMappedBuffer, public virtual SIRD3D11Buffer
{
public:
	SIRD3D11MappedBuffer( const SIRD3D11MappedBuffer& ) noexcept = delete;
	SIRD3D11MappedBuffer( SIRD3D11MappedBuffer&& ) noexcept = delete;
	~SIRD3D11MappedBuffer() noexcept override = default;

	SIRD3D11MappedBuffer& operator=( const SIRD3D11MappedBuffer& ) noexcept = delete;
	SIRD3D11MappedBuffer& operator=( SIRD3D11MappedBuffer&& ) noexcept = delete;

	/**
	 * @brief
	 */
	SIR_NODISCARD SIRRenderResult map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept override;

	/**
	 * @brief
	 */
	SIR_NODISCARD SIRRenderResult flush( const SIRRenderBufferRange& rRange ) noexcept override;

	/**
	 * @brief
	 */
	SIR_NODISCARD SIRRenderResult invalidate( const SIRRenderBufferRange& rRange ) noexcept override;

protected:
	explicit SIRD3D11MappedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc, const D3D11_MAP eMapFlags ) noexcept;

	D3D11_MAP m_eMapFlags;
};

#endif // __SIR_D3D11_MAPPED_BUFFER_H__
