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

#include "../SIRRenderCommonTypes.h"
#include <stdint.h>
#include <stddef.h>
#include <type_traits>
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Containers/Bitwise/SIRFixedBitset.h>

// PORTABLE RHI CONTRACT DRAFT. Value records only; no native handles or ownership.
// Enum values are a semantic vocabulary, not a guarantee of support. Optional values require
// the exact capability query and, where required, an extension. Never silently degrade.

enum class SIRRenderExtensionType : uint16_t
{
	// Retired ID 0.
	TextureLimits = 1,
	ShaderLimits = 2,
	ShaderStages = 3,
	Queues = 4,
	// Retired ID 5.
	// Retired ID 6.
	// Retired ID 7.
	NativeMemoryInfo = 8,
	// Retired ID 9.
	StructuredBuffer = 10,
	// Retired legacy-only extension ID 11.
	BufferMapping = 12,
	MemoryPlacement = 13,
	// Retired ID 14.
	// Retired ID 15.
	FormatSamples = 16,
	FormatVolume = 17,
	BufferNativeSupport = 18,
	TextureShapeSupport = 19,
	// Retired ID 20.
	// Retired ID 21.
	// Retired ID 22.
	// Retired ID 23.
	// Retired ID 24.
	// Retired ID 25.
	// Retired ID 26.
	// Retired ID 27; common blend attachment fields replace this payload.
	// Retired ID 28.
	// Retired ID 29.
	// Retired ID 30.
	// Retired ID 31.
	// Retired ID 32.
	// Retired ID 33.
	// Retired ID 34.
	// Retired ID 35.
	// Retired ID 36.
	// Retired ID 37.
	// Retired ID 38.
	ColorResolve = 39,
	DepthStencilResolve = 40,
	ReadOnlyDepthStencil = 41,
	// Retired ID 42.
	// Retired ID 43.
	// Retired ID 44.
	// Retired ID 45.
	// Retired ID 46.
	PresentationImageSupport = 47,
	PresentationModeSupport = 48,
	// Retired ID 49.
	// Retired ID 50.
	// Retired ID 51.
	// Retired ID 52.
	// Retired ID 53.
	// Retired ID 54.
	// Retired ID 55.
	TypedColor = 56,
	SampleShading = 57,
	SamplerState = 58,
	RasterState = 59,
	DepthStencilState = 60,
	BlendState = 61,
	PresentationState = 62,
	GraphicsState = 63,
	Count
};

enum class SIRRenderExtensionParent : uint16_t
{
	BlendAttachmentState,
	BlendState,
	BufferDesc,
	BufferMemoryInfo,
	BufferSupport,
	ClearTexture,
	ColorAttachmentDesc,
	DepthStencilAttachmentDesc,
	DepthStencilState,
	DeviceCapabilities,
	DrawArguments,
	DrawIndexedArguments,
	FormatSupport,
	FramebufferDesc,
	GraphicsState,
	Limits,
	MultisampleState,
	PresentationDesc,
	PresentationSupport,
	RasterState,
	RenderPassDesc,
	SampleDesc,
	SamplerDesc,
	SubresourceRange,
	SurfaceFormat,
	TargetLayout,
	TextureDesc,
	TextureFootprint,
	TextureMemoryInfo,
	TextureRegion,
	TextureSubresourceData,
	TextureSupport,
	VertexBinding,
	Viewport,
	Count
};

enum class SIRRenderExtensionFlags : uint8_t
{
	None = 0,
	Common = 1U << 0U,
	FixedFunction = 1U << 1U,
	Programmable = 1U << 2U,
	Advanced = 1U << 3U
};

// Chain nodes are real standard-layout extension objects. Header must be the first member.
// nSizeBytes is sizeof(the declared node). Flags summarize the era groups in the chain; null + None is base. Node tags identify exact features.
// Borrowed for one consuming call only. Validate then deep-copy required data into backend state.
// Never memcpy/store a caller chain for later use or serialize the pointer-bearing structs.
struct SIRRenderExtensionHeader
{
	SIRRenderExtensionType eType;
	uint32_t nSizeBytes;
	const SIRRenderExtensionHeader *pNext;
};

struct SIRRenderExtensions
{
	SIRRenderExtensionFlags eFlags;
	const SIRRenderExtensionHeader *pNext;
};

enum class SIRPipelineEraMask : uint32_t
{
	None = 0,
	Advanced = 1U << static_cast<uint32_t>( SIRPipelineEra::Advanced ),
	Programmable = 1U << static_cast<uint32_t>( SIRPipelineEra::Programmable ),
	FixedFunction = 1U << static_cast<uint32_t>( SIRPipelineEra::FixedFunction )
};

