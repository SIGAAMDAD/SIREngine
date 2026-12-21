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

#ifndef __SIR_GL_MAPPED_BUFFER_H__
#define __SIR_GL_MAPPED_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Renderer/RHI/SIRRenderMappedBuffer.h>
#include "SIRGLBuffer.h"

class SIRGLMappedBuffer : public virtual SIRRenderMappedBuffer, public SIRGLBuffer
{
public:
	SIRGLMappedBuffer( const SIRGLMappedBuffer& ) noexcept = delete;
	SIRGLMappedBuffer( SIRGLMappedBuffer&& ) noexcept = delete;
	~SIRGLMappedBuffer() noexcept override;

	SIRGLMappedBuffer& operator=( const SIRGLMappedBuffer& ) noexcept = delete;
	SIRGLMappedBuffer& operator=( SIRGLMappedBuffer&& ) noexcept = delete;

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

	/**
	 * @brief
	 */
	SIR_NODISCARD SIRRenderResult clear( const SIRRenderBufferRange& rRange ) noexcept override;

protected:
	using FlushInternal = SIRRenderResult ( * )( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange );
	using InvalidateInternal = SIRRenderResult ( * )( const SIRRenderBufferRange& rRange );

	SIRRenderResult flushCoherent( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushMappedUnsynchronized( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushMappedInvalidateRange( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushInvalidate( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushOrphan( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushMappedUnsynchronizedDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushMappedInvalidateRangeDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushInvalidateDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult flushOrphanDSA( SIRGLDevice& glDevice, const SIRRenderBufferRange& rRange ) noexcept;

	explicit SIRGLMappedBuffer(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderBufferDesc& rDesc,
		const GLbitfield eStorageFlags,
		const GLenum eUsageFlags,
		const GLenum eMapFlags
	) noexcept;

	FlushInternal m_pfnFlushInternal;
	const GLenum m_eMapFlags;
};

#endif // __SIR_GL_MAPPED_BUFFER_H__
