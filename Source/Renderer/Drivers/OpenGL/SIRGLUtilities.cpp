#include "SIRGLUtilities.h"
#include "Renderer/RHI/SIRRenderTypes.h"
#include <gl/glcorearb.h>
#include <gl/glext.h>

GLbitfield SIRGLUtilities::toGLBufferMask( const SIRRenderBufferMask eMask ) noexcept
{
	GLbitfield eBufferFlags = 0;

	if ( ( eMask & SIRRenderBufferMask::Color ) != SIRRenderBufferMask::None ) {
		eBufferFlags |= GL_COLOR_BUFFER_BIT;
	}
	if ( ( eMask & SIRRenderBufferMask::Depth ) != SIRRenderBufferMask::None ) {
		eBufferFlags |= GL_DEPTH_BUFFER_BIT;
	}
	if ( ( eMask & SIRRenderBufferMask::Stencil ) != SIRRenderBufferMask::None ) {
		eBufferFlags |= GL_STENCIL_BUFFER_BIT;
	}

	return eBufferFlags;
}

GLenum SIRGLUtilities::toGLStencilOp( const SIRRenderStencilOp eStencilOp ) noexcept
{
	switch ( eStencilOp ) {
		case SIRRenderStencilOp::DecrementClamp:
			return GL_DECR;
		case SIRRenderStencilOp::DecrementWrap:
			return GL_DECR_WRAP;
		case SIRRenderStencilOp::IncrementClamp:
			return GL_INCR;
		case SIRRenderStencilOp::IncrementWrap:
			return GL_INCR_WRAP;
		case SIRRenderStencilOp::Invert:
			return GL_INVERT;
		case SIRRenderStencilOp::Keep:
			return GL_KEEP;
		case SIRRenderStencilOp::Replace:
			return GL_REPLACE;
		case SIRRenderStencilOp::Zero:
			return GL_ZERO;
		default:
			break;
	}
	return static_cast<GLenum>( -1 );
}

GLenum SIRGLUtilities::toGLCompareFunc( const SIRRenderCompareOp eCompareOp ) noexcept
{
	switch ( eCompareOp ) {
		case SIRRenderCompareOp::Always:
			return GL_ALWAYS;
		case SIRRenderCompareOp::Equal:
			return GL_EQUAL;
		case SIRRenderCompareOp::Greater:
			return GL_GREATER;
		case SIRRenderCompareOp::GreaterOrEqual:
			return GL_GEQUAL;
		case SIRRenderCompareOp::Less:
			return GL_LESS;
		case SIRRenderCompareOp::LessOrEqual:
			return GL_LEQUAL;
		case SIRRenderCompareOp::Never:
			return GL_NEVER;
		case SIRRenderCompareOp::NotEqual:
			return GL_NOTEQUAL;
	}
	return GL_INVALID_ENUM;
}

GLenum SIRGLUtilities::toGLWrap( const SIRRenderAddressMode eAddressMode ) noexcept
{
	switch ( eAddressMode ) {
		case SIRRenderAddressMode::ClampToBorder:
			return GL_CLAMP_TO_BORDER;
		case SIRRenderAddressMode::ClampToEdge:
			return GL_CLAMP_TO_EDGE;
		case SIRRenderAddressMode::MirrorClampToEdge:
			return GL_MIRROR_CLAMP_TO_EDGE;
		case SIRRenderAddressMode::MirroredRepeat:
			return GL_MIRRORED_REPEAT;
		case SIRRenderAddressMode::Repeat:
			return GL_REPEAT;
	}
	return GL_INVALID_ENUM;
}

GLenum SIRGLUtilities::toGLFilter( const SIRRenderFilter eFilter, const SIRRenderMipFilter eMipFilter ) noexcept
{
	if ( eFilter == SIRRenderFilter::Linear ) {
		if ( eMipFilter == SIRRenderMipFilter::Linear ) {
			return GL_LINEAR_MIPMAP_LINEAR;
		}
		if ( eMipFilter == SIRRenderMipFilter::Nearest ) {
			return GL_LINEAR_MIPMAP_NEAREST;
		}
		return GL_LINEAR;
	}
	if ( eFilter == SIRRenderFilter::Nearest ) {
		if ( eMipFilter == SIRRenderMipFilter::Linear ) {
			return GL_NEAREST_MIPMAP_LINEAR;
		}
		if ( eMipFilter == SIRRenderMipFilter::Nearest ) {
			return GL_NEAREST_MIPMAP_NEAREST;
		}
		return GL_NEAREST;
	}
	return GL_INVALID_ENUM;
}

GLenum SIRGLUtilities::toGLFilter( const SIRRenderFilter eFilter ) noexcept
{
	switch ( eFilter ) {
		case SIRRenderFilter::Linear:
			return GL_LINEAR;
		case SIRRenderFilter::Nearest:
			return GL_NEAREST;
		default:
			break;
	}
	return static_cast<GLenum>( -1 );
}

