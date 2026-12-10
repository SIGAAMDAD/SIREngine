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

#ifndef __SIR_RENDER_FORMAT_UTILS_H__
#define __SIR_RENDER_FORMAT_UTILS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderTypes.h>

// Logical format packing only. Native texture pitches, allocation sizes, aspect plane
// storage and alignment remain the authority of the selected device/driver.
struct SIRRenderFormatBlockLayout
{
	uint8_t nWidth;
	uint8_t nHeight;
	uint8_t nBytes;
};

[[nodiscard]] constexpr SIRRenderFormatBlockLayout SIRRenderGetFormatBlockLayout( SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
	case SIRRenderFormat::R8Unorm:
	case SIRRenderFormat::R8Snorm:
	case SIRRenderFormat::R8Uint:
	case SIRRenderFormat::R8Sint:
	case SIRRenderFormat::A8Unorm:
	case SIRRenderFormat::L8Unorm:
	case SIRRenderFormat::S8Uint:
	case SIRRenderFormat::Rgb332Unorm:
	case SIRRenderFormat::A4l4Unorm:
	case SIRRenderFormat::P8Uint:
		return { 1, 1, 1 };

	case SIRRenderFormat::Rg8Unorm:
	case SIRRenderFormat::Rg8Snorm:
	case SIRRenderFormat::Rg8Uint:
	case SIRRenderFormat::Rg8Sint:
	case SIRRenderFormat::R16Unorm:
	case SIRRenderFormat::R16Snorm:
	case SIRRenderFormat::R16Uint:
	case SIRRenderFormat::R16Sint:
	case SIRRenderFormat::R16Float:
	case SIRRenderFormat::Rgb565Unorm:
	case SIRRenderFormat::Rgba5551Unorm:
	case SIRRenderFormat::Rgba4444Unorm:
	case SIRRenderFormat::La8Unorm:
	case SIRRenderFormat::L16Unorm:
	case SIRRenderFormat::A1rgb5Unorm:
	case SIRRenderFormat::X1rgb5Unorm:
	case SIRRenderFormat::Argb4Unorm:
	case SIRRenderFormat::D16Unorm:
	case SIRRenderFormat::D15UnormS1Uint:
	case SIRRenderFormat::A8rgb332Unorm:
	case SIRRenderFormat::A8p8Uint:
		return { 1, 1, 2 };

	case SIRRenderFormat::Rgb8Unorm:
	case SIRRenderFormat::Bgr8Unorm:
	case SIRRenderFormat::D24Unorm:
		return { 1, 1, 3 };

	case SIRRenderFormat::Rgba8Unorm:
	case SIRRenderFormat::Rgba8Snorm:
	case SIRRenderFormat::Rgba8Uint:
	case SIRRenderFormat::Rgba8Sint:
	case SIRRenderFormat::Rgba8Srgb:
	case SIRRenderFormat::Bgra8Unorm:
	case SIRRenderFormat::Bgra8Srgb:
	case SIRRenderFormat::Bgrx8Unorm:
	case SIRRenderFormat::Rgbx8Unorm:
	case SIRRenderFormat::Rg16Unorm:
	case SIRRenderFormat::Rg16Snorm:
	case SIRRenderFormat::Rg16Uint:
	case SIRRenderFormat::Rg16Sint:
	case SIRRenderFormat::Rg16Float:
	case SIRRenderFormat::R32Uint:
	case SIRRenderFormat::R32Sint:
	case SIRRenderFormat::R32Float:
	case SIRRenderFormat::Rgb10a2Unorm:
	case SIRRenderFormat::Rgb10a2Uint:
	case SIRRenderFormat::R11g11b10Float:
	case SIRRenderFormat::Rgb9e5Ufloat:
	case SIRRenderFormat::A2rgb10Unorm:
	case SIRRenderFormat::D24UnormS8Uint:
	case SIRRenderFormat::D24UnormX8:
	case SIRRenderFormat::D24UnormS4Uint:
	case SIRRenderFormat::D32Unorm:
	case SIRRenderFormat::D32Float:
		return { 1, 1, 4 };

	case SIRRenderFormat::Rgb16Float:
	case SIRRenderFormat::Rgb16Unorm:
	case SIRRenderFormat::Rgb16Snorm:
	case SIRRenderFormat::Rgb16Uint:
	case SIRRenderFormat::Rgb16Sint:
		return { 1, 1, 6 };

	case SIRRenderFormat::Rg32Uint:
	case SIRRenderFormat::Rg32Sint:
	case SIRRenderFormat::Rg32Float:
	case SIRRenderFormat::Rgba16Unorm:
	case SIRRenderFormat::Rgba16Snorm:
	case SIRRenderFormat::Rgba16Uint:
	case SIRRenderFormat::Rgba16Sint:
	case SIRRenderFormat::Rgba16Float:
	case SIRRenderFormat::D32FloatS8Uint:
		return { 1, 1, 8 };

	case SIRRenderFormat::Rgb32Float:
	case SIRRenderFormat::Rgb32Uint:
	case SIRRenderFormat::Rgb32Sint:
		return { 1, 1, 12 };

	case SIRRenderFormat::Rgba32Uint:
	case SIRRenderFormat::Rgba32Sint:
	case SIRRenderFormat::Rgba32Float:
		return { 1, 1, 16 };

	case SIRRenderFormat::Bc1Unorm:
	case SIRRenderFormat::Bc1Srgb:
	case SIRRenderFormat::Bc1RgbUnorm:
	case SIRRenderFormat::Bc1RgbSrgb:
	case SIRRenderFormat::Bc1RgbaUnorm:
	case SIRRenderFormat::Bc1RgbaSrgb:
	case SIRRenderFormat::Bc4Unorm:
	case SIRRenderFormat::Bc4Snorm:
	case SIRRenderFormat::Etc2Rgb8Unorm:
	case SIRRenderFormat::Etc2Rgb8Srgb:
		return { 4, 4, 8 };

	case SIRRenderFormat::Bc2Unorm:
	case SIRRenderFormat::Bc2Srgb:
	case SIRRenderFormat::Bc3Unorm:
	case SIRRenderFormat::Bc3Srgb:
	case SIRRenderFormat::Bc5Unorm:
	case SIRRenderFormat::Bc5Snorm:
	case SIRRenderFormat::Bc6hUfloat:
	case SIRRenderFormat::Bc6hSfloat:
	case SIRRenderFormat::Bc7Unorm:
	case SIRRenderFormat::Bc7Srgb:
	case SIRRenderFormat::Etc2Rgba8Unorm:
	case SIRRenderFormat::Etc2Rgba8Srgb:
	case SIRRenderFormat::Astc4x4Unorm:
	case SIRRenderFormat::Astc4x4Srgb:
		return { 4, 4, 16 };

	case SIRRenderFormat::Astc8x8Unorm:
	case SIRRenderFormat::Astc8x8Srgb:
		return { 8, 8, 16 };

	case SIRRenderFormat::D16UnormS8Uint:
		// The abstract 24-bit combination has no guaranteed native byte packing.
		return {};
	case SIRRenderFormat::Unknown:
		return {};
	}
	return {};
}

