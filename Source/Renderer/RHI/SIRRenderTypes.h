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

#ifndef __SIR_RENDER_TYPES_H__
#define __SIR_RENDER_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Math/Vectors/SIRVec2.h>
#include <Core/Math/Vectors/SIRVec3.h>
#include <Core/Math/Vectors/SIRVec4.h>
#include <Core/Math/Vectors/SIRIntegerVectors.h>
#include <Core/Math/Matrices/SIRMatrix2x2.h>
#include <Core/Math/Matrices/SIRMatrix3x3.h>
#include <Core/Math/Matrices/SIRMatrix4x4.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Resources/SIRResourceTypes.h>
#include <Resources/SIRResourceReadPtr.h>

/**
 * Shared vocabulary only. Each tier qualifies its actual supported values.
 * Backend identifies the API family; version identifies the actual GL or D3D level.
 */
enum class SIRRenderResult : uint8_t
{
	Success,
	InvalidArgument,
	InvalidResource,
	Unsupported,
	OutOfMemory,
	CapacityExceeded,
	Busy,
	Timeout,
	NotReady,
	CompileFailed,
	ResourceHazard,
	IncompatibleFormat,
	SurfaceChanged,
	SurfaceUnavailable,
	DeviceLost,
	DriverError,
	InvalidState,
	SurfaceLost
};

enum class SIRRenderFormat : uint16_t
{
	Unknown,
	R8Unorm,
	R8Snorm,
	R8Uint,
	R8Sint,
	Rg8Unorm,
	Rg8Snorm,
	Rg8Uint,
	Rg8Sint,
	Rgba8Unorm,
	Rgba8Snorm,
	Rgba8Uint,
	Rgba8Sint,
	Rgba8Srgb,
	Bgra8Unorm,
	Bgra8Srgb,
	R16Unorm,
	R16Snorm,
	R16Uint,
	R16Sint,
	R16Float,
	Rg16Unorm,
	Rg16Snorm,
	Rg16Uint,
	Rg16Sint,
	Rg16Float,
	Rgba16Unorm,
	Rgba16Snorm,
	Rgba16Uint,
	Rgba16Sint,
	Rgba16Float,
	R32Uint,
	R32Sint,
	R32Float,
	Rg32Uint,
	Rg32Sint,
	Rg32Float,
	Rgb32Float,
	Rgba32Uint,
	Rgba32Sint,
	Rgba32Float,
	Rgb10a2Unorm,
	Rgb10a2Uint,
	R11g11b10Float,
	Rgb9e5Ufloat,
	Rgb565Unorm,
	Rgba5551Unorm,
	Rgba4444Unorm,
	D16Unorm,
	D24UnormS8Uint,
	D32Float,
	D32FloatS8Uint,
	Bc1Unorm,
	Bc1Srgb,
	Bc2Unorm,
	Bc2Srgb,
	Bc3Unorm,
	Bc3Srgb,
	Bc4Unorm,
	Bc4Snorm,
	Bc5Unorm,
	Bc5Snorm,
	Bc6hUfloat,
	Bc6hSfloat,
	Bc7Unorm,
	Bc7Srgb,
	Etc2Rgb8Unorm,
	Etc2Rgb8Srgb,
	Etc2Rgba8Unorm,
	Etc2Rgba8Srgb,
	Astc4x4Unorm,
	Astc4x4Srgb,
	Astc8x8Unorm,
	Astc8x8Srgb,
	Rgb8Unorm,
	Bgr8Unorm,
	Bgrx8Unorm,
	Rgbx8Unorm,
	A8Unorm,
	L8Unorm,
	La8Unorm,
	L16Unorm,
	A1rgb5Unorm,
	X1rgb5Unorm,
	Argb4Unorm,
	A2rgb10Unorm,
	D15UnormS1Uint,
	D24UnormX8,
	D24UnormS4Uint,
	D32Unorm,
	S8Uint,
	Rgb16Float,
	Rgb16Unorm,
	Rgb16Snorm,
	Rgb16Uint,
	Rgb16Sint,
	Rgb32Uint,
	Rgb32Sint,
	Bc1RgbUnorm,
	Bc1RgbSrgb,
	Bc1RgbaUnorm,
	Bc1RgbaSrgb,
	Rgb332Unorm,
	A8rgb332Unorm,
	A4l4Unorm,
	P8Uint,
	A8p8Uint,
	D16UnormS8Uint,
	D24Unorm
};

enum class SIRRenderPipelinePrimitiveType : uint8_t
{
	Boolean,
	Float32,
	Float64,
	Int16,
	Int32,
	UInt16,
	UInt32,
	Vec2,
	Vec3,
	Vec4,
	IVec2,
	IVec3,
	IVec4,
	UVec2,
	UVec3,
	UVec4,
	Matrix2x2,
	Matrix3x3,
	Matrix4x4
};

