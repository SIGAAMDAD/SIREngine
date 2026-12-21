#include "SIRD3D11Utilities.h"
#include "Renderer/RHI/SIRRenderTypes.h"
#include <d3d11.h>

D3D11_BLEND_OP SIRD3D11Utilities::toBlendOp( SIRRenderBlendOp eBlendOp ) noexcept
{
	switch ( eBlendOp ) {
	case SIRRenderBlendOp::Subtract:
		return D3D11_BLEND_OP_SUBTRACT;
	case SIRRenderBlendOp::ReverseSubtract:
		return D3D11_BLEND_OP_REV_SUBTRACT;
	case SIRRenderBlendOp::Add:
		return D3D11_BLEND_OP_ADD;
	case SIRRenderBlendOp::Maximum:
		return D3D11_BLEND_OP_MAX;
	case SIRRenderBlendOp::Minimum:
		return D3D11_BLEND_OP_MIN;
	}
	return static_cast<D3D11_BLEND_OP>( -1 );
}

D3D11_BLEND SIRD3D11Utilities::toBlendFunction( SIRRenderBlendFactor eBlend ) noexcept
{
	switch ( eBlend ) {
	case SIRRenderBlendFactor::One:
		return D3D11_BLEND_ONE;
	case SIRRenderBlendFactor::Zero:
		return D3D11_BLEND_ZERO;
	case SIRRenderBlendFactor::SourceColor:
		return D3D11_BLEND_SRC_COLOR;
	case SIRRenderBlendFactor::OneMinusSourceColor:
		return D3D11_BLEND_INV_SRC_COLOR;
	case SIRRenderBlendFactor::DestinationColor:
		return D3D11_BLEND_DEST_COLOR;
	case SIRRenderBlendFactor::OneMinusDestinationColor:
		return D3D11_BLEND_INV_DEST_COLOR;
	case SIRRenderBlendFactor::SourceAlpha:
		return D3D11_BLEND_SRC_ALPHA;
	case SIRRenderBlendFactor::OneMinusSourceAlpha:
		return D3D11_BLEND_INV_SRC_ALPHA;
	case SIRRenderBlendFactor::DestinationAlpha:
		return D3D11_BLEND_DEST_ALPHA;
	case SIRRenderBlendFactor::OneMinusDestinationAlpha:
		return D3D11_BLEND_INV_DEST_ALPHA;
	case SIRRenderBlendFactor::ConstantColor:
		return D3D11_BLEND_BLEND_FACTOR;
	case SIRRenderBlendFactor::OneMinusConstantColor:
		return D3D11_BLEND_INV_BLEND_FACTOR;
	case SIRRenderBlendFactor::ConstantAlpha:
		return D3D11_BLEND_BLEND_FACTOR;
	case SIRRenderBlendFactor::OneMinusConstantAlpha:
		return D3D11_BLEND_INV_BLEND_FACTOR;
	case SIRRenderBlendFactor::SourceAlphaSaturate:
		return D3D11_BLEND_SRC_ALPHA_SAT;
	case SIRRenderBlendFactor::Source1Color:
		return D3D11_BLEND_SRC1_COLOR;
	case SIRRenderBlendFactor::OneMinusSource1Color:
		return D3D11_BLEND_INV_SRC1_COLOR;
	case SIRRenderBlendFactor::Source1Alpha:
		return D3D11_BLEND_SRC1_ALPHA;
	case SIRRenderBlendFactor::OneMinusSource1Alpha:
		return D3D11_BLEND_INV_SRC1_ALPHA;
	}
	return static_cast<D3D11_BLEND>( -1 );
}

D3D11_COMPARISON_FUNC SIRD3D11Utilities::toComparisonFunc( SIRRenderCompareOp eCompareOp ) noexcept
{
	switch ( eCompareOp ) {
	case SIRRenderCompareOp::Always:
		return D3D11_COMPARISON_ALWAYS;
	case SIRRenderCompareOp::Equal:
		return D3D11_COMPARISON_EQUAL;
	case SIRRenderCompareOp::GreaterOrEqual:
		return D3D11_COMPARISON_GREATER_EQUAL;
	case SIRRenderCompareOp::Greater:
		return D3D11_COMPARISON_GREATER;
	case SIRRenderCompareOp::LessOrEqual:
		return D3D11_COMPARISON_LESS_EQUAL;
	case SIRRenderCompareOp::Less:
		return D3D11_COMPARISON_LESS;
	case SIRRenderCompareOp::NotEqual:
		return D3D11_COMPARISON_NOT_EQUAL;
	case SIRRenderCompareOp::Never:
		return D3D11_COMPARISON_NEVER;
	}
	return static_cast<D3D11_COMPARISON_FUNC>( -1 );
}