enum class SIRRenderFeature : uint16_t
{
	NativeVertexBuffers,
	NativeIndexBuffers,
	OffscreenColorTargets,
	OffscreenDepthTargets,
	Instancing,
	BaseVertex,
	BaseInstance,
	InstanceDivisor,
	PrimitiveRestart,
	MultiDraw,
	IndirectDraw,
	MultiDrawIndirect,
	IndirectCount,
	IndirectDispatch,
	UniformBuffers,
	UniformBufferRanges,
	BufferTextures,
	StorageBuffers,
	StorageImages,
	DescriptorIndexing,
	NonUniformIndexing,
	BufferDeviceAddress,
	PersistentMapping,
	SparseBuffers,
	SparseTextures,
	SparseResidencyFeedback,
	IndependentBlending,
	DualSourceBlending,
	LogicOperations,
	SeparateStencil,
	AlphaToCoverage,
	DepthClamp,
	DepthBounds,
	DepthResolve,
	ConservativeRaster,
	VariableRateShading,
	StreamOutput,
	Multiview,
	ConditionalRendering,
	OcclusionQueries,
	TimestampQueries,
	PipelineStatistics,
	AsyncCompute,
	AsyncTransfer,
	RayTracing,
	RayQuery,
	FragmentInterlock,
	ShaderSubgroup,
	ShaderFP16,
	ShaderInt64,
	TextureFeedback,
	MeshShaders,
	ResourceAliasing,
	TextureArrays,
	IndependentSamplerObjects,
	BufferSuballocation,
	ExplicitMemoryPlacement,
	ClientMemoryDraw,
	TextureViews,
	CubeArrays,
	LayeredRendering,
	DescriptorTables,
	BindlessTextures,
	DynamicBufferOffsets,
	Count
};

using SIRRenderFeatureSet = SIRFixedBitset<SIRRenderFeature::Count>;

enum class SIRRenderIndexTypeMask : uint32_t
{
	None = 0,
	UInt16 = 1U << static_cast<uint32_t>( SIRRenderIndexType::UInt16 ),
	UInt32 = 1U << static_cast<uint32_t>( SIRRenderIndexType::UInt32 ),
	UInt8 = 1U << static_cast<uint32_t>( SIRRenderIndexType::UInt8 )
};

enum class SIRRenderTextureAspect : uint32_t
{
	None = 0U,
	Color = 1U << 0U,
	Depth = 1U << 1U,
	Stencil = 1U << 2U,
	Plane0 = 1U << 3U,
	Plane1 = 1U << 4U,
	Plane2 = 1U << 5U
};

enum class SIRRenderFormatFeature : uint32_t
{
	None = 0U,
	Sampled = 1U << 0U,
	LinearFilter = 1U << 1U,
	ColorTarget = 1U << 2U,
	DepthTarget = 1U << 3U,
	StencilTarget = 1U << 4U,
	Blendable = 1U << 5U,
	StorageRead = 1U << 6U,
	StorageWrite = 1U << 7U,
	Atomic = 1U << 8U,
	Vertex = 1U << 9U,
	BufferView = 1U << 10U,
	BlitSource = 1U << 11U,
	BlitTarget = 1U << 12U,
	Resolve = 1U << 13U,
	CopySource = 1U << 14U,
	CopyDestination = 1U << 15U,
	HostRead = 1U << 16U,
	HostWrite = 1U << 17U,
	MipGeneration = 1U << 18U
};

enum class SIRRenderBufferUsage : uint32_t
{
	None = 0U,
	Vertex = 1U << 0U,
	Index = 1U << 1U,
	Uniform = 1U << 2U,
	Storage = 1U << 3U,
	Texel = 1U << 4U,
	Indirect = 1U << 5U,
	CopySource = 1U << 6U,
	CopyDestination = 1U << 7U,
	AccelerationStructure = 1U << 8U,
	AccelerationScratch = 1U << 9U,
	ShaderTable = 1U << 10U,
	DeviceAddress = 1U << 11U,
	QueryResults = 1U << 12U,
	StreamOutput = 1U << 13U,
	Predication = 1U << 14U,
	PixelTransfer = 1U << 15U,
	Counter = 1U << 16U
};

enum class SIRRenderTextureUsage : uint32_t
{
	None = 0U,
	Sampled = 1U << 0U,
	Storage = 1U << 1U,
	ColorAttachment = 1U << 2U,
	DepthStencilAttachment = 1U << 3U,
	CopySource = 1U << 4U,
	CopyDestination = 1U << 5U,
	InputAttachment = 1U << 6U,
	Present = 1U << 7U,
	ResolveSource = 1U << 8U,
	ResolveDestination = 1U << 9U,
	GenerateMipmaps = 1U << 10U,
	ShadingRateAttachment = 1U << 11U
};

enum class SIRRenderCPUAccess : uint32_t
{
	None = 0U,
	Read = 1U << 0U,
	Write = 1U << 1U
};

enum class SIRRenderMapFlag : uint16_t
{
	None = 0U,
	Read = 1U << 0U,
	Write = 1U << 1U,
	DiscardRange = 1U << 5U,
	DiscardBuffer = 1U << 6U,
	NoOverwrite = 1U << 7U,
	DoNotWait = 1U << 9U,
	FlushExplicit = 1U << 4U
};

