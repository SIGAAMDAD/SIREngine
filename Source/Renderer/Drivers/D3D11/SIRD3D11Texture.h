/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_D3D11_TEXTURE_H__
#define __SIR_D3D11_TEXTURE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderTexture.h>
#include "SIRD3D11Shared.h"

class SIRD3D11Texture final : public SIRRenderTexture
{
public:
	explicit SIRD3D11Texture( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderTextureDesc& rDesc ) noexcept;
	~SIRD3D11Texture() noexcept override = default;

	/**
	 * @brief Clears the texture's storage.
	 * @param rRegion The region of the texture's storage to clear.
	 * @return The result of the clear operation.
	 */
	SIRRenderResult clear( const SIRRenderRect& rRegion ) noexcept override;

	/**
	 * @brief Copies memory from the texture's storage into another texture.
	 * @param pDest The destination texture to copy the storage into.
	 * @return The result of the copy operation.
	 */
	SIRRenderResult copy( SIRResourceWritePtr<SIRRenderTexture>& pDest, const SIRRenderRect& rRegion ) noexcept override;

	/**
	 * @brief Copies memory from the texture's storage into rDest. The size of which is determined by rRegion
	 * @param rDest The destination memory to copy the texture's storage into.
	 * @param rRegion The size of the memory to copy into rDest.
	 * @return The result of the copy operation.
	 */
	SIRRenderResult read( SIRSpan<uint8_t>& rDest, const SIRRenderRect& rRegion ) noexcept override;

	/**
	 * @brief Uploads data to the texture's storage.
	 * @param rSource The source data to upload.
	 * @param rSourceRegion The region of the source data to upload into the texture's storage.
	 * @param rTargetRegion The region into the texture's storage to overwrite.
	 * @return The result of the upload operation.
	 */
	SIRRenderResult upload( const SIRSpan<const uint8_t>& rSource, const SIRRenderRect& rSourceRegion, const SIRRenderRect& rTargetRegion ) noexcept override;

private:
	void createTexture1D( const SIRRenderTextureDesc& rDesc ) noexcept;
	void createTexture2D( const SIRRenderTextureDesc& rDesc ) noexcept;
	void createTexture3D( const SIRRenderTextureDesc& rDesc ) noexcept;
	void createCubemapArray( const SIRRenderTextureDesc& rDesc ) noexcept;
	void createCubemap( const SIRRenderTextureDesc& rDesc ) noexcept;

	// D3D11 uses distinct interfaces for each texture dimensionality.
	Microsoft::WRL::ComPtr<ID3D11Resource> m_pTexture;

	// Shader resource view (always created for sampled usage)
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_pSRV;

	// Lazily-created staging counterpart for exact CPU mapping on any dimension.
	Microsoft::WRL::ComPtr<ID3D11Resource> m_pStagingResource;
};

#endif // __SIR_D3D11_TEXTURE_H__