DXGI_FORMAT SIRD3D11Utilities::toDXGIFormat( SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
	case SIRRenderFormat::Unknown:
		return DXGI_FORMAT_UNKNOWN;

	// 8-bit
	case SIRRenderFormat::R8Unorm:
		return DXGI_FORMAT_R8_UNORM;
	case SIRRenderFormat::R8Snorm:
		return DXGI_FORMAT_R8_SNORM;
	case SIRRenderFormat::R8Uint:
		return DXGI_FORMAT_R8_UINT;
	case SIRRenderFormat::R8Sint:
		return DXGI_FORMAT_R8_SINT;

	// 16-bit
	case SIRRenderFormat::Rg8Unorm:
		return DXGI_FORMAT_R8G8_UNORM;
	case SIRRenderFormat::Rg8Snorm:
		return DXGI_FORMAT_R8G8_SNORM;
	case SIRRenderFormat::Rg8Uint:
		return DXGI_FORMAT_R8G8_UINT;
	case SIRRenderFormat::Rg8Sint:
		return DXGI_FORMAT_R8G8_SINT;

	// 32-bit
	case SIRRenderFormat::Rgba8Unorm:
		return DXGI_FORMAT_R8G8B8A8_UNORM;
	case SIRRenderFormat::Rgba8Snorm:
		return DXGI_FORMAT_R8G8B8A8_SNORM;
	case SIRRenderFormat::Rgba8Uint:
		return DXGI_FORMAT_R8G8B8A8_UINT;
	case SIRRenderFormat::Rgba8Sint:
		return DXGI_FORMAT_R8G8B8A8_SINT;
	case SIRRenderFormat::Rgba8Srgb:
		return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	case SIRRenderFormat::Bgra8Unorm:
		return DXGI_FORMAT_B8G8R8A8_UNORM;
	case SIRRenderFormat::Bgra8Srgb:
		return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;

	// 16-bit per channel
	case SIRRenderFormat::R16Unorm:
		return DXGI_FORMAT_R16_UNORM;
	case SIRRenderFormat::R16Snorm:
		return DXGI_FORMAT_R16_SNORM;
	case SIRRenderFormat::R16Uint:
		return DXGI_FORMAT_R16_UINT;
	case SIRRenderFormat::R16Sint:
		return DXGI_FORMAT_R16_SINT;
	case SIRRenderFormat::R16Float:
		return DXGI_FORMAT_R16_FLOAT;

	case SIRRenderFormat::Rg16Unorm:
		return DXGI_FORMAT_R16G16_UNORM;
	case SIRRenderFormat::Rg16Snorm:
		return DXGI_FORMAT_R16G16_SNORM;
	case SIRRenderFormat::Rg16Uint:
		return DXGI_FORMAT_R16G16_UINT;
	case SIRRenderFormat::Rg16Sint:
		return DXGI_FORMAT_R16G16_SINT;
	case SIRRenderFormat::Rg16Float:
		return DXGI_FORMAT_R16G16_FLOAT;

	case SIRRenderFormat::Rgba16Unorm:
		return DXGI_FORMAT_R16G16B16A16_UNORM;
	case SIRRenderFormat::Rgba16Snorm:
		return DXGI_FORMAT_R16G16B16A16_SNORM;
	case SIRRenderFormat::Rgba16Uint:
		return DXGI_FORMAT_R16G16B16A16_UINT;
	case SIRRenderFormat::Rgba16Sint:
		return DXGI_FORMAT_R16G16B16A16_SINT;
	case SIRRenderFormat::Rgba16Float:
		return DXGI_FORMAT_R16G16B16A16_FLOAT;

	// 32-bit per channel
	case SIRRenderFormat::R32Uint:
		return DXGI_FORMAT_R32_UINT;
	case SIRRenderFormat::R32Sint:
		return DXGI_FORMAT_R32_SINT;
	case SIRRenderFormat::R32Float:
		return DXGI_FORMAT_R32_FLOAT;

	case SIRRenderFormat::Rg32Uint:
		return DXGI_FORMAT_R32G32_UINT;
	case SIRRenderFormat::Rg32Sint:
		return DXGI_FORMAT_R32G32_SINT;
	case SIRRenderFormat::Rg32Float:
		return DXGI_FORMAT_R32G32_FLOAT;

	case SIRRenderFormat::Rgb32Uint:
		return DXGI_FORMAT_R32G32B32_UINT;
	case SIRRenderFormat::Rgb32Sint:
		return DXGI_FORMAT_R32G32B32_SINT;
	case SIRRenderFormat::Rgb32Float:
		return DXGI_FORMAT_R32G32B32_FLOAT;

	case SIRRenderFormat::Rgba32Uint:
		return DXGI_FORMAT_R32G32B32A32_UINT;
	case SIRRenderFormat::Rgba32Sint:
		return DXGI_FORMAT_R32G32B32A32_SINT;
	case SIRRenderFormat::Rgba32Float:
		return DXGI_FORMAT_R32G32B32A32_FLOAT;

	// Packed formats
	case SIRRenderFormat::Rgb10a2Unorm:
		return DXGI_FORMAT_R10G10B10A2_UNORM;
	case SIRRenderFormat::Rgb10a2Uint:
		return DXGI_FORMAT_R10G10B10A2_UINT;
	case SIRRenderFormat::R11g11b10Float:
		return DXGI_FORMAT_R11G11B10_FLOAT;
	case SIRRenderFormat::Rgb9e5Ufloat:
		return DXGI_FORMAT_R9G9B9E5_SHAREDEXP;

	// 16-bit packed
	case SIRRenderFormat::Rgb565Unorm:
		return DXGI_FORMAT_B5G6R5_UNORM;
	case SIRRenderFormat::Rgba5551Unorm:
		return DXGI_FORMAT_B5G5R5A1_UNORM;
	case SIRRenderFormat::Rgba4444Unorm:
		return DXGI_FORMAT_B4G4R4A4_UNORM;

	// Depth-stencil
	case SIRRenderFormat::D16Unorm:
		return DXGI_FORMAT_D16_UNORM;
	case SIRRenderFormat::D24UnormS8Uint:
		return DXGI_FORMAT_D24_UNORM_S8_UINT;
	case SIRRenderFormat::D32Float:
		return DXGI_FORMAT_D32_FLOAT;
	case SIRRenderFormat::D32FloatS8Uint:
		return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
	case SIRRenderFormat::D15UnormS1Uint:
		return DXGI_FORMAT_D15S1_UNORM;
	case SIRRenderFormat::D24UnormX8:
		return DXGI_FORMAT_D24_UNORM_X8;
	case SIRRenderFormat::D24UnormS4Uint:
		return DXGI_FORMAT_D24_UNORM_S4_UINT;
	case SIRRenderFormat::D32Unorm:
		return DXGI_FORMAT_D32_FLOAT;
	case SIRRenderFormat::S8Uint:
		return DXGI_FORMAT_S8_UINT;

	// Compressed formats
	case SIRRenderFormat::Bc1Unorm:
		return DXGI_FORMAT_BC1_UNORM;
	case SIRRenderFormat::Bc1Srgb:
		return DXGI_FORMAT_BC1_UNORM_SRGB;
	case SIRRenderFormat::Bc2Unorm:
		return DXGI_FORMAT_BC2_UNORM;
	case SIRRenderFormat::Bc2Srgb:
		return DXGI_FORMAT_BC2_UNORM_SRGB;
	case SIRRenderFormat::Bc3Unorm:
		return DXGI_FORMAT_BC3_UNORM;
	case SIRRenderFormat::Bc3Srgb:
		return DXGI_FORMAT_BC3_UNORM_SRGB;
	case SIRRenderFormat::Bc4Unorm:
		return DXGI_FORMAT_BC4_UNORM;
	case SIRRenderFormat::Bc4Snorm:
		return DXGI_FORMAT_BC4_SNORM;
	case SIRRenderFormat::Bc5Unorm:
		return DXGI_FORMAT_BC5_UNORM;
	case SIRRenderFormat::Bc5Snorm:
		return DXGI_FORMAT_BC5_SNORM;
	case SIRRenderFormat::Bc6hUfloat:
		return DXGI_FORMAT_BC6H_UF16;
	case SIRRenderFormat::Bc6hSfloat:
		return DXGI_FORMAT_BC6H_SF16;
	case SIRRenderFormat::Bc7Unorm:
		return DXGI_FORMAT_BC7_UNORM;
	case SIRRenderFormat::Bc7Srgb:
		return DXGI_FORMAT_BC7_UNORM_SRGB;

	// ETC2/EAC (not natively supported in D3D11)
	case SIRRenderFormat::Etc2Rgb8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Etc2Rgb8Srgb:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Etc2Rgba8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Etc2Rgba8Srgb:
		return DXGI_FORMAT_UNKNOWN;

	// ASTC (not natively supported in D3D11)
	case SIRRenderFormat::Astc4x4Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Astc4x4Srgb:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Astc8x8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Astc8x8Srgb:
		return DXGI_FORMAT_UNKNOWN;

	// Additional formats
	case SIRRenderFormat::Rgb8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Bgr8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Bgrx8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Rgbx8Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::A8Unorm:
		return DXGI_FORMAT_A8_UNORM;
	case SIRRenderFormat::L8Unorm:
		return DXGI_FORMAT_R8_UNORM;
	case SIRRenderFormat::La8Unorm:
		return DXGI_FORMAT_R8G8_UNORM;
	case SIRRenderFormat::L16Unorm:
		return DXGI_FORMAT_R16_UNORM;
	case SIRRenderFormat::A1rgb5Unorm:
		return DXGI_FORMAT_B5G5R5A1_UNORM;
	case SIRRenderFormat::X1rgb5Unorm:
		return DXGI_FORMAT_B5G6R5_UNORM;
	case SIRRenderFormat::Argb4Unorm:
		return DXGI_FORMAT_B4G4R4A4_UNORM;
	case SIRRenderFormat::A2rgb10Unorm:
		return DXGI_FORMAT_R10G10B10A2_UNORM;
	case SIRRenderFormat::Rgb16Float:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Rgb16Unorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Rgb16Snorm:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Rgb16Uint:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Rgb16Sint:
		return DXGI_FORMAT_UNKNOWN;
	case SIRRenderFormat::Rgb32Uint:
		return DXGI_FORMAT_R32G32B32_UINT;
	case SIRRenderFormat::Rgb32Sint:
		return DXGI_FORMAT_R32G32B32_SINT;
	case SIRRenderFormat::Bc1RgbUnorm:
		return DXGI_FORMAT_BC1_UNORM;

	default:
		return DXGI_FORMAT_UNKNOWN;
	}
}