GLenum SIRGLUtilities::toGLFilter( const SIRRenderTextureFilter eFilter ) noexcept
{
	if ( eFilter.getRenderFilter() == SIRRenderFilter::Linear ) {
		if ( eFilter.getMipFilter() == SIRRenderMipFilter::Linear ) {
			return GL_LINEAR_MIPMAP_LINEAR;
		}
		if ( eFilter.getMipFilter() == SIRRenderMipFilter::Nearest ) {
			return GL_LINEAR_MIPMAP_NEAREST;
		}
		return GL_LINEAR;
	}
	if ( eFilter.getRenderFilter() == SIRRenderFilter::Nearest ) {
		if ( eFilter.getMipFilter() == SIRRenderMipFilter::Linear ) {
			return GL_NEAREST_MIPMAP_LINEAR;
		}
		if ( eFilter.getMipFilter() == SIRRenderMipFilter::Nearest ) {
			return GL_NEAREST_MIPMAP_NEAREST;
		}
		return GL_NEAREST;
	}
	return GL_INVALID_ENUM;
}

GLenum SIRGLUtilities::toGLFormat( const SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
		case SIRRenderFormat::Unknown:
		case SIRRenderFormat::Bgra8Srgb:
		case SIRRenderFormat::Bgr8Unorm:
		case SIRRenderFormat::Bgrx8Unorm:
		case SIRRenderFormat::Rgbx8Unorm:
		case SIRRenderFormat::X1rgb5Unorm:
		case SIRRenderFormat::D15UnormS1Uint:
		case SIRRenderFormat::D24UnormS4Uint:
		case SIRRenderFormat::A8rgb332Unorm:
		case SIRRenderFormat::A4l4Unorm:
		case SIRRenderFormat::P8Uint:
		case SIRRenderFormat::A8p8Uint:
		case SIRRenderFormat::D16UnormS8Uint:
			return GL_INVALID_ENUM;

		case SIRRenderFormat::R8Unorm:
		case SIRRenderFormat::A8Unorm:
		case SIRRenderFormat::L8Unorm:
			return GL_R8;
		case SIRRenderFormat::R8Snorm:
			return GL_R8_SNORM;
		case SIRRenderFormat::R8Uint:
			return GL_R8UI;
		case SIRRenderFormat::R8Sint:
			return GL_R8I;

		case SIRRenderFormat::Rg8Unorm:
		case SIRRenderFormat::La8Unorm:
			return GL_RG8;
		case SIRRenderFormat::Rg8Snorm:
			return GL_RG8_SNORM;
		case SIRRenderFormat::Rg8Uint:
			return GL_RG8UI;
		case SIRRenderFormat::Rg8Sint:
			return GL_RG8I;

		case SIRRenderFormat::Rgba8Unorm:
			return GL_RGBA8;
		case SIRRenderFormat::Rgba8Snorm:
			return GL_RGBA8_SNORM;
		case SIRRenderFormat::Rgba8Uint:
			return GL_RGBA8UI;
		case SIRRenderFormat::Rgba8Sint:
			return GL_RGBA8I;
		case SIRRenderFormat::Rgba8Srgb:
			return GL_SRGB8_ALPHA8;

		case SIRRenderFormat::Bgra8Unorm:
			return GL_BGRA8_EXT;

		case SIRRenderFormat::R16Unorm:
		case SIRRenderFormat::L16Unorm:
			return GL_R16;
		case SIRRenderFormat::R16Snorm:
			return GL_R16_SNORM;
		case SIRRenderFormat::R16Uint:
			return GL_R16UI;
		case SIRRenderFormat::R16Sint:
			return GL_R16I;
		case SIRRenderFormat::R16Float:
			return GL_R16F;

		case SIRRenderFormat::Rg16Unorm:
			return GL_RG16;
		case SIRRenderFormat::Rg16Snorm:
			return GL_RG16_SNORM;
		case SIRRenderFormat::Rg16Uint:
			return GL_RG16UI;
		case SIRRenderFormat::Rg16Sint:
			return GL_RG16I;
		case SIRRenderFormat::Rg16Float:
			return GL_RG16F;

		case SIRRenderFormat::Rgba16Unorm:
			return GL_RGBA16;
		case SIRRenderFormat::Rgba16Snorm:
			return GL_RGBA16_SNORM;
		case SIRRenderFormat::Rgba16Uint:
			return GL_RGBA16UI;
		case SIRRenderFormat::Rgba16Sint:
			return GL_RGBA16I;
		case SIRRenderFormat::Rgba16Float:
			return GL_RGBA16F;

		case SIRRenderFormat::R32Uint:
			return GL_R32UI;
		case SIRRenderFormat::R32Sint:
			return GL_R32I;
		case SIRRenderFormat::R32Float:
			return GL_R32F;

		case SIRRenderFormat::Rg32Uint:
			return GL_RG32UI;
		case SIRRenderFormat::Rg32Sint:
			return GL_RG32I;
		case SIRRenderFormat::Rg32Float:
			return GL_RG32F;

		case SIRRenderFormat::Rgb32Float:
			return GL_RGB32F;

		case SIRRenderFormat::Rgba32Uint:
			return GL_RGBA32UI;
		case SIRRenderFormat::Rgba32Sint:
			return GL_RGBA32I;
		case SIRRenderFormat::Rgba32Float:
			return GL_RGBA32F;

		case SIRRenderFormat::Rgb10a2Unorm:
		case SIRRenderFormat::A2rgb10Unorm:
			return GL_RGB10_A2;
		case SIRRenderFormat::Rgb10a2Uint:
			return GL_RGB10_A2UI;

		case SIRRenderFormat::R11g11b10Float:
			return GL_R11F_G11F_B10F;

		case SIRRenderFormat::Rgb9e5Ufloat:
			return GL_RGB9_E5;

		case SIRRenderFormat::Rgb565Unorm:
			return GL_RGB565;

		case SIRRenderFormat::Rgba5551Unorm:
		case SIRRenderFormat::A1rgb5Unorm:
			return GL_RGBA5_A1;
		case SIRRenderFormat::Rgba4444Unorm:
		case SIRRenderFormat::Argb4Unorm:
			return GL_RGBA4;

		case SIRRenderFormat::D16Unorm:
			return GL_DEPTH_COMPONENT16;
		case SIRRenderFormat::D24UnormS8Uint:
			return GL_DEPTH24_STENCIL8;
		case SIRRenderFormat::D32Float:
		case SIRRenderFormat::D32Unorm:
			return GL_DEPTH_COMPONENT32F;
		case SIRRenderFormat::D32FloatS8Uint:
			return GL_DEPTH32F_STENCIL8;

		case SIRRenderFormat::Bc1Unorm:
			return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
		case SIRRenderFormat::Bc1Srgb:
			return GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT;
		case SIRRenderFormat::Bc2Unorm:
			return GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
		case SIRRenderFormat::Bc2Srgb:
			return GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT3_EXT;
		case SIRRenderFormat::Bc3Unorm:
			return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
		case SIRRenderFormat::Bc3Srgb:
			return GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT5_EXT;
		case SIRRenderFormat::Bc4Unorm:
			return GL_COMPRESSED_RED_RGTC1;
		case SIRRenderFormat::Bc4Snorm:
			return GL_COMPRESSED_SIGNED_RED_RGTC1;
		case SIRRenderFormat::Bc5Unorm:
			return GL_COMPRESSED_RG_RGTC2;
		case SIRRenderFormat::Bc5Snorm:
			return GL_COMPRESSED_SIGNED_RG_RGTC2;
		case SIRRenderFormat::Bc6hUfloat:
			return GL_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT_ARB;
		case SIRRenderFormat::Bc6hSfloat:
			return GL_COMPRESSED_RGB_BPTC_SIGNED_FLOAT_ARB;
		case SIRRenderFormat::Bc7Unorm:
			return GL_COMPRESSED_RGBA_BPTC_UNORM_ARB;
		case SIRRenderFormat::Bc7Srgb:
			return GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM_ARB;

		case SIRRenderFormat::Etc2Rgb8Unorm:
			return GL_COMPRESSED_RGB8_ETC2;
		case SIRRenderFormat::Etc2Rgb8Srgb:
			return GL_COMPRESSED_SRGB8_ETC2;
		case SIRRenderFormat::Etc2Rgba8Unorm:
			return GL_COMPRESSED_RGBA8_ETC2_EAC;
		case SIRRenderFormat::Etc2Rgba8Srgb:
			return GL_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC;

		case SIRRenderFormat::Astc4x4Unorm:
			return GL_COMPRESSED_RGBA_ASTC_4x4_KHR;
		case SIRRenderFormat::Astc4x4Srgb:
			return GL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR;
		case SIRRenderFormat::Astc8x8Unorm:
			return GL_COMPRESSED_RGBA_ASTC_8x8_KHR;
		case SIRRenderFormat::Astc8x8Srgb:
			return GL_COMPRESSED_SRGB8_ALPHA8_ASTC_8x8_KHR;

		case SIRRenderFormat::Rgb8Unorm:
			return GL_RGB8;

		case SIRRenderFormat::D24UnormX8:
		case SIRRenderFormat::D24Unorm:
			return GL_DEPTH_COMPONENT24;
		case SIRRenderFormat::S8Uint:
			return GL_STENCIL_INDEX8;

		case SIRRenderFormat::Rgb16Float:
			return GL_RGB16F;
		case SIRRenderFormat::Rgb16Unorm:
			return GL_RGB16;
		case SIRRenderFormat::Rgb16Snorm:
			return GL_RGB16_SNORM;
		case SIRRenderFormat::Rgb16Uint:
			return GL_RGB16UI;
		case SIRRenderFormat::Rgb16Sint:
			return GL_RGB16I;

		case SIRRenderFormat::Rgb32Uint:
			return GL_RGB32UI;
		case SIRRenderFormat::Rgb32Sint:
			return GL_RGB32I;

		case SIRRenderFormat::Bc1RgbUnorm:
			return GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
		case SIRRenderFormat::Bc1RgbSrgb:
			return GL_COMPRESSED_SRGB_S3TC_DXT1_EXT;

		case SIRRenderFormat::Rgb332Unorm:
			return GL_R3_G3_B2;

		default:
			return GL_INVALID_ENUM;
	}
}