enum class SIRRenderHostMapping : uint8_t
{
	Transient,
	Persistent,
	PersistentCoherent
};

enum class SIRRenderPipelineKind : uint8_t
{
	Graphics,
	Compute,
	FixedFunction,
	Mesh,
	RayTracing
};

enum class SIRRenderVertexInterpretation : uint8_t
{
	Native,
	Float,
	NormalizedFloat,
	Integer
};

enum class SIRRenderLoadOp : uint8_t
{
	Load,
	Clear,
	Discard
};

enum class SIRRenderStoreOp : uint8_t
{
	Store,
	Discard
};

struct SIRRenderByteView
{
	// Borrowed read-only bytes; the caller retains their lifetime.
	const void *pData;
	uint64_t nSizeBytes;

	bool isValid( void ) const noexcept
	{
		return nSizeBytes <= SIZE_MAX && ( pData || !nSizeBytes );
	}
};

struct SIRRenderMutableByteView
{
	// Borrowed writable bytes; the caller retains their lifetime.
	void *pData;
	uint64_t nSizeBytes;

	bool isValid( void ) const noexcept
	{
		return nSizeBytes <= SIZE_MAX && ( pData || !nSizeBytes );
	}
};

struct SIRRenderLimits
{
	// Effective logical limits, including validated software fallback; never claim native limit.
	uint32_t nMaxTexture2D;
	uint32_t nMaxVertexAttributes;
	uint32_t nMaxVertexStreams;
	uint32_t nMaxViewportWidth;
	uint32_t nMaxViewportHeight;
	uint32_t nMaxFramebufferWidth;
	uint32_t nMaxFramebufferHeight;
	uint32_t nMaxSampledTextureBindings;
	uint64_t nMaxBufferBytes;
};

struct SIRRenderDeviceIdentity
{
	uint64_t nDeviceId;
	uint64_t nDeviceEpoch;
};

struct SIRRenderDeviceCapabilities
{
	// Portable capability discovery; feature bits describe availability, not mandatory implementation.
	SIRRenderFeatureSet features;
	SIRRenderIndexTypeMask eIndexTypes;
	SIRPipelineEraMask eSupportedEras;
	SIRRenderLimits limits;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
};

enum class SIRRenderSampleMode : uint8_t
{
	Standard,
	NonMaskable
};

enum class SIRRenderColorSpace : uint8_t
{
	Srgb,
	LinearSRGB,
	DisplayP3,
	Rec2020PQ,
	Rec2020HLG,
	ScRGB
};

struct SIRRenderSampleDesc
{
	uint32_t nCount{ 1 };
	uint32_t nQuality{};
	SIRRenderSampleMode eMode{ SIRRenderSampleMode::Standard };

	constexpr bool isSingleSample( void ) const noexcept
	{
		return nCount == 1 && eMode == SIRRenderSampleMode::Standard;
	}

	constexpr bool matches( const SIRRenderSampleDesc& rOther ) const noexcept
	{
		return nCount == rOther.nCount && nQuality == rOther.nQuality && eMode == rOther.eMode;
	}
};

struct SIRRenderMemoryBudget
{
	// Reported or requested memory budget in bytes.
	uint64_t nSizeBytes;
};

struct SIRRenderBufferInitialData
{
	// Initial contents for a logical buffer range.
	SIRRenderBufferRange range;
	SIRRenderByteView bytes;
};

struct SIRRenderTextureFootprint
{
	// Byte range metadata.
	uint64_t nOffsetBytes;
	// Row-by-row repacking into a native upload/readback layout, preserving texel bytes.
	uint64_t nRowPitchBytes;
	uint64_t nSizeBytes;
	uint64_t nSlicePitchBytes{};
	uint64_t nLayerPitchBytes{};
};

struct SIRRenderTextureSubresourceData
{
	// One mip and aspect of an image; packed depth/stencil may require combined access.
	SIRRenderByteView bytes;
	SIRRenderTextureFootprint footprint;
	uint32_t nMip;
	SIRRenderTextureAspect eAspects;
	uint32_t nBaseLayer{};
};

struct SIRRenderSubresourceRange
{
	// Mip/aspect selection is logical; each request is checked against actual format.
	uint32_t nBaseMip;
	uint32_t nMipCount;
	SIRRenderTextureAspect eAspects;
	uint32_t nBaseLayer{};
	uint32_t nLayerCount{ 1 };
};

struct SIRRenderMemoryUsage
{
	// Logical usage and available budget/commitment accounting. Unknown physical quantities are marked explicitly.
	uint64_t nBudgetBytes;
	uint64_t nCommittedBytes;
	uint64_t nUsedBytes;
	bool bBudgetKnown;
	bool bCommittedKnown;
};