enum class SIRRenderPrimitiveTopology : uint8_t
{
	Points,
	LineList,
	LineStrip,
	TriangleList,
	TriangleStrip,
	TriangleFan,
	PatchList,
	LineAdjacency,
	TriangleAdjacency,
	LineStripAdjacency,
	TriangleStripAdjacency,
	LineLoop,
	QuadList,
	QuadStrip,
	Polygon
};

enum class SIRRenderVertexSemantic : uint8_t
{
	Generic,
	Position,
	PositionTransformed,
	Normal,
	Color,
	TexCoord,
	BlendWeights,
	BlendIndices,
	Tangent,
	Binormal,
	PointSize,
	Fog,
	SecondaryColor,
	Custom
};

enum class SIRRenderVertexRate : uint8_t
{
	PerVertex,
	PerInstance
};

enum class SIRRenderCompareOp : uint8_t
{
	Never,
	Less,
	Equal,
	LessOrEqual,
	Greater,
	NotEqual,
	GreaterOrEqual,
	Always
};

enum class SIRRenderStencilOp : uint8_t
{
	Keep,
	Zero,
	Replace,
	IncrementClamp,
	DecrementClamp,
	Invert,
	IncrementWrap,
	DecrementWrap
};

enum class SIRRenderFillMode : uint8_t
{
	Solid,
	Wireframe
};

enum class SIRRenderCullMode : uint8_t
{
	None,
	Front,
	Back
};

enum class SIRRenderFrontFace : uint8_t
{
	CounterClockwise,
	Clockwise
};

enum class SIRRenderBlendFactor : uint8_t
{
	Zero,
	One,
	SourceColor,
	OneMinusSourceColor,
	DestinationColor,
	OneMinusDestinationColor,
	SourceAlpha,
	OneMinusSourceAlpha,
	DestinationAlpha,
	OneMinusDestinationAlpha,
	ConstantColor,
	OneMinusConstantColor,
	ConstantAlpha,
	OneMinusConstantAlpha,
	SourceAlphaSaturate,
	Source1Color,
	OneMinusSource1Color,
	Source1Alpha,
	OneMinusSource1Alpha
};

enum class SIRRenderBlendOp : uint8_t
{
	Add,
	Subtract,
	ReverseSubtract,
	Minimum,
	Maximum
};

enum class SIRRenderFilter : uint8_t
{
	Nearest,
	Linear,
	Cubic
};

enum class SIRRenderMipFilter : uint8_t
{
	None,
	Nearest,
	Linear
};

enum class SIRRenderAddressMode : uint8_t
{
	Repeat,
	MirroredRepeat,
	ClampToEdge,
	ClampToBorder,
	MirrorClampToEdge,
	LegacyClamp
};

enum class SIRRenderTextureDimension : uint8_t
{
	Texture1D,
	Texture2D,
	Texture3D,
	Cube,
	Texture1DArray,
	Texture2DArray,
	CubeArray
};

enum class SIRRenderUpdateFrequency : uint8_t
{
	Default,
	Immutable,
	Static,
	Dynamic,
	Streaming
};

enum class SIRRenderShaderStage : uint8_t
{
	Vertex,
	Fragment,
	Geometry,
	TessellationControl,
	TessellationEvaluation,
	Compute,
	Task,
	Mesh,
	RayGeneration,
	AnyHit,
	ClosestHit,
	Miss,
	Intersection,
	Callable,

	Count
};

enum class SIRRenderShaderFormat : uint8_t
{
	Dxil,
	Dxbc,
	D3DShaderTokens,
	Spirv,
	Glsl,
	Msl,
	NativeBinary,
	ARBAssembly
};

struct SIRRenderPipelineShaderConstant
{
	SIRString name;
	SIRRenderPipelinePrimitiveType eType;

	union
	{
		bool boolean;

		float f32;
		double f64;

		int16_t i16;
		int32_t i32;

		uint16_t u16;
		uint32_t u32;

		SIRVec2 vec2;
		SIRVec3 vec3;
		SIRVec4 vec4;

		SIRiVec2 ivec2;
		SIRiVec3 ivec3;
		SIRiVec4 ivec4;

		SIRuVec2 uvec2;
		SIRuVec3 uvec3;
		SIRuVec4 uvec4;

		SIRMatrix2x2 mat2x2;
		SIRMatrix3x3 mat3x3;
		SIRMatrix4x4 mat4x4;
	} Constant;
};

