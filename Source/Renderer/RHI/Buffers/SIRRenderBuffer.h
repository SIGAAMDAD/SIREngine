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

#ifndef __SIR_RENDER_BUFFER_H__
#define __SIR_RENDER_BUFFER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "../SIRRenderResource.h"
#include "../SIRRenderTypes.h"

/**
 * @brief A base class for all render buffers.
 * @details A render buffer is a GPU side storage resource that can be used for a variety of purposes. This class is a base class for all render buffers,
 * and is not meant to be used directly. It is meant to be subclassed by specific driver buffer types, such as vertex buffers.
 */
class SIRRenderBuffer : public virtual SIRRenderResource
{
public:
	SIRRenderBuffer( const SIRRenderBuffer& ) noexcept = delete;
	SIRRenderBuffer( SIRRenderBuffer&& ) noexcept = delete;
	~SIRRenderBuffer() noexcept override = default;

	SIRRenderBuffer& operator=( const SIRRenderBuffer& ) noexcept = delete;
	SIRRenderBuffer& operator=( SIRRenderBuffer&& ) noexcept = delete;

	/**
	 * @brief Returns this buffer's internal driver type.
	 * @return The internal type of the buffer.
	 */
	SIR_NODISCARD SIRRenderBufferType getBufferType( void ) const noexcept;

	/**
	 * @brief Returns this buffer's size.
	 * @return The size of the buffer.
	 */
	SIR_NODISCARD uint64_t getSize( void ) const noexcept;

	/**
	 * @brief
	 * @return
	 */
	SIR_NODISCARD virtual SIRRenderBufferMemoryUsage getUsage( void ) const noexcept = 0;

	/**
	 * @brief Creates an allocation within the provided range of a parent buffer.
	 * @param rRange The range to suballocation.
	 * @return The result of the suballocation operation.
	 */
	SIR_NODISCARD virtual SIRRenderResult suballocate( const SIRRenderBufferRange& rRange ) noexcept = 0;

protected:
	explicit SIRRenderBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_nSize( rDesc.nSizeBytes ),
		  m_eType( rDesc.eType )
	{
	}

	uint64_t m_nSize;
	SIRRenderBufferType m_eType;
};

SIR_FORCEINLINE SIRRenderBufferType SIRRenderBuffer::getBufferType( void ) const noexcept
{
	return m_eType;
}

SIR_FORCEINLINE uint64_t SIRRenderBuffer::getSize( void ) const noexcept
{
	return m_nSize;
}

#endif // __SIR_RENDER_BUFFER_H__
