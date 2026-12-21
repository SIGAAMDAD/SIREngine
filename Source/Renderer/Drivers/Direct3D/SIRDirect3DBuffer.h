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

#ifndef __SIR_DIRECT3D_BUFFER_H__
#define __SIR_DIRECT3D_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRDirect3DResource.h"
#include <Renderer/RHI/Buffers/SIRRenderBuffer.h>

template<typename TBuffer>
class SIRDirect3DBuffer : public virtual SIRRenderBuffer, public SIRDirect3DResource<TBuffer>
{
public:
	SIRDirect3DBuffer( const SIRDirect3DBuffer& ) noexcept = delete;
	SIRDirect3DBuffer( SIRDirect3DBuffer&& ) noexcept = delete;
	~SIRDirect3DBuffer() noexcept override = default;

	SIRDirect3DBuffer& operator=( const SIRDirect3DBuffer& ) noexcept = delete;
	SIRDirect3DBuffer& operator=( SIRDirect3DBuffer&& ) noexcept = delete;

protected:
};

#endif // __SIR_DIRECT3D_BUFFER_H__
