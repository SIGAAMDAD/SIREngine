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

#ifndef __SIR_RENDER_UPLOAD_BUFFER_H__
#define __SIR_RENDER_UPLOAD_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderMappedBuffer.h"

/**
 * @brief A CPU write only and GPU read only buffer.
 */
class SIRRenderUploadBuffer : public virtual SIRRenderMappedBuffer
{
public:
	SIRRenderUploadBuffer( const SIRRenderUploadBuffer& ) noexcept = delete;
	SIRRenderUploadBuffer( SIRRenderUploadBuffer&& ) noexcept = delete;
	~SIRRenderUploadBuffer() noexcept override = default;

	SIRRenderUploadBuffer& operator=( const SIRRenderUploadBuffer& ) noexcept = delete;
	SIRRenderUploadBuffer& operator=( SIRRenderUploadBuffer&& ) noexcept = delete;

	SIR_NODISCARD SIRRenderBufferMemoryUsage getUsage( void ) const noexcept override;

protected:
	SIRRenderUploadBuffer( void ) noexcept = default;
};

SIR_FORCEINLINE SIRRenderBufferMemoryUsage SIRRenderUploadBuffer::getUsage( void ) const noexcept
{
	return SIRRenderBufferMemoryUsage::Upload;
}

#endif // __SIR_RENDER_UPLOAD_BUFFER_H__
