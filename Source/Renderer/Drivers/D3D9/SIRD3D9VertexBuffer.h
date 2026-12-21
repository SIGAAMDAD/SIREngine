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

#ifndef __SIR_D3D9_VERTEX_BUFFER_H__
#define __SIR_D3D9_VERTEX_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D9Shared.h"
#include <Renderer/RHI/Buffers/SIRRenderVertexBuffer.h>

class SIRD3D9VertexBuffer final : public SIRRenderVertexBuffer
{
public:
	explicit SIRD3D9VertexBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept;
	SIRD3D9VertexBuffer( const SIRD3D9VertexBuffer& ) noexcept = delete;
	SIRD3D9VertexBuffer( SIRD3D9VertexBuffer&& ) noexcept = delete;
	~SIRD3D9VertexBuffer() noexcept override;

	SIR_NODISCARD SIRRenderResult map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept override;
	SIR_NODISCARD SIRRenderResult flush( const SIRRenderBufferRange& rRange ) noexcept override;
	SIR_NODISCARD SIRRenderResult invalidate( const SIRRenderBufferRange& rRange ) noexcept override;
	SIR_NODISCARD SIRRenderResult clear( const SIRRenderBufferRange& rRange ) noexcept override;

private:
	Microsoft::WRL::ComPtr<IDirect3DVertexBuffer9> m_pBuffer;
};

#endif // __SIR_D3D9_VERTEX_BUFFER_H__
