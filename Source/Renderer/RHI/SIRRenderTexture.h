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

#ifndef __SIR_RENDER_TEXTURE_H__
#define __SIR_RENDER_TEXTURE_H__

#include "Core/Platform/SIRCompiler.h"
#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include "SIRRenderTypes.h"

class SIRRenderTexture : public virtual SIRRenderResource
{
public:
	SIRRenderTexture( const SIRRenderTexture& rOther ) noexcept;
	SIRRenderTexture( SIRRenderTexture&& rOther ) noexcept;
	~SIRRenderTexture() noexcept override = default;

	SIRRenderTexture& operator=( const SIRRenderTexture& rOther ) noexcept;
	SIRRenderTexture& operator=( SIRRenderTexture&& rOther ) noexcept;

	/**
	 * @brief Returns the texture's width.
	 * @return The width of the texture.
	 */
	SIR_NODISCARD uint32_t getWidth( void ) const noexcept;

	/**
	 * @brief Returns the texture's height.
	 * @return The height of the texture.
	 */
	SIR_NODISCARD uint32_t getHeight( void ) const noexcept;

	/**
	 * @brief Returns the texture's dimension.
	 * @return The dimension of the texture.
	 */
	SIR_NODISCARD SIRRenderTextureDimension getDimension( void ) const noexcept;

	/**
	 * @brief Returns the texture's format.
	 * @return The format of the texture.
	 */
	SIR_NODISCARD SIRRenderFormat getFormat( void ) const noexcept;

	/**
	 * @brief Clears the texture's storage.
	 * @param rRegion The region of the texture's storage to clear.
	 * @return The result of the clear operation.
	 */
	SIR_NODISCARD virtual SIRRenderResult clear( const SIRRenderRect& rRegion ) noexcept = 0;

	/**
	 * @brief Copies memory from the texture's storage into another texture.
	 * @param pDest The destination texture to copy the storage into.
	 * @return The result of the copy operation.
	 */
	SIR_NODISCARD virtual SIRRenderResult copy( SIRResourceWritePtr<SIRRenderTexture>& pDest, const SIRRenderRect& rRegion ) noexcept = 0;

	/**
	 * @brief Copies memory from the texture's storage into rDest. The size of which is determined by rRegion
	 * @param rDest The destination memory to copy the texture's storage into.
	 * @param rRegion The size of the memory to copy into rDest.
	 * @return The result of the copy operation.
	 */
	SIR_NODISCARD virtual SIRRenderResult read( SIRSpan<uint8_t>& rDest, const SIRRenderRect& rRegion ) noexcept = 0;

	/**
	 * @brief Uploads data to the texture's storage.
	 * @param rSource The source data to upload.
	 * @param rSourceRegion The region of the source data to upload into the texture's storage.
	 * @param rTargetRegion The region into the texture's storage to overwrite.
	 * @return The result of the upload operation.
	 */
	SIR_NODISCARD virtual SIRRenderResult upload(
		const SIRSpan<const uint8_t>& rSource,
		const SIRRenderRect& rSourceRegion,
		const SIRRenderRect& rTargetRegion
	) noexcept = 0;

protected:
	explicit SIRRenderTexture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept
		: SIRRenderResource( pDevice ),
		  m_nWidth( rDesc.nWidth ),
		  m_nHeight( rDesc.nHeight ),
		  m_eFormat( rDesc.eFormat ),
		  m_eDimension( rDesc.eDimension )
	{
	}

	uint32_t m_nWidth;
	uint32_t m_nHeight;
	SIRRenderFormat m_eFormat;
	SIRRenderTextureDimension m_eDimension;
};

SIR_FORCEINLINE uint32_t SIRRenderTexture::getWidth( void ) const noexcept
{
	return m_nWidth;
}

SIR_FORCEINLINE uint32_t SIRRenderTexture::getHeight( void ) const noexcept
{
	return m_nHeight;
}

SIR_FORCEINLINE SIRRenderTextureDimension SIRRenderTexture::getDimension( void ) const noexcept
{
	return m_eDimension;
}

SIR_FORCEINLINE SIRRenderFormat SIRRenderTexture::getFormat( void ) const noexcept
{
	return m_eFormat;
}

#endif // __SIR_RENDER_TEXTURE_H__
