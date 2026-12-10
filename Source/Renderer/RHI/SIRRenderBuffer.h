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

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include "SIRRenderTypes.h"

enum class SIRRenderMemoryType : uint8_t
{
	DeviceLocal,
	Shared,
	Upload,
	Readback
};

struct SIRRenderBufferRange
{
	uint64_t nOffset;
	uint64_t nSize;
};

struct SIRRenderBufferStorage
{
	void *pMappedMemory;
	uint64_t nSizeBytes;
};

/**
 * @brief A base class for all render buffers.
 * @details A render buffer is a GPU side storage resource that can be used for a variety of purposes. This class is a base class for all render buffers,
 * and is not meant to be used directly. It is meant to be subclassed by specific driver buffer types, such as vertex buffers.
 */
class SIRRenderBuffer : public SIRRenderResource
{
public:
	SIRRenderBuffer( const SIRRenderBuffer& ) noexcept = delete;
	SIRRenderBuffer( SIRRenderBuffer&& ) noexcept = delete;
	virtual ~SIRRenderBuffer() noexcept = default;

	SIRRenderBuffer& operator=( const SIRRenderBuffer& ) noexcept = delete;
	SIRRenderBuffer& operator=( SIRRenderBuffer&& ) noexcept = delete;

	/**
	 * @brief Returns this buffer's internal driver type.
	 * @return The internal type of the buffer.
	 */
	constexpr SIRRenderBufferType getBufferType( void ) const noexcept;

	/**
	 * @brief Returns this buffer's size.
	 * @return The size of the buffer.
	 */
	constexpr uint64_t getSize( void ) const noexcept;

	/**
	 * @brief Maps a range of the buffer's internal storage to CPU accessible memory.
	 * @param ppMapping Ad pointer to store the mapped memory address.
	 * @return The result of the mapping operation.
	 */
	virtual SIRRenderResult map( const SIRRenderBufferRange& rRange, void **ppMapping ) noexcept = 0;

	/**
	* @brief Unmaps a previously mapped range of the buffer's internal storage.
	* @return The result of the unmapping operation.
	*/
	virtual SIRRenderResult unmap( void ) noexcept = 0;

	/**
	 * @brief Invalidates (discards) the contents of a specified buffer range.
	 * @param nSizeBytes The size of the range to invalidate.
	 * @param nOffsetBytes The offset within the buffer to invalidate.
	 * @return The result of the invalidation operation.
	 */
	virtual SIRRenderResult discard( const SIRRenderBufferRange& rRange ) noexcept = 0;

	/**
	 * @brief Clears the contents of the buffer.
	 * @param nOffsetBytes The offset within the buffer to clear.
	 * @return The result of the clear operation.
	 */
	virtual SIRRenderResult clear( const SIRRenderBufferRange& rRange ) noexcept = 0;
	/**
	 * @brief Clears the contents of the buffer.
	 * @param nOffsetBytes The offset within the buffer to clear.
	 * @return The result of the clear operation.
	 */
	virtual SIRRenderResult fill( const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept = 0;

	/**
	 * @brief Copies data from this buffer to another buffer.
	 * @return The result of the copy operation.
	 */
	virtual SIRRenderResult copy(
		const SIRResourceWritePtr<SIRRenderBuffer>& pDst,
		const SIRRenderBufferRange& rDstRange,
		const SIRRenderBufferRange& rSrcRange
	) noexcept = 0;

	/**
	 * @brief Creates a suballocation of the provided range sized in nSizeBytes at the provided nOffsetBytes within this buffer.
	 * @return The result of the slice operation.
	 */
	virtual SIRRenderResult slice( const SIRRenderBufferRange& rRange, SIRRenderBufferRange& rOut ) noexcept = 0;

	/**
	 * 
	 */
	virtual SIRRenderResult update( const SIRRenderBufferRange& rRange, const SIRSpan<uint8_t>& rData ) noexcept = 0;

protected:
	explicit SIRRenderBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_nSize( rDesc.nSizeBytes ),
		  m_eType( rDesc.eType )
	{
	}

	SIRRenderBufferStorage *m_pStorage;

	uint64_t m_nSize;
	uint64_t m_nOffset;
	SIRRenderBufferType m_eType;
};

SIR_FORCEINLINE constexpr SIRRenderBufferType SIRRenderBuffer::getBufferType( void ) const noexcept
{
	return m_eType;
}

SIR_FORCEINLINE constexpr uint64_t SIRRenderBuffer::getSize( void ) const noexcept
{
	return m_nSize;
}

#endif // __SIR_RENDER_BUFFER_H__