struct SIRRenderBufferMemoryInfo
{
	// Report exact logical mapping behavior; never claim direct native mapping for a staging pointer.
	SIRRenderMapFlag eMapFlags;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
	SIRRenderHostMapping eHostMapping{ SIRRenderHostMapping::Transient };
};

struct SIRRenderTextureMemoryInfo
{
	// Report supported logical host access modes.
	SIRRenderMapFlag eMapFlags;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
	SIRRenderHostMapping eHostMapping{ SIRRenderHostMapping::Transient };
};

struct SIRRenderVertexBinding
{
	// Cooked stream layout; reject unsupported native declarations.
	uint32_t nBinding;
	uint32_t nStrideBytes;
	uint32_t nInstanceDivisor{};
	SIRRenderVertexRate eRate{ SIRRenderVertexRate::PerVertex };
};

struct SIRRenderVertexAttribute
{
	// Cooked semantic mapping; backend validates the actual shader and native vertex format.
	uint32_t nLocation;
	uint32_t nBinding;
	uint32_t nOffsetBytes;
	SIRRenderFormat eFormat;
	SIRRenderVertexSemantic eSemantic;
	uint32_t nSemanticIndex;
	SIRRenderVertexInterpretation eInterpretation;
	char szName[64]{};
};

struct SIRRenderVertexLayout
{
	// Borrowed layout operands, copied when retained.
	SIRSpan<const SIRRenderVertexBinding> bindings;
	SIRSpan<const SIRRenderVertexAttribute> attributes;
};

struct SIRRenderBufferCopy
{
	uint64_t nSourceOffsetBytes;
	uint64_t nDestinationOffsetBytes;
	uint64_t nSizeBytes;
};

