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

#ifndef __SIR_RENDER_MAPPED_BUFFER_H__
#define __SIR_RENDER_MAPPED_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRRenderBuffer.h"

/**
 * @brief A CPU side mapped buffer. This buffer type is used for general purpose storage of data that can be read and written by the
 * CPU.
 */
class SIRRenderMappedBuffer : public virtual SIRRenderBuffer
{
public:
	SIRRenderMappedBuffer( const SIRRenderMappedBuffer& ) noexcept = delete;
	SIRRenderMappedBuffer( SIRRenderMappedBuffer&& ) noexcept = delete;
	~SIRRenderMappedBuffer() noexcept override = default;

	SIRRenderMappedBuffer& operator=( const SIRRenderMappedBuffer& ) noexcept = delete;
	SIRRenderMappedBuffer& operator=( SIRRenderMappedBuffer&& ) noexcept = delete;

	/**
	 * @brief
	 * @param rRange
	 * @param ppMapping
	 * @returns
	 */
	SIR_NODISCARD virtual SIRRenderResult map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept = 0;

	/**
	 * @brief
	 * @param rRange
	 * @returns
	 */
	SIR_NODISCARD virtual SIRRenderResult flush( const SIRRenderBufferRange& rRange ) noexcept = 0;

	/**
	 * @brief
	 * @param rRange
	 * @returns
	 */
	SIR_NODISCARD virtual SIRRenderResult invalidate( const SIRRenderBufferRange& rRange ) noexcept = 0;

	/**
	 * @brief
	 * @param rRange
	 * @returns
	 */
	SIR_NODISCARD virtual SIRRenderResult clear( const SIRRenderBufferRange& rRange ) noexcept = 0;

protected:
	explicit SIRRenderMappedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
		: SIRRenderBuffer( pDevice, rDesc ),
		  m_pMapping( nullptr ),
		  m_MappedRange( 0, 0 )
	{
	}

	uint64_t rotate( void ) noexcept
	{
		m_MappedRange.nOffset += m_nSize / 3;
		return m_MappedRange.nOffset;
	}

	// The currently mapped buffer range within the rotating ring buffer.
	SIRRenderBufferRange m_MappedRange;

	// Either a GPU persistent mapping, or a CPU side shadow copy.
	void *m_pMapping;
};

#endif // __SIR_RENDER_MAPPED_BUFFER_H__
