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
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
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
#include <Core/Math/SIRFrustum.h>
#include <Core/Strings/SIRString.h>
#include <Core/Containers/Views/SIRSpan.h>
#include <Resources/SIRResourceReadPtr.h>

static constexpr const uint32_t SIR_MAX_VERTEX_ATTRIBUTE_BINDINGS = 16;
static constexpr const uint32_t SIR_MAX_RENDERPASS_COLOR_ATTACHMENTS = 8;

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
	Int32,
	UInt32,
	Vec2,
	Vec3,
	Vec4,
	I8Vec3,
	I8Vec2,
	I8Vec4,
	I16Vec2,
	I16Vec3,
	I16Vec4,
	I32Vec2,
	I32Vec4,
	I32Vec3,
	U8Vec2,
	U8Vec3,
	U8Vec4,
	U16Vec2,
	U16Vec3,
	U16Vec4,
	U32Vec3,
	U32Vec2,
	U32Vec4,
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
	Position,
	Normal,
	Tangent,
	Color,
	TexCoord,
	LightmapCoord,
	BlendWeights,
	BlendIndices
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
	MirrorClampToEdge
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

/**
 * @brief
 */
enum class SIRRenderShaderStage : uint16_t
{
	None = 0U,

	Vertex = 1U << 0U,
	Fragment = 1U << 1U, // Or "Pixel" (DirectX) shader
	Geometry = 1U << 2U,
	TessellationControl = 1U << 3U, // Or "Hull" (DirectX) shader
	TessellationEvaluation = 1U << 4U, // Or "Domain" (DirectX) shader
	Compute = 1U << 5U,
	Task = 1U << 6U,

	// More modern shader stages.
	Mesh = 1U << 7U,
	RayGeneration = 1U << 8U,
	AnyHit = 1U << 9U,
	ClosestHit = 1U << 10U,
	Miss = 1U << 11U,
	Intersection = 1U << 12U,
	Callable = 1U << 13U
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

enum class SIRRenderPipelineShaderSamplerType : uint8_t
{
	Material,
	RenderTarget,
	Shadows,
	Environment,

	Count
};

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

enum class SIRRenderPipelineShaderConstantFlags : uint32_t
{
	None = 0U,

	View = 1U << 0U,
	ModelMatrix = 1U << 1U,
	ViewMatrix = 1U << 2U,
	ProjectionMatrix = 1U << 3U,
	modelViewProjectionMatrix = 1U << 4U,

	Frustum = 1U << 5U,

	CameraPosition = 1U << 6U,
	NearPlane = 1U << 7U,

	CameraDirection = 1U << 8U,
	FarPlane = 1U << 9U,

	Resolution = 1U << 10U,
	Jitter = 1U << 11U,

	Scene = 1U << 1U,

	Visibility = 1U << 2U,
	Lighting = 1U << 3U
};

struct SIRRenderPipelineShaderConstant
{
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

	SIRRenderPipelineShaderConstantFlags eGroup{};
	SIRRenderPipelinePrimitiveType eType{};
};

struct SIRRenderVertexAttributeBinding
{
	uint32_t nOffset;
	uint32_t nStride;
	uint32_t nBinding;
	SIRRenderPipelinePrimitiveType eType;
	bool bNormalized;
};

struct SIRRenderShaderViewConstants
{
	SIRMatrix4x4 modelMatrix;
	SIRMatrix4x4 viewMatrix;
	SIRMatrix4x4 projectMatrix;
	SIRMatrix4x4 modelViewProjectionMatrix;
	SIRMatrix4x4 inverseModelViewProjectionMatrix;
	SIRMatrix4x4 previousModelViewProjectionMatrix;

	SIRFrustum frustumPlanes;

	SIRVec3 cameraPosition;
	float fNearPlane;

	SIRVec3 cameraDirection;
	float fFarPlane;

	SIRVec2 resolution;
	SIRVec2 inverseResolution;