struct SIRRenderVertexAttributeBinding
{
	uint32_t nOffset;
	uint32_t nStride;
	uint32_t nBinding;
	SIRRenderPipelinePrimitiveType eType;
	bool bNormalized;
};

/**
 * A description POD of how the vertex input assembly will be given to the pipeline.
 */
struct SIRRenderVertexInputDesc
{
	const SIRSpan<SIRRenderVertexAttributeBinding> bindings;
	const SIRSpan<SIRRenderPipelineShaderConstant> shaderConstants;
};

struct SIRRenderPipelineDesc
{
	/**
	 * @brief Describes the vertex input configuration for the pipeline.
	 */
	SIRRenderVertexInputDesc vertexInput;

	float fDepthBiasSlope;
	int32_t iDepthBiasConstant;
	bool bDepthBiasEnabled;

	SIRRenderPrimitiveTopology ePrimitveType;

	SIRRenderFillMode eFillMode;
	SIRRenderCullMode eCullMode;
	SIRRenderFrontFace eFrontFace;
};

// ---- Packed 8-bit struct --------------------------------------------------
//
// Bit layout (LSB first):
//   bits 0-1 : renderFilter   (SIRRenderFilter)
//   bits 2-3 : mipFilter      (SIRRenderMipFilter)
//   bits 4-7 : reserved       (kept 0x0)
//
struct SIRRenderTextureFilter
{
	// --- field masks / shifts ---------------------------------------------
	static constexpr uint8_t kRenderFilterMask = 0x03;
	static constexpr uint8_t kRenderFilterShift = 0x00;
	static constexpr uint8_t kMipFilterMask = 0x03;
	static constexpr uint8_t kMipFilterShift = 0x02;
	static constexpr uint8_t kReservedMask = 0xF0;

	// --- single packed byte -----------------------------------------------
	uint8_t eBits = 0x00;

	// --- ctors ------------------------------------------------------------
	constexpr SIRRenderTextureFilter( void ) noexcept = default;

	constexpr SIRRenderTextureFilter( SIRRenderFilter eFilter, SIRRenderMipFilter eMipFilter ) noexcept
		: eBits(
			  static_cast<uint8_t>(
				  ( ( static_cast<uint8_t>( eFilter ) & kRenderFilterMask ) << kRenderFilterShift ) |
				  ( ( static_cast<uint8_t>( eMipFilter ) & kMipFilterMask ) << kMipFilterShift )
			  )
		  )
	{
	}

	// --- render filter ----------------------------------------------------
	[[nodiscard]] SIR_FORCEINLINE constexpr SIRRenderFilter getRenderFilter( void ) const noexcept
	{
		return static_cast<SIRRenderFilter>( ( eBits >> kRenderFilterShift ) & kRenderFilterMask );
	}

	SIR_FORCEINLINE constexpr SIRRenderTextureFilter& setRenderFilter( SIRRenderFilter eFilter ) noexcept
	{
		eBits = static_cast<uint8_t>(
			( eBits & ~( kRenderFilterMask << kRenderFilterShift ) ) | ( ( static_cast<uint8_t>( eFilter ) & kRenderFilterMask ) << kRenderFilterShift )
		);
		return *this;
	}

	// --- mip filter -------------------------------------------------------
	[[nodiscard]] SIR_FORCEINLINE constexpr SIRRenderMipFilter getMipFilter( void ) const noexcept
	{
		return static_cast<SIRRenderMipFilter>( ( eBits >> kMipFilterShift ) & kMipFilterMask );
	}

	SIR_FORCEINLINE constexpr SIRRenderTextureFilter& setMipFilter( SIRRenderMipFilter mf ) noexcept
	{
		eBits =
			static_cast<uint8_t>( ( eBits & ~( kMipFilterMask << kMipFilterShift ) ) | ( ( static_cast<uint8_t>( mf ) & kMipFilterMask ) << kMipFilterShift ) );
		return *this;
	}

	// --- raw byte conversion ---------------------------------------------
	[[nodiscard]] SIR_FORCEINLINE constexpr uint8_t toByte( void ) const noexcept
	{
		return eBits;
	}

	static constexpr SIR_FORCEINLINE SIRRenderTextureFilter fromByte( uint8_t byte ) noexcept
	{
		SIRRenderTextureFilter p{};
		p.eBits = static_cast<uint8_t>( byte & ~kReservedMask );
		return p;
	}

	// --- comparisons ------------------------------------------------------
	[[nodiscard]] SIR_FORCEINLINE constexpr bool operator==( const SIRRenderTextureFilter& rOther ) const noexcept
	{
		return eBits == rOther.eBits;
	}

