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

#ifndef __SIR_RENDER_READBACK_BUFFER_H__
#define __SIR_RENDER_READBACK_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderMappedBuffer.h"

class SIRRenderReadbackBuffer : public virtual SIRRenderMappedBuffer
{
public:
	SIRRenderReadbackBuffer( const SIRRenderReadbackBuffer& ) noexcept = delete;
	SIRRenderReadbackBuffer( SIRRenderReadbackBuffer&& ) noexcept = delete;
	~SIRRenderReadbackBuffer() noexcept override = default;

	SIRRenderReadbackBuffer& operator=( const SIRRenderReadbackBuffer& ) noexcept = delete;
	SIRRenderReadbackBuffer& operator=( SIRRenderReadbackBuffer&& ) noexcept = delete;

	SIR_NODISCARD SIRRenderBufferMemoryUsage getUsage( void ) const noexcept override;

protected:
	SIRRenderReadbackBuffer( void ) noexcept = default;
};

SIR_FORCEINLINE SIRRenderBufferMemoryUsage SIRRenderReadbackBuffer::getUsage( void ) const noexcept
{
	return SIRRenderBufferMemoryUsage::Readback;
}

#endif // __SIR_RENDER_READBACK_BUFFER_H__
