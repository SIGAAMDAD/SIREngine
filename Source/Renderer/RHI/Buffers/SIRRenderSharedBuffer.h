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

#ifndef __SIR_RENDER_SHARED_BUFFER_H__
#define __SIR_RENDER_SHARED_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderMappedBuffer.h"

/**
 * @brief a CPU/GPU read/write storage buffer for sharing a region of mapped persistent memory.
 */
class SIRRenderSharedBuffer : public virtual SIRRenderMappedBuffer
{
public:
	SIRRenderSharedBuffer( const SIRRenderSharedBuffer& ) noexcept = delete;
	SIRRenderSharedBuffer( SIRRenderSharedBuffer&& ) noexcept = delete;
	~SIRRenderSharedBuffer() noexcept override = default;

	SIRRenderSharedBuffer& operator=( const SIRRenderSharedBuffer& ) noexcept = delete;
	SIRRenderSharedBuffer& operator=( SIRRenderSharedBuffer&& ) noexcept = delete;

	SIR_NODISCARD SIRRenderBufferMemoryUsage getUsage( void ) const noexcept override;

protected:
	SIRRenderSharedBuffer( void ) noexcept = default;
};

SIR_FORCEINLINE SIRRenderBufferMemoryUsage SIRRenderSharedBuffer::getUsage( void ) const noexcept
{
	return SIRRenderBufferMemoryUsage::Shared;
}

#endif // __SIR_RENDER_SHARED_BUFFER_H__