DXGI_FORMAT SIRD3D11Utilities::toDXGISRGBFormat( SIRRenderFormat eFormat ) noexcept
{
	DXGI_FORMAT format = toDXGIFormat( eFormat );

	switch ( format ) {
	case DXGI_FORMAT_R8G8B8A8_UNORM:
		return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	case DXGI_FORMAT_B8G8R8A8_UNORM:
		return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
	case DXGI_FORMAT_BC1_UNORM:
		return DXGI_FORMAT_BC1_UNORM_SRGB;
	case DXGI_FORMAT_BC2_UNORM:
		return DXGI_FORMAT_BC2_UNORM_SRGB;
	case DXGI_FORMAT_BC3_UNORM:
		return DXGI_FORMAT_BC3_UNORM_SRGB;
	case DXGI_FORMAT_BC7_UNORM:
		return DXGI_FORMAT_BC7_UNORM_SRGB;
	default:
		return format;
	}
}

SIRRenderFormat SIRD3D11Utilities::fromDXGIFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_UNKNOWN:
		return SIRRenderFormat::Unknown;

	case DXGI_FORMAT_R8_UNORM:
		return SIRRenderFormat::R8Unorm;
	case DXGI_FORMAT_R8_SNORM:
		return SIRRenderFormat::R8Snorm;
	case DXGI_FORMAT_R8_UINT:
		return SIRRenderFormat::R8Uint;
	case DXGI_FORMAT_R8_SINT:
		return SIRRenderFormat::R8Sint;

	case DXGI_FORMAT_R8G8_UNORM:
		return SIRRenderFormat::Rg8Unorm;
	case DXGI_FORMAT_R8G8_SNORM:
		return SIRRenderFormat::Rg8Snorm;
	case DXGI_FORMAT_R8G8_UINT:
		return SIRRenderFormat::Rg8Uint;
	case DXGI_FORMAT_R8G8_SINT:
		return SIRRenderFormat::Rg8Sint;

	case DXGI_FORMAT_R8G8B8A8_UNORM:
		return SIRRenderFormat::Rgba8Unorm;
	case DXGI_FORMAT_R8G8B8A8_SNORM:
		return SIRRenderFormat::Rgba8Snorm;
	case DXGI_FORMAT_R8G8B8A8_UINT:
		return SIRRenderFormat::Rgba8Uint;
	case DXGI_FORMAT_R8G8B8A8_SINT:
		return SIRRenderFormat::Rgba8Sint;
	case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
		return SIRRenderFormat::Rgba8Srgb;
	case DXGI_FORMAT_B8G8R8A8_UNORM:
		return SIRRenderFormat::Bgra8Unorm;
	case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
		return SIRRenderFormat::Bgra8Srgb;

	case DXGI_FORMAT_R16_UNORM:
		return SIRRenderFormat::R16Unorm;
	case DXGI_FORMAT_R16_SNORM:
		return SIRRenderFormat::R16Snorm;
	case DXGI_FORMAT_R16_UINT:
		return SIRRenderFormat::R16Uint;
	case DXGI_FORMAT_R16_SINT:
		return SIRRenderFormat::R16Sint;
	case DXGI_FORMAT_R16_FLOAT:
		return SIRRenderFormat::R16Float;

	case DXGI_FORMAT_R16G16_UNORM:
		return SIRRenderFormat::Rg16Unorm;
	case DXGI_FORMAT_R16G16_SNORM:
		return SIRRenderFormat::Rg16Snorm;
	case DXGI_FORMAT_R16G16_UINT:
		return SIRRenderFormat::Rg16Uint;
	case DXGI_FORMAT_R16G16_SINT:
		return SIRRenderFormat::Rg16Sint;
	case DXGI_FORMAT_R16G16_FLOAT:
		return SIRRenderFormat::Rg16Float;

	case DXGI_FORMAT_R16G16B16A16_UNORM:
		return SIRRenderFormat::Rgba16Unorm;
	case DXGI_FORMAT_R16G16B16A16_SNORM:
		return SIRRenderFormat::Rgba16Snorm;
	case DXGI_FORMAT_R16G16B16A16_UINT:
		return SIRRenderFormat::Rgba16Uint;
	case DXGI_FORMAT_R16G16B16A16_SINT:
		return SIRRenderFormat::Rgba16Sint;
	case DXGI_FORMAT_R16G16B16A16_FLOAT:
		return SIRRenderFormat::Rgba16Float;

	case DXGI_FORMAT_R32_UINT:
		return SIRRenderFormat::R32Uint;
	case DXGI_FORMAT_R32_SINT:
		return SIRRenderFormat::R32Sint;
	case DXGI_FORMAT_R32_FLOAT:
		return SIRRenderFormat::R32Float;

	case DXGI_FORMAT_R32G32_UINT:
		return SIRRenderFormat::Rg32Uint;
	case DXGI_FORMAT_R32G32_SINT:
		return SIRRenderFormat::Rg32Sint;
	case DXGI_FORMAT_R32G32_FLOAT:
		return SIRRenderFormat::Rg32Float;

	case DXGI_FORMAT_R32G32B32_UINT:
		return SIRRenderFormat::Rgb32Uint;
	case DXGI_FORMAT_R32G32B32_SINT:
		return SIRRenderFormat::Rgb32Sint;
	case DXGI_FORMAT_R32G32B32_FLOAT:
		return SIRRenderFormat::Rgb32Float;

	case DXGI_FORMAT_R32G32B32A32_UINT:
		return SIRRenderFormat::Rgba32Uint;
	case DXGI_FORMAT_R32G32B32A32_SINT:
		return SIRRenderFormat::Rgba32Sint;
	case DXGI_FORMAT_R32G32B32A32_FLOAT:
		return SIRRenderFormat::Rgba32Float;

	case DXGI_FORMAT_R10G10B10A2_UNORM:
		return SIRRenderFormat::Rgb10a2Unorm;
	case DXGI_FORMAT_R10G10B10A2_UINT:
		return SIRRenderFormat::Rgb10a2Uint;
	case DXGI_FORMAT_R11G11B10_FLOAT:
		return SIRRenderFormat::R11g11b10Float;
	case DXGI_FORMAT_R9G9B9E5_SHAREDEXP:
		return SIRRenderFormat::Rgb9e5Ufloat;

	case DXGI_FORMAT_B5G6R5_UNORM:
		return SIRRenderFormat::Rgb565Unorm;
	case DXGI_FORMAT_B5G5R5A1_UNORM:
		return SIRRenderFormat::Rgba5551Unorm;
	case DXGI_FORMAT_B4G4R4A4_UNORM:
		return SIRRenderFormat::Rgba4444Unorm;

	case DXGI_FORMAT_D16_UNORM:
		return SIRRenderFormat::D16Unorm;
	case DXGI_FORMAT_D24_UNORM_S8_UINT:
		return SIRRenderFormat::D24UnormS8Uint;
	case DXGI_FORMAT_D32_FLOAT:
		return SIRRenderFormat::D32Float;
	case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
		return SIRRenderFormat::D32FloatS8Uint;
	case DXGI_FORMAT_D15S1_UNORM:
		return SIRRenderFormat::D15UnormS1Uint;
	case DXGI_FORMAT_D24_UNORM_X8:
		return SIRRenderFormat::D24UnormX8;
	case DXGI_FORMAT_D24_UNORM_S4_UINT:
		return SIRRenderFormat::D24UnormS4Uint;
	case DXGI_FORMAT_S8_UINT:
		return SIRRenderFormat::S8Uint;

	case DXGI_FORMAT_BC1_UNORM:
		return SIRRenderFormat::Bc1Unorm;
	case DXGI_FORMAT_BC1_UNORM_SRGB:
		return SIRRenderFormat::Bc1Srgb;
	case DXGI_FORMAT_BC2_UNORM:
		return SIRRenderFormat::Bc2Unorm;
	case DXGI_FORMAT_BC2_UNORM_SRGB:
		return SIRRenderFormat::Bc2Srgb;
	case DXGI_FORMAT_BC3_UNORM:
		return SIRRenderFormat::Bc3Unorm;
	case DXGI_FORMAT_BC3_UNORM_SRGB:
		return SIRRenderFormat::Bc3Srgb;
	case DXGI_FORMAT_BC4_UNORM:
		return SIRRenderFormat::Bc4Unorm;
	case DXGI_FORMAT_BC4_SNORM:
		return SIRRenderFormat::Bc4Snorm;
	case DXGI_FORMAT_BC5_UNORM:
		return SIRRenderFormat::Bc5Unorm;
	case DXGI_FORMAT_BC5_SNORM:
		return SIRRenderFormat::Bc5Snorm;
	case DXGI_FORMAT_BC6H_UF16:
		return SIRRenderFormat::Bc6hUfloat;
	case DXGI_FORMAT_BC6H_SF16:
		return SIRRenderFormat::Bc6hSfloat;
	case DXGI_FORMAT_BC7_UNORM:
		return SIRRenderFormat::Bc7Unorm;
	case DXGI_FORMAT_BC7_UNORM_SRGB:
		return SIRRenderFormat::Bc7Srgb;

	case DXGI_FORMAT_A8_UNORM:
		return SIRRenderFormat::A8Unorm;

	default:
		return SIRRenderFormat::Unknown;
	}
}

