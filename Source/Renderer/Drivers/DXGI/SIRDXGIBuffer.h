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

#ifndef __SIR_DXGI_BUFFER_H__
#define __SIR_DXGI_BUFFER_H__

#include "Renderer/Drivers/Direct3D/SIRDirect3DBuffer.h"
#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDXGIShared.h"
#include "SIRDXGITraits.h"
#include "../Direct3D/SIRDirect3DBuffer.h"

template<typename TTraits>
class SIRDXGIBuffer : public SIRDirect3DBuffer<typename TTraits::Buffer>
{
	static_assert( SIRIsDXGITraits_v<TTraits>, "TTraits must derive from SIRDXGITraits" );

public:
	SIRDXGIBuffer( const SIRDXGIBuffer& ) noexcept = delete;
	SIRDXGIBuffer( SIRDXGIBuffer&& ) noexcept = delete;
	~SIRDXGIBuffer() noexcept override = default;

	SIRDXGIBuffer& operator=( const SIRDXGIBuffer& ) noexcept = delete;
	SIRDXGIBuffer& operator=( SIRDXGIBuffer&& ) noexcept = delete;

protected:
	explicit SIRDXGIBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept;
};

#endif // __SIR_DXGI_BUFFER_H__
