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

#ifndef __SIR_RENDER_VALIDATION_UTILS_H__
#define __SIR_RENDER_VALIDATION_UTILS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/Shared/SIRRenderFormatUtils.h>
#include <Renderer/RHI/SIRRenderCommandTypes.h>

// Compare exact device lifetimes, not merely backend or device indices.
[[nodiscard]] constexpr bool SIRRenderAreDeviceIdentitiesEqual( const SIRRenderDeviceIdentity& rFirst, const SIRRenderDeviceIdentity& rSecond ) noexcept
{
	return rFirst.nDeviceId == rSecond.nDeviceId && rFirst.nDeviceEpoch == rSecond.nDeviceEpoch;
}

[[nodiscard]] constexpr bool SIRRenderIsDeviceGenerationUsable(
	const SIRRenderDeviceIdentity& rExpected,
	const SIRRenderDeviceIdentity& rCurrent,
	bool bInitialized,
	bool bLost
) noexcept
{
	return bInitialized && !bLost && SIRRenderAreDeviceIdentitiesEqual( rExpected, rCurrent );
}

// WHOLE_SIZE is deliberately rejected here; normalize it at the operation boundary
// only for commands whose contract explicitly supports it.
[[nodiscard]] constexpr bool SIRRenderIsValidBufferRange( uint64_t nBufferSize, const SIRRenderBufferRange& rRange ) noexcept
{
	return rRange.nOffsetBytes <= nBufferSize && rRange.nSizeBytes <= nBufferSize - rRange.nOffsetBytes;
}

[[nodiscard]] constexpr bool SIRRenderIsValidByteView( const SIRRenderByteView& rBytes ) noexcept
{
	return rBytes.nSizeBytes == 0 || rBytes.pData != nullptr;
}

// Structural descriptor checks. Backend-specific flags, alignment, format support,
// memory placement and usage combinations remain native-driver responsibilities.
[[nodiscard]] constexpr bool SIRRenderIsValidBufferDescription( const SIRRenderBufferDesc& rDescription ) noexcept
{
	return rDescription.nSizeBytes != 0;
}

[[nodiscard]] constexpr bool SIRRenderIsValidBufferInitialData( const SIRRenderBufferDesc& rDescription, const SIRRenderBufferInitialData& rData ) noexcept
{
	return SIRRenderIsValidBufferRange( rDescription.nSizeBytes, rData.range ) && SIRRenderIsValidByteView( rData.bytes ) &&
		   rData.bytes.nSizeBytes == rData.range.nSizeBytes;
}

[[nodiscard]] constexpr bool SIRRenderIsValidTextureDescription( const SIRRenderTextureDesc& rDescription ) noexcept
{
	if ( rDescription.nWidth == 0 || rDescription.nArrayLayers == 0 || rDescription.nMipCount == 0 ) {
		return false;
	}
	if ( rDescription.nHeight == 0 || rDescription.nDepth == 0 || rDescription.eFormat == SIRRenderFormat::Unknown ) {
		return false;
	}
	if ( rDescription.eDimension == SIRRenderTextureDimension::Texture1D ) {
		if ( rDescription.nHeight != 1 || rDescription.nDepth != 1 ) {
			return false;
		}
	} else if ( rDescription.eDimension == SIRRenderTextureDimension::Texture2D ) {
		if ( rDescription.nDepth != 1 ) {
			return false;
		}
	} else if ( rDescription.eDimension == SIRRenderTextureDimension::Texture3D ) {
		if ( rDescription.nArrayLayers != 1 ) {
			return false;
		}
	} else if ( rDescription.eDimension == SIRRenderTextureDimension::Cube ) {
		if ( rDescription.nDepth != 1 || rDescription.nWidth != rDescription.nHeight ) {
			return false;
		}
		if ( rDescription.nArrayLayers % 6 != 0 ) {
			return false;
		}
	} else {
		return false;
	}

	if ( rDescription.samples.nCount > 1 ) {
		if ( rDescription.eDimension != SIRRenderTextureDimension::Texture2D || rDescription.nMipCount != 1 ) {
			return false;
		}
	}

	uint32_t nMaximumExtent = rDescription.nWidth;
	if ( rDescription.nHeight > nMaximumExtent ) {
		nMaximumExtent = rDescription.nHeight;
	}
	if ( rDescription.nDepth > nMaximumExtent ) {
		nMaximumExtent = rDescription.nDepth;
	}

	uint32_t nMaximumMips = 0;
	while ( nMaximumExtent != 0 ) {
		++nMaximumMips;
		nMaximumExtent >>= 1;
	}
	return rDescription.nMipCount <= nMaximumMips;
}