bool SIRD3D11Utilities::isDepthStencilFormat( SIRRenderFormat eFormat ) noexcept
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
	case SIRRenderFormat::S8Uint:
		return true;
	default:
		return false;
	}
}

bool SIRD3D11Utilities::isCompressedFormat( SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
	case SIRRenderFormat::Bc1Unorm:
	case SIRRenderFormat::Bc1Srgb:
	case SIRRenderFormat::Bc2Unorm:
	case SIRRenderFormat::Bc2Srgb:
	case SIRRenderFormat::Bc3Unorm:
	case SIRRenderFormat::Bc3Srgb:
	case SIRRenderFormat::Bc4Unorm:
	case SIRRenderFormat::Bc4Snorm:
	case SIRRenderFormat::Bc5Unorm:
	case SIRRenderFormat::Bc5Snorm:
	case SIRRenderFormat::Bc6hUfloat:
	case SIRRenderFormat::Bc6hSfloat:
	case SIRRenderFormat::Bc7Unorm:
	case SIRRenderFormat::Bc7Srgb:
	case SIRRenderFormat::Etc2Rgb8Unorm:
	case SIRRenderFormat::Etc2Rgb8Srgb:
	case SIRRenderFormat::Etc2Rgba8Unorm:
	case SIRRenderFormat::Etc2Rgba8Srgb:
	case SIRRenderFormat::Astc4x4Unorm:
	case SIRRenderFormat::Astc4x4Srgb:
	case SIRRenderFormat::Astc8x8Unorm:
	case SIRRenderFormat::Astc8x8Srgb:
	case SIRRenderFormat::Bc1RgbUnorm:
		return true;
	default:
		return false;
	}
}

