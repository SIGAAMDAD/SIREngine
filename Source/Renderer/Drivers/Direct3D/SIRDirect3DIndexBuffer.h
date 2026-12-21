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

#ifndef __SIR_DIRECTX_INDEX_BUFFER_H__
#define __SIR_DIRECTX_INDEX_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDirect3DResource.h"
#include <Renderer/RHI/Buffers/SIRRenderIndexBuffer.h>

template<typename TBuffer>
class SIRDirect3DIndexBuffer : public SIRRenderIndexBuffer, public SIRDirectXResource<TBuffer>
{
public:
	SIRDirect3DIndexBuffer( const SIRDirect3DIndexBuffer& ) noexcept = delete;
	SIRDirect3DIndexBuffer( SIRDirect3DIndexBuffer&& ) noexcept = delete;
	~SIRDirect3DIndexBuffer() noexcept override = default;

	SIRDirect3DIndexBuffer& operator=( const SIRDirect3DIndexBuffer& ) noexcept = delete;
	SIRDirect3DIndexBuffer& operator=( SIRDirect3DIndexBuffer&& ) noexcept = delete;

protected:
	explicit SIRDirect3DIndexBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
		: SIRRenderIndexBuffer( pDevice, rDesc )
	{
	}
};

#endif // __SIR_DIRECTX_INDEX_BUFFER_H__