[[nodiscard]] constexpr bool SIRRenderIsCompressedFormat( SIRRenderFormat eFormat ) noexcept
{
	return SIRRenderGetFormatBlockLayout( eFormat ).nWidth > 1;
}

[[nodiscard]] constexpr bool SIRRenderHasDepthAspect( SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
	case SIRRenderFormat::D16Unorm:
	case SIRRenderFormat::D24UnormS8Uint:
	case SIRRenderFormat::D32Float:
	case SIRRenderFormat::D32FloatS8Uint:
	case SIRRenderFormat::D15UnormS1Uint:
	case SIRRenderFormat::D24UnormX8:
	case SIRRenderFormat::D24UnormS4Uint:
	case SIRRenderFormat::D32Unorm:
	case SIRRenderFormat::D16UnormS8Uint:
	case SIRRenderFormat::D24Unorm:
		return true;
	default:
		return false;
	}
}

[[nodiscard]] constexpr bool SIRRenderHasStencilAspect( SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
	case SIRRenderFormat::D24UnormS8Uint:
	case SIRRenderFormat::D32FloatS8Uint:
	case SIRRenderFormat::D15UnormS1Uint:
	case SIRRenderFormat::D24UnormS4Uint:
	case SIRRenderFormat::D16UnormS8Uint:
	case SIRRenderFormat::S8Uint:
		return true;
	default:
		return false;
	}
}

[[nodiscard]] constexpr uint32_t SIRRenderGetFormatAspectMask( SIRRenderFormat eFormat ) noexcept
{
	if ( eFormat == SIRRenderFormat::Unknown ) {
		return 0;
	}
	if ( SIRRenderGetFormatBlockLayout( eFormat ).nBytes == 0 && eFormat != SIRRenderFormat::D16UnormS8Uint ) {
		return 0;
	}

	uint32_t nAspects = 0;
	if ( SIRRenderHasDepthAspect( eFormat ) ) {
		nAspects |= static_cast<uint32_t>( SIRRenderTextureAspect::Depth );
	}
	if ( SIRRenderHasStencilAspect( eFormat ) ) {
		nAspects |= static_cast<uint32_t>( SIRRenderTextureAspect::Stencil );
	}
	if ( nAspects == 0 ) {
		nAspects = static_cast<uint32_t>( SIRRenderTextureAspect::Color );
	}
	return nAspects;
}

#endif // __SIR_RENDER_FORMAT_UTILS_H__