bool SIRD3D11Utilities::isTypelessFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_R32G32B32A32_TYPELESS:
	case DXGI_FORMAT_R32G32B32_TYPELESS:
	case DXGI_FORMAT_R32G32_TYPELESS:
	case DXGI_FORMAT_R32_TYPELESS:
	case DXGI_FORMAT_R16G16B16A16_TYPELESS:
	case DXGI_FORMAT_R16G16_TYPELESS:
	case DXGI_FORMAT_R16_TYPELESS:
	case DXGI_FORMAT_R8G8B8A8_TYPELESS:
	case DXGI_FORMAT_R8G8_TYPELESS:
	case DXGI_FORMAT_R8_TYPELESS:
	case DXGI_FORMAT_BC1_TYPELESS:
	case DXGI_FORMAT_BC2_TYPELESS:
	case DXGI_FORMAT_BC3_TYPELESS:
	case DXGI_FORMAT_BC4_TYPELESS:
	case DXGI_FORMAT_BC5_TYPELESS:
	case DXGI_FORMAT_BC6H_TYPELESS:
	case DXGI_FORMAT_BC7_TYPELESS:
	case DXGI_FORMAT_R10G10B10A2_TYPELESS:
	case DXGI_FORMAT_R11G11B10_TYPELESS:
	case DXGI_FORMAT_B8G8R8A8_TYPELESS:
	case DXGI_FORMAT_B8G8R8X8_TYPELESS:
	case DXGI_FORMAT_B5G6R5_TYPELESS:
	case DXGI_FORMAT_B5G5R5A1_TYPELESS:
		return true;
	default:
		return false;
	}
}