	[[nodiscard]] SIR_FORCEINLINE constexpr bool operator!=( const SIRRenderTextureFilter& rOther ) const noexcept
	{
		return eBits != rOther.eBits;
	}
};

struct SIRRenderRect
{
	int32_t nX;
	int32_t nY;
	uint32_t nWidth;
	uint32_t nHeight;
};

struct SIRRenderRenderPassDesc
{
	SIRRenderRect viewport;

	const SIRSpan<SIRResourceHandle> colorAttachments;
	const SIRResourceHandle hDepthStencilAttachment;
};

/**
 * @brief Enumerates the types of render buffers.
 */
enum class SIRRenderBufferType : uint8_t
{
	/**
	 * A shader storage buffer. This buffer type is used for general purpose storage of data that can be read and written by shaders.
	 */
	StorageBuffer,

	/**
	 * A uniform buffer. Always read-only from the GPU, and is used to store uniform data for shaders.
	 * This buffer type is typically updated infrequently, or per-frame.
	 */
	UniformBuffer,

	/**
	 * A traditional vertex buffer.
	 */
	VertexBuffer,

	/**
	 * A traditional index buffer.
	 */
	IndexBuffer,

	/**
	 * A query buffer.
	 */
	QueryResultBuffer,

	/**
	 * An indirect buffer.
	 */
	IndirectBuffer,

	/**
	 * A buffer that is used for reading back data from the GPU to the CPU. This buffer type is typically used for
	 * readback of query results, or for readback of data from compute shaders.
	 */
	StreamOutputBuffer,
};

enum class SIRRenderBufferMapFlags : uint16_t
{
	None = 0U,

	Read = 1u << 0U,
	Write = 1u << 1U,
	Persistent = 1u << 2U,
	Coherent = 1u << 3U,

	ExplicitFlush = 1u << 4U,
	Unsynchronized = 1u << 5U,
	DiscardRange = 1u << 6U,
	DiscardBuffer = 1u << 7U
};

/**
 * @brief Creation information for a GPU allocated storage buffer.
 */
struct SIRRenderBufferDesc
{
	/**
	 * The initial data that will be given to the buffer's internal storage.
	 */
	SIRSpan<const uint8_t> data;

	/**
	 * The size, in bytes, allocated to the storage buffer.
	 */
	uint64_t nSizeBytes;

	/**
	 * The size, in bytes, per indexed element within the buffer. If this is non-zero, the buffer will be allocated as a StructuredBuffer
	 * in the DirectX backend.
	 */
	uint32_t nStrideBytes;

	/**
	 * The buffer's internal type.
	 */
	SIRRenderBufferType eType;
};

/**
 * @brief The type of rendering command to execute within the command buffer
 */
enum class SIRRenderCommandType : uint16_t
{
	None = 0,

	BeginRenderPass,
	EndRenderPass,

	BindPipeline,
	BindVertexBuffer,
	BindIndexBuffer,
	BindBuffer,
	BindTexture,
	BindSampler,

	SetViewportState,

	Draw,
	DrawIndexed,
	DrawIndirect,

	Dispatch,
	DispatchIndirect,

	CopyBuffer,
	CopyTexture,
	UpdateBuffer,
	UpdateTexture,

	BeginQuery,
	EndQuery,
	WriteTimestamp,

	Present
};

/**
 * @brief Represents a command sent to the GPU from the SIRRenderCommandBuffer. Inspired by the renderCmdBuf_t from Quake III.
 */
struct SIRRenderCommandHeader
{
	SIRRenderCommandType eType;
	uint8_t nSizeBytes;
};

struct SIRRenderDrawCommand
{
	uint32_t nVertexCount;
	uint32_t nInstanceCount;
	uint32_t nFirstIndex;
	uint32_t nFirstInstance;
};

struct SIRRenderDrawIndexedCommand
{
	uint32_t nIndexCount;
	uint32_t nInstanceCount;
	uint32_t nFirstIndex;
	uint32_t nVertexOffset;
	uint32_t nFirstInstance;
};

struct SIRRenderDrawIndirectCommand
{
	SIRResourceHandle hBuffer;
	uint64_t nOffset;
	uint32_t nDrawCount;
	uint32_t nStride;
};

/**
 *
 */
enum class SIRRenderBufferMask : uint8_t
{
	/**
	 * Here strictly for the bitmask.
	 */
	None = 0,

	/**
	 * Marks the color buffer.
	 */
	Color = 1U << 0U,

	/**
	 * Marks the depth buffer.
	 */
	Depth = 1U << 1U,

	/**
	 * Marks the stencil buffer.
	 */
	Stencil = 1U << 2U
};

#endif // __SIR_RENDER_TYPES_H__