	SIRVec2 jitter;
	SIRVec2 previousJitter;
};

struct SIRRenderShaderSceneConstants
{
	SIRVec3 ambientColor;
	float fAmbientIntensity;

	SIRVec3 gravity;
	float fExposureCompensation;

	SIRVec3 windDirection;
	float fWindSpeed;

	// NOTE: might want to remove this or make this much more configurable
	SIRVec3 sunDirection;
	float fSunIntensity;

	SIRVec3 sunColor;
	float fFogDensity;
};

struct SIRRenderShaderVisibilityConstants
{
	uint32_t nRootNodeIndex;
	uint32_t nInstanceCount;
	uint32_t nVisibleMeshCapacity;
	uint32_t nHizMipCount;

	float fLodErrorThreshold;
	float fOcclusionBias;
	float fMinimumScreenSize;
	uint32_t eVisbilityFlags;
};

struct SIRRenderShaderLightingConstants
{
	uint32_t nLightCount;
	uint32_t nClusterCountX;
	uint32_t nClusterCountY;

	uint32_t nClusterCountZ;
	uint32_t nClusterTileSize;
	float fClusterDepthScale;
	float fClusterDepthBias;
};

/**
 * @brief A description POD of how the vertex input assembly will be given to the pipeline.
 */
struct SIRRenderShaderInputDesc
{
	const SIRSpan<SIRRenderVertexAttributeBinding> bindings;

	/**
	 * @brief Which constant buffers to bind and upload to this pipeline shader configuration.
	 */
	const SIRRenderPipelineShaderConstantFlags eConstants;

	const SIRRenderShaderStage eStages;
};

struct SIRRenderViewport
{
	float fX;
	float fY;

	float fWidth;
	float fHeight;

	float fMinDepth;
	float fMaxDepth;
};

struct SIRRenderRect
{
	float fX;
	float fY;
	float fWidth;
	float fHeight;
};

struct SIRRenderRasterizerState
{
	SIRRenderFillMode eFillMode;
	SIRRenderCullMode eCullMode;
	SIRRenderFrontFace eFrontFace;

	bool bDepthClipEnabled;
	bool bScissorEnabled;

	float fDepthBias;
	float fSlopeScaledDepthBias;
	float fDepthBiasClamp;
};

struct SIRRenderStencilFaceState
{
	SIRRenderCompareOp eCompareOp;
	SIRRenderStencilOp eFailOp;
	SIRRenderStencilOp eDepthFailOp;
	SIRRenderStencilOp ePassOp;
};

struct SIRRenderDepthStencilState
{
	bool bDepthTestWriteEnable;
	bool bDepthWriteEnable;
	bool bStencilTestEnable;

	SIRRenderCompareOp eDepthCompareOp;

	uint8_t eStencilReadMask;
	uint8_t eStencilWriteMask;

	SIRRenderStencilFaceState eFrontFace;
	SIRRenderStencilFaceState eBackFace;
};

struct SIRRenderBlendAttachmentState
{
	bool bBlendEnable;

	SIRRenderBlendFactor eSrcColor;
	SIRRenderBlendFactor eDstColor;
	SIRRenderBlendOp eColorOp;

	SIRRenderBlendFactor eSrcAlpha;
	SIRRenderBlendFactor eDstAlpha;
	SIRRenderBlendOp eAlphaOp;

	uint8_t eColorWriteMask;
};

struct SIRRenderBlendState
{
	SIRRenderBlendAttachmentState szAttachments[SIR_MAX_RENDERPASS_COLOR_ATTACHMENTS];
	uint8_t nAttachmentCount;
};

struct SIRRenderMultisampleState
{
	uint32_t eSampleMask;
	uint8_t nSampleCount;
	bool bAlphaToCoverageEnable;
};

struct SIRRenderInputAssemblyState
{
	SIRRenderPrimitiveTopology eTopology;
	bool bPrimitiveRestart;
	uint8_t ePatchControlPoints;
};

struct SIRRenderPipelineDynamicState
{
	SIRRenderViewport viewport;
	SIRRenderRect scissor;