DXGI_FORMAT SIRD3D11Utilities::getTypelessFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_R32G32B32A32_FLOAT:
	case DXGI_FORMAT_R32G32B32A32_UINT:
	case DXGI_FORMAT_R32G32B32A32_SINT:
		return DXGI_FORMAT_R32G32B32A32_TYPELESS;

	case DXGI_FORMAT_R32G32B32_FLOAT:
	case DXGI_FORMAT_R32G32B32_UINT:
	case DXGI_FORMAT_R32G32B32_SINT:
		return DXGI_FORMAT_R32G32B32_TYPELESS;

	case DXGI_FORMAT_R32G32_FLOAT:
	case DXGI_FORMAT_R32G32_UINT:
	case DXGI_FORMAT_R32G32_SINT:
		return DXGI_FORMAT_R32G32_TYPELESS;

	case DXGI_FORMAT_R32_FLOAT:
	case DXGI_FORMAT_R32_UINT:
	case DXGI_FORMAT_R32_SINT:
		return DXGI_FORMAT_R32_TYPELESS;

	case DXGI_FORMAT_R16G16B16A16_FLOAT:
	case DXGI_FORMAT_R16G16B16A16_UNORM:
	case DXGI_FORMAT_R16G16B16A16_UINT:
	case DXGI_FORMAT_R16G16B16A16_SNORM:
	case DXGI_FORMAT_R16G16B16A16_SINT:
		return DXGI_FORMAT_R16G16B16A16_TYPELESS;

	case DXGI_FORMAT_R16G16_FLOAT:
	case DXGI_FORMAT_R16G16_UNORM:
	case DXGI_FORMAT_R16G16_UINT:
	case DXGI_FORMAT_R16G16_SNORM:
	case DXGI_FORMAT_R16G16_SINT:
		return DXGI_FORMAT_R16G16_TYPELESS;

	case DXGI_FORMAT_R16_FLOAT:
	case DXGI_FORMAT_R16_UNORM:
	case DXGI_FORMAT_R16_UINT:
	case DXGI_FORMAT_R16_SNORM:
	case DXGI_FORMAT_R16_SINT:
		return DXGI_FORMAT_R16_TYPELESS;

	case DXGI_FORMAT_R8G8B8A8_UNORM:
	case DXGI_FORMAT_R8G8B8A8_UINT:
	case DXGI_FORMAT_R8G8B8A8_SNORM:
	case DXGI_FORMAT_R8G8B8A8_SINT:
	case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
		return DXGI_FORMAT_R8G8B8A8_TYPELESS;

	case DXGI_FORMAT_R8G8_UNORM:
	case DXGI_FORMAT_R8G8_UINT:
	case DXGI_FORMAT_R8G8_SNORM:
	case DXGI_FORMAT_R8G8_SINT:
		return DXGI_FORMAT_R8G8_TYPELESS;

	case DXGI_FORMAT_R8_UNORM:
	case DXGI_FORMAT_R8_UINT:
	case DXGI_FORMAT_R8_SNORM:
	case DXGI_FORMAT_R8_SINT:
		return DXGI_FORMAT_R8_TYPELESS;

	case DXGI_FORMAT_BC1_UNORM:
	case DXGI_FORMAT_BC1_UNORM_SRGB:
		return DXGI_FORMAT_BC1_TYPELESS;

	case DXGI_FORMAT_BC2_UNORM:
	case DXGI_FORMAT_BC2_UNORM_SRGB:
		return DXGI_FORMAT_BC2_TYPELESS;

	case DXGI_FORMAT_BC3_UNORM:
	case DXGI_FORMAT_BC3_UNORM_SRGB:
		return DXGI_FORMAT_BC3_TYPELESS;

	case DXGI_FORMAT_BC4_UNORM:
	case DXGI_FORMAT_BC4_SNORM:
		return DXGI_FORMAT_BC4_TYPELESS;

	case DXGI_FORMAT_BC5_UNORM:
	case DXGI_FORMAT_BC5_SNORM:
		return DXGI_FORMAT_BC5_TYPELESS;

	case DXGI_FORMAT_BC6H_UF16:
	case DXGI_FORMAT_BC6H_SF16:
		return DXGI_FORMAT_BC6H_TYPELESS;

	case DXGI_FORMAT_BC7_UNORM:
	case DXGI_FORMAT_BC7_UNORM_SRGB:
		return DXGI_FORMAT_BC7_TYPELESS;

	case DXGI_FORMAT_R10G10B10A2_UNORM:
	case DXGI_FORMAT_R10G10B10A2_UINT:
		return DXGI_FORMAT_R10G10B10A2_TYPELESS;

	case DXGI_FORMAT_R11G11B10_FLOAT:
		return DXGI_FORMAT_R11G11B10_TYPELESS;

	case DXGI_FORMAT_B8G8R8A8_UNORM:
	case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
		return DXGI_FORMAT_B8G8R8A8_TYPELESS;

	case DXGI_FORMAT_B8G8R8X8_UNORM:
	case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
		return DXGI_FORMAT_B8G8R8X8_TYPELESS;

	case DXGI_FORMAT_B5G6R5_UNORM:
		return DXGI_FORMAT_B5G6R5_TYPELESS;

	case DXGI_FORMAT_B5G5R5A1_UNORM:
		return DXGI_FORMAT_B5G5R5A1_TYPELESS;

	default:
		return format;
	}
}