[[nodiscard]] constexpr uint32_t SIRRenderGetMipDimension( uint32_t nBase, uint32_t nMip ) noexcept
{
	if ( nBase == 0 ) {
		return 0;
	}
	if ( nMip >= 32 ) {
		return 1;
	}
	const uint32_t nDimension = nBase >> nMip;
	return nDimension == 0 ? 1 : nDimension;
}

struct SIRRenderMipExtent
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nDepth;
};

[[nodiscard]] constexpr SIRRenderMipExtent SIRRenderGetMipExtent( const SIRRenderTextureDesc& rTexture, uint32_t nMip ) noexcept
{
	const uint32_t nHeight = rTexture.eDimension == SIRRenderTextureDimension::Texture1D ? 1 : rTexture.nHeight;
	const uint32_t nDepth = rTexture.eDimension == SIRRenderTextureDimension::Texture3D ? rTexture.nDepth : 1;
	return { SIRRenderGetMipDimension( rTexture.nWidth, nMip ), SIRRenderGetMipDimension( nHeight, nMip ), SIRRenderGetMipDimension( nDepth, nMip ) };
}

// Only universal range checks. Native format, usage, 3D view and plane restrictions
// remain backend validations. SIRRange arithmetic is subtraction-based to avoid overflow.
[[nodiscard]] constexpr bool SIRRenderIsValidSubresourceRange( const SIRRenderTextureDesc& rTexture, const SIRRenderSubresourceRange& rRange ) noexcept
{
	if ( rRange.nMipCount == 0 || rRange.nLayerCount == 0 || rRange.nAspectMask == 0 ) {
		return false;
	}
	if ( rRange.nBaseMip >= rTexture.nMipCount || rRange.nMipCount > rTexture.nMipCount - rRange.nBaseMip ) {
		return false;
	}
	if ( rRange.nBaseLayer >= rTexture.nArrayLayers || rRange.nLayerCount > rTexture.nArrayLayers - rRange.nBaseLayer ) {
		return false;
	}
	const uint32_t nAllowedAspects = SIRRenderGetFormatAspectMask( rTexture.eFormat );
	return ( rRange.nAspectMask & nAllowedAspects ) == rRange.nAspectMask;
}

// Returns false on unsupported format packing or arithmetic overflow. This is the
// tightly packed logical footprint of ONE mip/layer, not the native resource size.
[[nodiscard]] constexpr bool SIRRenderCalculateTightMipBytes( const SIRRenderTextureDesc& rTexture, uint32_t nMip, uint64_t& nOutBytes ) noexcept
{
	nOutBytes = 0;
	// Multisample storage is not a CPU-linear mip footprint.
	if ( rTexture.samples.nCount > 1 || nMip >= rTexture.nMipCount ) {
		return false;
	}
	const SIRRenderFormatBlockLayout block = SIRRenderGetFormatBlockLayout( rTexture.eFormat );
	if ( block.nWidth == 0 || block.nHeight == 0 || block.nBytes == 0 ) {
		return false;
	}
	const SIRRenderMipExtent extent = SIRRenderGetMipExtent( rTexture, nMip );
	if ( extent.nWidth == 0 || extent.nHeight == 0 || extent.nDepth == 0 ) {
		return false;
	}
	const uint64_t nBlocksX = ( ( uint64_t )extent.nWidth + block.nWidth - 1 ) / block.nWidth;
	const uint64_t nBlocksY = ( ( uint64_t )extent.nHeight + block.nHeight - 1 ) / block.nHeight;
	const uint64_t nMax = UINT64_MAX;
	if ( nBlocksX > nMax / nBlocksY ) {
		return false;
	}
	const uint64_t nBlocksPerSlice = nBlocksX * nBlocksY;
	if ( nBlocksPerSlice > nMax / extent.nDepth ) {
		return false;
	}
	const uint64_t nBlocks = nBlocksPerSlice * extent.nDepth;
	if ( nBlocks > nMax / block.nBytes ) {
		return false;
	}
	nOutBytes = nBlocks * block.nBytes;
	return true;
}

#endif // __SIR_RENDER_VALIDATION_UTILS_H__