struct SIRRenderBufferDesc
{
	// Logical capacity and modification contract; immutable enforced by execution context.
	uint64_t nSizeBytes;
	// Portable vertex/index/transfer bytes and transient host access using staging, locks, or authoritative CPU shadow; optional roles require device support.
	SIRRenderBufferUsage eUsage;
	SIRRenderCPUAccess eCPUAccess;
	SIRRenderUpdateFrequency eUpdateFrequency;
	SIRSpan<const SIRRenderBufferInitialData> initialData;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderGlobalBufferDesc
{
	// Shared backing is a logical buffer descriptor.
	SIRRenderBufferDesc buffer;
	// Software range allocator with checked alignment and deferred reuse.
	uint64_t nMinimumRangeAlignment;
};

struct SIRRenderTextureDesc
{
	// Shared image properties; exact format and size checked by native support query.
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nMipCount;
	// Sampled/transfer image with row-pitch repack and transient mapping; optional roles require device support.
	SIRRenderTextureUsage eUsage;
	SIRRenderCPUAccess eCPUAccess;
	SIRRenderFormat eFormat;
	SIRRenderUpdateFrequency eUpdateFrequency;
	SIRSpan<const SIRRenderTextureSubresourceData> initialData;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
	SIRRenderTextureDimension eDimension{ SIRRenderTextureDimension::Texture2D };
	uint32_t nDepth{ 1 };
	uint32_t nArrayLayers{ 1 };
	SIRRenderSampleDesc samples{};
};

struct SIRRenderFormatSupport
{
	// Format metadata/support (zero/unavailable allowed); no promise a format is allocatable.
	SIRRenderFormatFeature eFeatures;
	uint8_t nBlockWidth;
	uint8_t nBlockHeight;
	uint8_t nBytesPerBlock;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
};

struct SIRRenderBufferSupport
{
	// Exact logical support and alignment requirements.
	uint64_t nMaxSizeBytes;
	uint64_t nOffsetAlignment;
	uint64_t nSizeAlignment;
	SIRRenderMapFlag eSupportedMapFlags;
	bool bSupported;
	// Logical range management is available only with compatible backing; CPU/client materialization is an exact storage fallback.
	bool bSupportsRangeSuballocation;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
};

struct SIRRenderTextureSupport
{
	// Exact logical texture support.
	uint32_t nMaxWidth;
	uint32_t nMaxHeight;
	uint32_t nMaxMipCount;
	bool bSupported;
	SIRRenderMapFlag eSupportedMapFlags;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
};

struct SIRRenderMappedTexture
{
	// Logical mapped image bytes and pitch; stage/repack where direct mapping is unavailable.
	SIRRenderMutableByteView bytes;
	SIRRenderTextureFootprint footprint;
};

union SIRRenderColorComponents
{
	// Normalized/floating color components.
	float szFloat[4];
	int32_t szInt[4];
	uint32_t szUInt[4];
};

struct SIRRenderColorValue
{
	// Common color clear value.
	SIRRenderColorComponents components;
};

struct SIRRenderTextureFilter
{
	SIRRenderFilter eMinFilter{ SIRRenderFilter::Nearest };
	SIRRenderFilter eMagFilter{ SIRRenderFilter::Nearest };
	SIRRenderMipFilter eMipFilter{ SIRRenderMipFilter::None };
};

enum class SIRRenderBorderColor : uint8_t
{
	TransparentBlack,
	OpaqueBlack,
	OpaqueWhite,
	CustomFloat,
	CustomInt,
	CustomUInt
};

struct SIRRenderSamplerDesc
{
	SIRRenderTextureFilter filter;
	SIRRenderAddressMode eAddressU{ SIRRenderAddressMode::Repeat };
	SIRRenderAddressMode eAddressV{ SIRRenderAddressMode::Repeat };
	SIRRenderAddressMode eAddressW{ SIRRenderAddressMode::Repeat };
	SIRRenderBorderColor eBorderColor{ SIRRenderBorderColor::TransparentBlack };
	SIRRenderColorValue borderColor{};
	float fMinLod{};
	float fMaxLod{ 1000.0f };
	float fLodBias{};
	float fMaxAnisotropy{ 1.0f };
	SIRRenderCompareOp eCompare{ SIRRenderCompareOp::Always };
	bool bComparison{};
	SIRRenderExtensions extensions{};
};

struct SIRRenderViewport
{
	// Changed to nonnegative integer pixel bounds; backend translates origin and checks target limits.
	uint32_t nX;
	uint32_t nY;
	uint32_t nWidth;
	uint32_t nHeight;
	// Normalized [0,1] ordered depth range; translate GL native clip convention.
	float fMinDepth;
	float fMaxDepth;
	// Fractional/negative viewport overrides the integer bounds only when explicitly selected.
	float fX{};
	float fY{};
	float fWidth{};
	float fHeight{};
	bool bFractional{};
};

struct SIRRenderRect
{
	// Integer pixel rectangle; the backend translates the native origin.
	int32_t nX;
	int32_t nY;
	uint32_t nWidth;
	uint32_t nHeight;
};

struct SIRRenderStencilFaceState
{
	// One face of the stencil test/update description; mask to actual stencil width.
	SIRRenderStencilOp eFail;
	SIRRenderStencilOp eDepthFail;
	SIRRenderStencilOp ePass;
	SIRRenderCompareOp eCompare;
	uint32_t nCompareMask;
	uint32_t nWriteMask;
	uint32_t nReference;
};

struct SIRRenderDepthStencilState
{
	SIRRenderStencilFaceState front;
	SIRRenderStencilFaceState back;
	SIRRenderCompareOp eDepthCompare;
	bool bDepthTest;
	bool bDepthWrite;
	bool bStencilTest;
	SIRRenderExtensions extensions{};
};

enum class SIRRenderPolygonMode : uint8_t
{
	Fill,
	Line,
	Point
};

struct SIRRenderRasterState
{
	SIRRenderCullMode eCull;
	SIRRenderFrontFace eFrontFace;
	SIRRenderPolygonMode ePolygon{ SIRRenderPolygonMode::Fill };
	bool bScissor{};
	bool bDepthBias{};
	float fDepthBiasConstant{};
	float fDepthBiasSlope{};
	SIRRenderExtensions extensions{};
};

struct SIRRenderBlendAttachmentState
{
	SIRRenderBlendFactor eSourceColor;
	SIRRenderBlendFactor eDestinationColor;
	SIRRenderBlendOp eColorOp{ SIRRenderBlendOp::Add };
	SIRRenderBlendFactor eSourceAlpha{ SIRRenderBlendFactor::One };
	SIRRenderBlendFactor eDestinationAlpha{ SIRRenderBlendFactor::Zero };
	SIRRenderBlendOp eAlphaOp{ SIRRenderBlendOp::Add };
	SIRRenderColorWriteMask eWriteMask{ SIRRenderColorWriteMask::All };
	bool bEnabled;
	SIRRenderExtensions extensions{};
};

struct SIRRenderBlendState
{
	// Empty means no color output; multiple attachments require device support.
	SIRSpan<const SIRRenderBlendAttachmentState> attachments;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderGraphicsState
{
	// Common raster pipeline state; topology uses supported primitive semantics.
	SIRRenderRasterState raster;
	SIRRenderDepthStencilState depthStencil;
	SIRRenderBlendState blend;
	SIRRenderPrimitiveTopology eTopology;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderTargetLayout
{
	// Color output span is authoritative; query MRT and format compatibility.
	SIRSpan<const SIRRenderFormat> colorFormats;
	SIRRenderFormat eDepthFormat;
	SIRRenderFormat eStencilFormat;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
	uint32_t nViewMask{};
	SIRRenderSampleDesc samples{};
};

struct SIRRenderFramebufferDesc
{
	// Logical realized framebuffer extent and formats.
	SIRRenderTargetLayout targets;
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nLayerCount{ 1 };
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
};

struct SIRRenderDrawArguments
{
	// Direct nonindexed draw; translate count to primitive count with topology validation.
	uint32_t nVertexCount;
	uint32_t nFirstVertex;
	uint32_t nInstanceCount{ 1 };
	uint32_t nFirstInstance{};
};

struct SIRRenderDrawIndexedArguments
{
	// Indexed draw element count/offset.
	uint32_t nIndexCount;
	uint32_t nFirstIndex;
	// Signed index rebasing or native stream-base adjustment after checked bounds; preserve index/vertex IDs where observable.
	int32_t nVertexOffset;
	uint32_t nInstanceCount{ 1 };
	uint32_t nFirstInstance{};
	// Optional conservative vertex bounds for legacy indexed draws. Zero count means derive bounds.
	uint32_t nMinVertexIndex{};
	uint32_t nVertexCount{};
};

struct SIRRenderColorAttachmentDesc
{
	// Preserve/clear/discard semantics via native operations or no-op discard; clear values must exactly match target.
	SIRRenderLoadOp eLoad;
	SIRRenderStoreOp eStore;
	SIRRenderColorValue clearColor;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderDepthStencilAttachmentDesc
{
	// Separate aspect clears/preservation where target has those aspects.
	SIRRenderLoadOp eDepthLoad;
	SIRRenderStoreOp eDepthStore;
	SIRRenderLoadOp eStencilLoad;
	SIRRenderStoreOp eStencilStore;
	float fClearDepth;
	uint32_t nClearStencil;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderRenderPassDesc
{
	// Load/store applied by context; attachment count must match the active framebuffer.
	SIRSpan<const SIRRenderColorAttachmentDesc> colors;
	SIRRenderDepthStencilAttachmentDesc depthStencil;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
	SIRRenderRect renderArea{};
	bool bUseRenderArea{};
};

struct SIRRenderTextureRegion
{
	// Rectangular subresource transfer.
	uint32_t nMip;
	uint32_t nX;
	uint32_t nY;
	uint32_t nWidth;
	uint32_t nHeight;
	SIRRenderTextureAspect eAspects;
	uint32_t nBaseLayer{};
	uint32_t nLayerCount{ 1 };
	uint32_t nZ{};
	uint32_t nDepth{ 1 };
};

struct SIRRenderClearTexture
{
	// Exact supported-format clear by native clear or encoded staging upload; reject unsupported aspect/format/write conditions.
	SIRRenderSubresourceRange subresources;
	SIRRenderColorValue color;
	float fDepth;
	uint32_t nStencil;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderSurfaceFormat
{
	// Format of drawable or presentation target; must be confirmed rather than assumed.
	SIRRenderFormat eFormat;
	SIRRenderColorSpace eColorSpace{ SIRRenderColorSpace::Srgb };
};

struct SIRRenderPresentationDesc
{
	// Requested drawable geometry/format validated against platform; width/height can be platform-controlled.
	SIRRenderSurfaceFormat format;
	uint32_t nWidth;
	uint32_t nHeight;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderPresentationSupport
{
	// Surface extent capabilities; report unknown/variable via explicit support fields.
	uint32_t nMinWidth;
	uint32_t nMinHeight;
	uint32_t nMaxWidth;
	uint32_t nMaxHeight;
	uint32_t nCurrentWidth;
	uint32_t nCurrentHeight;
	SIRRenderExtensionFlags eAvailableExtensionClasses; // Group summary only; query exact feature into a typed output node; never write through const pNext.
};

// Every usage is expressed once in the creation descriptor. Device queries validate exact combinations.
constexpr SIRRenderBufferUsage SIR_RENDER_VALID_BUFFER_USAGE = static_cast<SIRRenderBufferUsage>( ( 1U << 17U ) - 1U );
constexpr SIRRenderTextureUsage SIR_RENDER_VALID_TEXTURE_USAGE = static_cast<SIRRenderTextureUsage>( ( ( 1U << 12U ) - 1U ) & ~( 1U << 7U ) );
// Transient read/write mapping is common. Optional map modes must use an era capability.
constexpr SIRRenderMapFlag SIR_RENDER_COMMON_MAP_FLAGS = static_cast<SIRRenderMapFlag>( 3U );
#define SIR_RENDER_DEFINE_FLAG_OPERATORS( Type ) \
	[[nodiscard]] constexpr Type operator|( Type eLeft, Type eRight ) noexcept \
	{ \
		using Underlying = std::underlying_type_t<Type>; \
		return static_cast<Type>( static_cast<Underlying>( eLeft ) | static_cast<Underlying>( eRight ) ); \
	} \
	[[nodiscard]] constexpr Type operator&( Type eLeft, Type eRight ) noexcept \
	{ \
		using Underlying = std::underlying_type_t<Type>; \
		return static_cast<Type>( static_cast<Underlying>( eLeft ) & static_cast<Underlying>( eRight ) ); \
	} \
	[[nodiscard]] constexpr Type operator^( Type eLeft, Type eRight ) noexcept \
	{ \
		using Underlying = std::underlying_type_t<Type>; \
		return static_cast<Type>( static_cast<Underlying>( eLeft ) ^ static_cast<Underlying>( eRight ) ); \
	} \
	[[nodiscard]] constexpr Type operator~( Type eFlags ) noexcept \
	{ \
		using Underlying = std::underlying_type_t<Type>; \
		return static_cast<Type>( static_cast<Underlying>( ~static_cast<Underlying>( eFlags ) ) ); \
	} \
	constexpr Type& operator|=( Type& rLeft, Type eRight ) noexcept \
	{ \
		rLeft = rLeft | eRight; \
		return rLeft; \
	} \
	constexpr Type& operator&=( Type& rLeft, Type eRight ) noexcept \
	{ \
		rLeft = rLeft & eRight; \
		return rLeft; \
	} \
	constexpr Type& operator^=( Type& rLeft, Type eRight ) noexcept \
	{ \
		rLeft = rLeft ^ eRight; \
		return rLeft; \
	}

SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderTextureAspect )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderFormatFeature )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderBufferUsage )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderTextureUsage )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderCPUAccess )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderMapFlag )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRPipelineEraMask )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderIndexTypeMask )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderExtensionFlags )
#undef SIR_RENDER_DEFINE_FLAG_OPERATORS