DXGI_FORMAT SIRD3D11Utilities::getSRVFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_R32G32B32A32_TYPELESS:
		return DXGI_FORMAT_R32G32B32A32_FLOAT;
	case DXGI_FORMAT_R32G32B32_TYPELESS:
		return DXGI_FORMAT_R32G32B32_FLOAT;
	case DXGI_FORMAT_R32G32_TYPELESS:
		return DXGI_FORMAT_R32G32_FLOAT;
	case DXGI_FORMAT_R32_TYPELESS:
		return DXGI_FORMAT_R32_FLOAT;
	case DXGI_FORMAT_R16G16B16A16_TYPELESS:
		return DXGI_FORMAT_R16G16B16A16_FLOAT;
	case DXGI_FORMAT_R16G16_TYPELESS:
		return DXGI_FORMAT_R16G16_FLOAT;
	case DXGI_FORMAT_R16_TYPELESS:
		return DXGI_FORMAT_R16_FLOAT;
	case DXGI_FORMAT_R8G8B8A8_TYPELESS:
		return DXGI_FORMAT_R8G8B8A8_UNORM;
	case DXGI_FORMAT_R8G8_TYPELESS:
		return DXGI_FORMAT_R8G8_UNORM;
	case DXGI_FORMAT_R8_TYPELESS:
		return DXGI_FORMAT_R8_UNORM;
	case DXGI_FORMAT_BC1_TYPELESS:
		return DXGI_FORMAT_BC1_UNORM;
	case DXGI_FORMAT_BC2_TYPELESS:
		return DXGI_FORMAT_BC2_UNORM;
	case DXGI_FORMAT_BC3_TYPELESS:
		return DXGI_FORMAT_BC3_UNORM;
	case DXGI_FORMAT_BC4_TYPELESS:
		return DXGI_FORMAT_BC4_UNORM;
	case DXGI_FORMAT_BC5_TYPELESS:
		return DXGI_FORMAT_BC5_UNORM;
	case DXGI_FORMAT_BC6H_TYPELESS:
		return DXGI_FORMAT_BC6H_UF16;
	case DXGI_FORMAT_BC7_TYPELESS:
		return DXGI_FORMAT_BC7_UNORM;
	case DXGI_FORMAT_R10G10B10A2_TYPELESS:
		return DXGI_FORMAT_R10G10B10A2_UNORM;
	case DXGI_FORMAT_R11G11B10_TYPELESS:
		return DXGI_FORMAT_R11G11B10_FLOAT;
	case DXGI_FORMAT_B8G8R8A8_TYPELESS:
		return DXGI_FORMAT_B8G8R8A8_UNORM;
	case DXGI_FORMAT_B8G8R8X8_TYPELESS:
		return DXGI_FORMAT_B8G8R8X8_UNORM;
	case DXGI_FORMAT_B5G6R5_TYPELESS:
		return DXGI_FORMAT_B5G6R5_UNORM;
	case DXGI_FORMAT_B5G5R5A1_TYPELESS:
		return DXGI_FORMAT_B5G5R5A1_UNORM;
	default:
		return format;
	}
}