	float szBlendConstant[4];
	uint8_t eStencilReference;
};

/**
 * @brief
 */
struct SIRRenderPipelineDesc
{
	/**
	 * @brief Describes the shader input configuration for the pipeline.
	 */
	SIRRenderShaderInputDesc shaderInput;

	SIRRenderBlendState blend;
	SIRRenderRasterizerState rasterizer;
	SIRRenderDepthStencilState depthStencil;
	SIRRenderMultisampleState multisample;
	SIRRenderInputAssemblyState inputAssembly;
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
	static constexpr unsigned kRenderFilterMask = 0x03u;
	static constexpr unsigned kRenderFilterShift = 0x00u;
	static constexpr unsigned kMipFilterMask = 0x03u;
	static constexpr unsigned kMipFilterShift = 0x02u;
	static constexpr unsigned kReservedMask = 0xF0u;

	// precomputed, in the correct position, unsigned
	static constexpr unsigned kRenderFilterBits = kRenderFilterMask << kRenderFilterShift;
	static constexpr unsigned kMipFilterBits = kMipFilterMask << kMipFilterShift;
	static constexpr unsigned kUsedBits = kRenderFilterBits | kMipFilterBits;

	uint8_t eBits = 0x0U;

	// --- ctors ------------------------------------------------------------
	SIR_FORCEINLINE constexpr SIRRenderTextureFilter( void ) noexcept = default;

	SIR_FORCEINLINE constexpr SIRRenderTextureFilter( SIRRenderFilter eFilter, SIRRenderMipFilter eMipFilter ) noexcept
		: eBits(
			  static_cast<uint8_t>(
				  ( ( static_cast<uint8_t>( eFilter ) & kRenderFilterMask ) << kRenderFilterShift ) |
				  ( ( static_cast<uint8_t>( eMipFilter ) & kMipFilterMask ) << kMipFilterShift )
			  )
		  )
	{
	}

	// --- render filter ----------------------------------------------------
	SIR_NODISCARD SIR_FORCEINLINE constexpr SIRRenderFilter getRenderFilter( void ) const noexcept
	{
		return static_cast<SIRRenderFilter>( ( static_cast<unsigned>( eBits ) >> kRenderFilterShift ) & kRenderFilterMask );
	}

	SIR_FORCEINLINE constexpr SIRRenderTextureFilter& setRenderFilter( SIRRenderFilter eFilter ) noexcept
	{
		const unsigned cleared = static_cast<unsigned>( eBits ) & ~kRenderFilterBits;
		const unsigned value = ( static_cast<unsigned>( eFilter ) & kRenderFilterMask ) << kRenderFilterShift;
		eBits = static_cast<uint8_t>( cleared | value );
		return *this;
	}

	// --- mip filter -------------------------------------------------------
	SIR_NODISCARD SIR_FORCEINLINE constexpr SIRRenderMipFilter getMipFilter( void ) const noexcept
	{
		return static_cast<SIRRenderMipFilter>( ( static_cast<unsigned>( eBits ) >> kMipFilterShift ) & kMipFilterMask );
	}

	SIR_FORCEINLINE constexpr SIRRenderTextureFilter& setMipFilter( SIRRenderMipFilter mf ) noexcept
	{
		const unsigned cleared = static_cast<unsigned>( eBits ) & ~kMipFilterBits;
		const unsigned value = ( static_cast<unsigned>( mf ) & kMipFilterMask ) << kMipFilterShift;
		eBits = static_cast<uint8_t>( cleared | value );
		return *this;
	}

	// --- raw byte conversion ---------------------------------------------
	SIR_NODISCARD SIR_FORCEINLINE constexpr uint8_t toByte( void ) const noexcept
	{
		return eBits;
	}