[[nodiscard]] constexpr SIRPipelineEraMask sirRenderMask( SIRPipelineEra eValue ) noexcept
{
	return eValue <= SIRPipelineEra::FixedFunction ? static_cast<SIRPipelineEraMask>( 1U << static_cast<uint32_t>( eValue ) ) : SIRPipelineEraMask::None;
}

[[nodiscard]] constexpr SIRRenderIndexTypeMask sirRenderMask( SIRRenderIndexType eValue ) noexcept
{
	return eValue < SIRRenderIndexType::None ? static_cast<SIRRenderIndexTypeMask>( 1U << static_cast<uint32_t>( eValue ) ) : SIRRenderIndexTypeMask::None;
}

static_assert( std::is_standard_layout<SIRRenderByteView>::value && std::is_trivially_copyable<SIRRenderByteView>::value, "SIRRenderByteView: value layout" );
static_assert(
	std::is_standard_layout<SIRRenderMutableByteView>::value && std::is_trivially_copyable<SIRRenderMutableByteView>::value,
	"SIRRenderMutableByteView: value layout"
);
static_assert( std::is_standard_layout<SIRRenderVersion>::value && std::is_trivially_copyable<SIRRenderVersion>::value, "SIRRenderVersion: value layout" );
static_assert( std::is_standard_layout<SIRRenderLimits>::value && std::is_trivially_copyable<SIRRenderLimits>::value, "SIRRenderLimits: value layout" );
static_assert(
	std::is_standard_layout<SIRRenderDeviceCapabilities>::value && std::is_trivially_copyable<SIRRenderDeviceCapabilities>::value,
	"SIRRenderDeviceCapabilities: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSampleDesc>::value && std::is_trivially_copyable<SIRRenderSampleDesc>::value,
	"SIRRenderSampleDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderMemoryBudget>::value && std::is_trivially_copyable<SIRRenderMemoryBudget>::value,
	"SIRRenderMemoryBudget: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferRange>::value && std::is_trivially_copyable<SIRRenderBufferRange>::value,
	"SIRRenderBufferRange: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferInitialData>::value && std::is_trivially_copyable<SIRRenderBufferInitialData>::value,
	"SIRRenderBufferInitialData: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureFootprint>::value && std::is_trivially_copyable<SIRRenderTextureFootprint>::value,
	"SIRRenderTextureFootprint: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureSubresourceData>::value && std::is_trivially_copyable<SIRRenderTextureSubresourceData>::value,
	"SIRRenderTextureSubresourceData: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSubresourceRange>::value && std::is_trivially_copyable<SIRRenderSubresourceRange>::value,
	"SIRRenderSubresourceRange: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderMemoryUsage>::value && std::is_trivially_copyable<SIRRenderMemoryUsage>::value,
	"SIRRenderMemoryUsage: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferMemoryInfo>::value && std::is_trivially_copyable<SIRRenderBufferMemoryInfo>::value,
	"SIRRenderBufferMemoryInfo: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureMemoryInfo>::value && std::is_trivially_copyable<SIRRenderTextureMemoryInfo>::value,
	"SIRRenderTextureMemoryInfo: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderVertexBinding>::value && std::is_trivially_copyable<SIRRenderVertexBinding>::value,
	"SIRRenderVertexBinding: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderVertexAttribute>::value && std::is_trivially_copyable<SIRRenderVertexAttribute>::value,
	"SIRRenderVertexAttribute: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderVertexLayout>::value && std::is_trivially_copyable<SIRRenderVertexLayout>::value,
	"SIRRenderVertexLayout: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferDesc>::value && std::is_trivially_copyable<SIRRenderBufferDesc>::value,
	"SIRRenderBufferDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderGlobalBufferDesc>::value && std::is_trivially_copyable<SIRRenderGlobalBufferDesc>::value,
	"SIRRenderGlobalBufferDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureDesc>::value && std::is_trivially_copyable<SIRRenderTextureDesc>::value,
	"SIRRenderTextureDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderFormatSupport>::value && std::is_trivially_copyable<SIRRenderFormatSupport>::value,
	"SIRRenderFormatSupport: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferSupport>::value && std::is_trivially_copyable<SIRRenderBufferSupport>::value,
	"SIRRenderBufferSupport: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureSupport>::value && std::is_trivially_copyable<SIRRenderTextureSupport>::value,
	"SIRRenderTextureSupport: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderMappedTexture>::value && std::is_trivially_copyable<SIRRenderMappedTexture>::value,
	"SIRRenderMappedTexture: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderColorComponents>::value && std::is_trivially_copyable<SIRRenderColorComponents>::value,
	"SIRRenderColorComponents: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderColorValue>::value && std::is_trivially_copyable<SIRRenderColorValue>::value,
	"SIRRenderColorValue: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureFilter>::value && std::is_trivially_copyable<SIRRenderTextureFilter>::value,
	"SIRRenderTextureFilter: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSamplerDesc>::value && std::is_trivially_copyable<SIRRenderSamplerDesc>::value,
	"SIRRenderSamplerDesc: value layout"
);
static_assert( std::is_standard_layout<SIRRenderViewport>::value && std::is_trivially_copyable<SIRRenderViewport>::value, "SIRRenderViewport: value layout" );
static_assert( std::is_standard_layout<SIRRenderRect>::value && std::is_trivially_copyable<SIRRenderRect>::value, "SIRRenderRect: value layout" );
static_assert(
	std::is_standard_layout<SIRRenderStencilFaceState>::value && std::is_trivially_copyable<SIRRenderStencilFaceState>::value,
	"SIRRenderStencilFaceState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderDepthStencilState>::value && std::is_trivially_copyable<SIRRenderDepthStencilState>::value,
	"SIRRenderDepthStencilState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderRasterState>::value && std::is_trivially_copyable<SIRRenderRasterState>::value,
	"SIRRenderRasterState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBlendAttachmentState>::value && std::is_trivially_copyable<SIRRenderBlendAttachmentState>::value,
	"SIRRenderBlendAttachmentState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBlendState>::value && std::is_trivially_copyable<SIRRenderBlendState>::value,
	"SIRRenderBlendState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderGraphicsState>::value && std::is_trivially_copyable<SIRRenderGraphicsState>::value,
	"SIRRenderGraphicsState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTargetLayout>::value && std::is_trivially_copyable<SIRRenderTargetLayout>::value,
	"SIRRenderTargetLayout: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderFramebufferDesc>::value && std::is_trivially_copyable<SIRRenderFramebufferDesc>::value,
	"SIRRenderFramebufferDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderDrawArguments>::value && std::is_trivially_copyable<SIRRenderDrawArguments>::value,
	"SIRRenderDrawArguments: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderDrawIndexedArguments>::value && std::is_trivially_copyable<SIRRenderDrawIndexedArguments>::value,
	"SIRRenderDrawIndexedArguments: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderColorAttachmentDesc>::value && std::is_trivially_copyable<SIRRenderColorAttachmentDesc>::value,
	"SIRRenderColorAttachmentDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderDepthStencilAttachmentDesc>::value && std::is_trivially_copyable<SIRRenderDepthStencilAttachmentDesc>::value,
	"SIRRenderDepthStencilAttachmentDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderRenderPassDesc>::value && std::is_trivially_copyable<SIRRenderRenderPassDesc>::value,
	"SIRRenderRenderPassDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureRegion>::value && std::is_trivially_copyable<SIRRenderTextureRegion>::value,
	"SIRRenderTextureRegion: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderClearTexture>::value && std::is_trivially_copyable<SIRRenderClearTexture>::value,
	"SIRRenderClearTexture: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSurfaceFormat>::value && std::is_trivially_copyable<SIRRenderSurfaceFormat>::value,
	"SIRRenderSurfaceFormat: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderPresentationDesc>::value && std::is_trivially_copyable<SIRRenderPresentationDesc>::value,
	"SIRRenderPresentationDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderPresentationSupport>::value && std::is_trivially_copyable<SIRRenderPresentationSupport>::value,
	"SIRRenderPresentationSupport: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderExtensionHeader>::value && std::is_trivially_copyable<SIRRenderExtensionHeader>::value,
	"SIRRenderExtensionHeader: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderExtensions>::value && std::is_trivially_copyable<SIRRenderExtensions>::value,
	"SIRRenderExtensions: value layout"
);

#endif // __SIR_RENDER_TYPES_H__