DXGI_FORMAT SIRD3D11Utilities::getRTVFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_R32G32B32A32_TYPELESS:
		return DXGI_FORMAT_R32G32B32A32_FLOAT;
	case DXGI_FORMAT_R32G32B32_TYPELESS:
		return DXGI_FORMAT_R32G32B32_FLOAT;
	case DXGI_FORMAT_R32G32_TYPELESS:
		return DXGI_FORMAT_R32G32_FLOAT;
	case DXGI_FORMAT_R32_TYPELESS:
		return DXGI_FORMAT_R32_FLOAT;
	case DXGI_FORMAT_R16G16B16A16_TYPELESS:
		return DXGI_FORMAT_R16G16B16A16_FLOAT;
	case DXGI_FORMAT_R16G16_TYPELESS:
		return DXGI_FORMAT_R16G16_FLOAT;
	case DXGI_FORMAT_R16_TYPELESS:
		return DXGI_FORMAT_R16_FLOAT;
	case DXGI_FORMAT_R8G8B8A8_TYPELESS:
		return DXGI_FORMAT_R8G8B8A8_UNORM;
	case DXGI_FORMAT_R8G8_TYPELESS:
		return DXGI_FORMAT_R8G8_UNORM;
	case DXGI_FORMAT_R8_TYPELESS:
		return DXGI_FORMAT_R8_UNORM;
	case DXGI_FORMAT_B8G8R8A8_TYPELESS:
		return DXGI_FORMAT_B8G8R8A8_UNORM;
	case DXGI_FORMAT_B8G8R8X8_TYPELESS:
		return DXGI_FORMAT_B8G8R8X8_UNORM;
	case DXGI_FORMAT_B5G6R5_TYPELESS:
		return DXGI_FORMAT_B5G6R5_UNORM;
	case DXGI_FORMAT_B5G5R5A1_TYPELESS:
		return DXGI_FORMAT_B5G5R5A1_UNORM;
	default:
		return format;
	}
}

DXGI_FORMAT SIRD3D11Utilities::getDSVFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_R32_TYPELESS:
		return DXGI_FORMAT_D32_FLOAT;
	case DXGI_FORMAT_R24G8_TYPELESS:
		return DXGI_FORMAT_D24_UNORM_S8_UINT;
	case DXGI_FORMAT_R32G8X24_TYPELESS:
		return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
	case DXGI_FORMAT_R16_TYPELESS:
		return DXGI_FORMAT_D16_UNORM;
	default:
		return format;
	}
}

DXGI_FORMAT SIRD3D11Utilities::getUAVFormat( DXGI_FORMAT format ) noexcept
{
	switch ( format ) {
	case DXGI_FORMAT_R32G32B32A32_TYPELESS:
		return DXGI_FORMAT_R32G32B32A32_UINT;
	case DXGI_FORMAT_R32G32B32_TYPELESS:
		return DXGI_FORMAT_R32G32B32_UINT;
	case DXGI_FORMAT_R32G32_TYPELESS:
		return DXGI_FORMAT_R32G32_UINT;
	case DXGI_FORMAT_R32_TYPELESS:
		return DXGI_FORMAT_R32_UINT;
	case DXGI_FORMAT_R16G16B16A16_TYPELESS:
		return DXGI_FORMAT_R16G16B16A16_UINT;
	case DXGI_FORMAT_R16G16_TYPELESS:
		return DXGI_FORMAT_R16G16_UINT;
	case DXGI_FORMAT_R16_TYPELESS:
		return DXGI_FORMAT_R16_UINT;
	case DXGI_FORMAT_R8G8B8A8_TYPELESS:
		return DXGI_FORMAT_R8G8B8A8_UINT;
	case DXGI_FORMAT_R8G8_TYPELESS:
		return DXGI_FORMAT_R8G8_UINT;
	case DXGI_FORMAT_R8_TYPELESS:
		return DXGI_FORMAT_R8_UINT;
	default:
		return format;
	}
}