	SIR_FORCEINLINE static constexpr SIRRenderTextureFilter fromByte( uint8_t byte ) noexcept
	{
		SIRRenderTextureFilter p{};
		p.eBits = static_cast<uint8_t>( static_cast<unsigned>( byte ) & kUsedBits );
		return p;
	}

	// --- comparisons ------------------------------------------------------
	SIR_NODISCARD SIR_FORCEINLINE constexpr bool operator==( const SIRRenderTextureFilter& rOther ) const noexcept
	{
		return eBits == rOther.eBits;
	}

	SIR_NODISCARD SIR_FORCEINLINE constexpr bool operator!=( const SIRRenderTextureFilter& rOther ) const noexcept
	{
		return eBits != rOther.eBits;
	}
};

struct SIRRenderSamplerDesc
{
	float fMinLOD{};
	float fMaxLOD{};
	float fLODBias{};

	SIRRenderTextureFilter eMinFilter{};
	SIRRenderFilter eMagFilter{};

	SIRRenderAddressMode eAddressU{};
	SIRRenderAddressMode eAddressV{};
	SIRRenderAddressMode eAddressW{};

	SIRRenderCompareOp eCompareOp{};

	uint8_t nMaxAnisotropy{};
	bool bCompareEnable{};
	uint8_t nBorderColor{};
};

struct SIRRenderRenderPassDesc
{
	SIRRenderViewport viewport;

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

enum class SIRRenderBufferMemoryUsage : uint8_t
{
	/**
	 * @brief A GPU only shader buffer
	 */
	Device,

	/**
	 * @brief A read and write CPU/GPU shared mapped buffer allocation.
	 */
	Shared,

	/**
	 * @brief A write-only CPU & read-only GPU buffer. Meant for constant buffer patterns.
	 */
	Upload,

	/**
	 * @brief A read-only CPU & write-only GPU buffer. Meant for transform feedback and GPU feedback algorithms.
	 */
	Readback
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

	/**
	 */
	SIRRenderBufferMemoryUsage eMemoryUsage;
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

/**
 * @brief Describes the properties of a render texture.
 */
struct SIRRenderTextureDesc
{
	SIRSpan<const uint8_t> data;

	uint32_t nWidth;
	uint32_t nHeight;

	uint32_t nArrayLayers;
	uint32_t nMipCount;

	uint32_t nMultisampleSamples;

	SIRRenderTextureDimension eDimension;
	SIRRenderFormat eFormat;
	SIRRenderTextureFilter eFilter;
};

/**
 * @brief
 */
enum class SIRRenderRenderPassAttachmentSlot : uint8_t
{
	Color0,
	Color1,
	Color2,
	Color3,
	Color4,
	Color5,
	Color6,
	Color7,

	DepthStencil
};

struct SIRRenderRenderPassAttachmentDesc
{
	const SIRRenderTextureDesc texture;
	const SIRRenderRenderPassAttachmentSlot eSlot;
};

struct SIRRenderVirtualTextureDesc
{
	uint32_t nWidth{};
	uint32_t nHeight{};
	uint32_t nMipCount{};

	uint32_t nPageWidth{};
	uint32_t nPageHeight{};

	SIRRenderFormat eFormat{};
	SIRRenderTextureFilter eFilter{};
};

struct SIRRenderTexturePage
{
	uint32_t nX;
	uint32_t nY;
	uint32_t nMips;
};

struct SIRRenderShaderDesc
{
	const SIRStringView name;
	SIRSpan<const uint8_t> code;
	SIRRenderShaderStage eStage;
};

/**
 * @brief
 */
struct SIRRenderVertex
{
	SIRVec3 tangent;
	SIRu16Vec3 xyz;
	SIRu16Vec3 normal;
	SIRu16Vec2 uv;
};

#endif // __SIR_RENDER_TYPES_H__
