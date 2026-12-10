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

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderBuffer.h"
#include "SIRRenderTypes.h"

/**
 * A CPU side mapped buffer. This buffer type is used for general purpose storage of data that can be read and written by the
 * CPU.
 */
class SIRRenderMappedBuffer : public SIRRenderBuffer
{
public:
	SIRRenderMappedBuffer( const SIRRenderMappedBuffer& ) noexcept = delete;
	SIRRenderMappedBuffer( SIRRenderMappedBuffer&& ) noexcept = delete;
	virtual ~SIRRenderMappedBuffer() noexcept = default;

	constexpr SIRRenderBufferMapFlags getMapFlags( void ) const noexcept;

protected:
	explicit SIRRenderMappedBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc, SIRRenderBufferMapFlags eMapFlags ) noexcept
		: SIRRenderBuffer( pDevice, rDesc ),
		  m_eMapFlags( eMapFlags )
	{
	}

	SIRRenderBufferMapFlags m_eMapFlags;
};

SIR_FORCEINLINE constexpr SIRRenderBufferMapFlags SIRRenderMappedBuffer::getMapFlags( void ) const noexcept
{
	return m_eMapFlags;
}

#endif // __SIR_RENDER_MAPPED_BUFFER_H__
