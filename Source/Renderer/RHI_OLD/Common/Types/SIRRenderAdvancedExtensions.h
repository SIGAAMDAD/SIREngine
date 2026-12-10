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

#ifndef __SIR_RENDER_ADVANCED_EXTENSIONS_H__
#define __SIR_RENDER_ADVANCED_EXTENSIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTypes.h"
#include "SIRRenderCommonExtensions.h"
#include "SIRRenderShaderExtensions.h"

// Optional feature descriptions. Header placement groups the execution model, not a promise of support.
// The exact backend/device/profile combination must implement the declared semantics.

enum class SIRRenderQueueType : uint8_t
{
	Graphics,
	Compute,
	Transfer,
	Present,
	SparseBinding,
	Count
};

enum class SIRRenderQueueTypeMask : uint32_t
{
	None = 0,
	Graphics = 1U << static_cast<uint32_t>( SIRRenderQueueType::Graphics ),
	Compute = 1U << static_cast<uint32_t>( SIRRenderQueueType::Compute ),
	Transfer = 1U << static_cast<uint32_t>( SIRRenderQueueType::Transfer ),
	Present = 1U << static_cast<uint32_t>( SIRRenderQueueType::Present ),
	SparseBinding = 1U << static_cast<uint32_t>( SIRRenderQueueType::SparseBinding )
};

enum class SIRRenderMemoryDomain : uint8_t
{
	Any,
	DeviceLocal,
	HostVisible
};

enum class SIRRenderAllocationMode : uint8_t
{
	Automatic,
	Dedicated,
	Suballocated,
	Sparse
};

enum class SIRRenderSparseBindingKind : uint8_t
{
	TextureTile,
	BufferRange,
	TextureMipTail
};

enum class SIRRenderShadingRateCombiner : uint8_t
{
	Keep,
	Replace,
	MinimumExtent,
	MaximumExtent,
	MultiplyExtent
};

enum class SIRRenderShadingRateCombinerMask : uint32_t
{
	None = 0,
	Keep = 1U << static_cast<uint32_t>( SIRRenderShadingRateCombiner::Keep ),
	Replace = 1U << static_cast<uint32_t>( SIRRenderShadingRateCombiner::Replace ),
	MinimumExtent = 1U << static_cast<uint32_t>( SIRRenderShadingRateCombiner::MinimumExtent ),
	MaximumExtent = 1U << static_cast<uint32_t>( SIRRenderShadingRateCombiner::MaximumExtent ),
	MultiplyExtent = 1U << static_cast<uint32_t>( SIRRenderShadingRateCombiner::MultiplyExtent )
};

enum class SIRRenderPipelineStage : uint64_t
{
	None = 0,

	DrawIndirect = 1ULL << 1,
	VertexInput = 1ULL << 2,
	VertexShader = 1ULL << 3,
	Tessellation = 1ULL << 4,
	GeometryShader = 1ULL << 5,
	FragmentShader = 1ULL << 6,
	EarlyDepthStencil = 1ULL << 7,
	LateDepthStencil = 1ULL << 8,
	ColorOutput = 1ULL << 9,
	ComputeShader = 1ULL << 10,
	Transfer = 1ULL << 11,
	RayTracing = 1ULL << 12,
	AccelerationBuild = 1ULL << 13,
	Host = 1ULL << 14,

	AllGraphics = 1ULL << 16,
	AllCommands = 1ULL << 17,
	TaskShader = 1ULL << 18,
	MeshShader = 1ULL << 19,
	StreamOutput = 1ULL << 20,
	Resolve = 1ULL << 21,
	Conditional = 1ULL << 22,
	ShadingRate = 1ULL << 23
};

enum class SIRRenderAccess : uint64_t
{
	None = 0,
	IndirectRead = 1ULL << 0,
	IndexRead = 1ULL << 1,
	VertexRead = 1ULL << 2,
	UniformRead = 1ULL << 3,
	ShaderSampledRead = 1ULL << 4,
	ShaderStorageRead = 1ULL << 5,
	ShaderStorageWrite = 1ULL << 6,
	ColorAttachmentRead = 1ULL << 7,
	ColorAttachmentWrite = 1ULL << 8,
	DepthStencilRead = 1ULL << 9,
	DepthStencilWrite = 1ULL << 10,
	TransferRead = 1ULL << 11,
	TransferWrite = 1ULL << 12,
	HostRead = 1ULL << 13,
	HostWrite = 1ULL << 14,
	AccelerationRead = 1ULL << 15,
	AccelerationWrite = 1ULL << 16,
	MemoryRead = 1ULL << 17,
	MemoryWrite = 1ULL << 18,
	StreamOutputWrite = 1ULL << 19,
	StreamOutputCounterRead = 1ULL << 20,
	StreamOutputCounterWrite = 1ULL << 21,
	PredicateRead = 1ULL << 22,
	QueryWrite = 1ULL << 23,
	InputAttachmentRead = 1ULL << 24,
	ShadingRateRead = 1ULL << 25,
	Present = 1ULL << 26,
	FeedbackLoopRead = 1ULL << 27
};

enum class SIRRenderBarrierKind : uint8_t
{
	Buffer,
	Texture,
	GlobalMemory
};

enum class SIRRenderTextureLayout : uint8_t
{
	Undefined,
	General,
	ShaderReadOnly,
	ColorAttachment,
	DepthStencilAttachment,
	DepthStencilReadOnly,
	DepthReadStencilWrite,
	DepthWriteStencilRead,
	TransferSource,
	TransferDestination,
	Present,
	FeedbackLoop,
	ShadingRateAttachment,
	InputAttachment
};

enum class SIRRenderOwnershipTransfer : uint8_t
{
	None,
	Release,
	Acquire
};

enum class SIRRenderSynchronizationType : uint8_t
{
	Completion,
	Binary,
	Timeline
};

struct SIRRenderMemoryRequest
{
	// Physical heap/domain/placement facts are not generally observable or enforceable on implicit-memory drivers.
	SIRRenderMemoryDomain eDomain;
	SIRRenderAllocationMode eAllocation;
	uint64_t nMinimumAlignment;
};

struct SIRRenderMemoryRequirements
{
	// Physical heap/domain/placement facts are not generally observable or enforceable on implicit-memory drivers.
	uint64_t nSizeBytes;
	uint64_t nAlignmentBytes;
	bool bRequiresDedicated;
	bool bPrefersDedicated;
	bool bExplicitPlacementSupported;
	bool bSizeKnown;
	bool bAlignmentKnown;
};

struct SIRRenderSparseTextureRequirements
{
	// Native virtual-memory commitment, tile geometry and mip tails require sparse-capable hardware; atlases are a different renderer algorithm.
	uint32_t nTileWidth;
	uint32_t nTileHeight;
	uint32_t nTileDepth;
	uint32_t nFirstMipTail; // Actual first tail level; mip count if none; UINT32_MAX if unknown pre-creation.
	uint64_t nTileSizeBytes; // Zero if the actual physical size is unknown.
	SIRRenderTextureAspect eAspects;
	bool bSingleMipTail;
	uint64_t nMipTailSizeBytes;
	uint64_t nMipTailOffsetBytes;
	uint64_t nMipTailStrideBytes;
	bool bAlignedMipSize;
	bool bNonstandardBlockSize;
	// GL reports commitment geometry, not physical page/tail byte placement.
	bool bTileSizeKnown;
	bool bMipTailByteLayoutKnown;
};

struct SIRRenderSparseBufferRequirements
{
	// Native virtual-memory commitment, tile geometry and mip tails require sparse-capable hardware; atlases are a different renderer algorithm.
	uint64_t nPageSizeBytes;
};

struct SIRRenderSparsePage
{
	// Native virtual-memory commitment, tile geometry and mip tails require sparse-capable hardware; atlases are a different renderer algorithm.
	SIRRenderSparseBindingKind eKind;
	uint32_t nMip;
	uint32_t nLayer;
	uint32_t nTileX;
	uint32_t nTileY;
	uint32_t nTileZ;
	SIRRenderTextureAspect eAspects;
	SIRRenderBufferRange range;
	bool bResident;
};

struct SIRRenderShadingRate
{
	// Optional multisample/shading rate operations; no fixed-function-wide exact fallback. Programmable sample positions remain advanced.
	uint8_t nWidth;
	uint8_t nHeight;
};

struct SIRRenderShadingRateAttachment
{
	// Optional multisample/shading rate operations; no fixed-function-wide exact fallback. Programmable sample positions remain advanced.
	uint32_t nTexelWidth;
	uint32_t nTexelHeight;
};

struct SIRRenderShadingRateState
{
	// Optional multisample/shading rate operations; no fixed-function-wide exact fallback. Programmable sample positions remain advanced.
	SIRRenderShadingRate rate;
	SIRRenderShadingRateCombiner ePrimitiveCombiner;
	SIRRenderShadingRateCombiner eAttachmentCombiner;
};

struct SIRRenderSamplePosition
{
	// Optional multisample/shading rate operations; no fixed-function-wide exact fallback. Programmable sample positions remain advanced.
	float fX;
	float fY;
};

struct SIRRenderSyncScope
{
	// Explicit stage/access/layout/ownership scopes are not universal; common ordered execution is separate.
	SIRRenderPipelineStage eStages;
	SIRRenderAccess eAccess;
};

struct SIRRenderBarrier
{
	// Explicit stage/access/layout/ownership scopes are not universal; common ordered execution is separate.
	SIRRenderBufferRange bufferRange;
	SIRRenderSubresourceRange subresources;
	SIRRenderSyncScope before;
	SIRRenderSyncScope after;
	SIRRenderBarrierKind eKind;
	SIRRenderTextureLayout eBeforeLayout;
	SIRRenderTextureLayout eAfterLayout;
	SIRRenderOwnershipTransfer eOwnership;
	bool bDiscardContents;
};

// Native submission queue support; no fictional queues on immediate devices.
struct SIRRenderQueuesExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Logical supported roles, not a count of independent hardware queues.
	SIRRenderQueueTypeMask eQueues;
};

static_assert( offsetof( SIRRenderQueuesExtension, header ) == 0, "Extension header must be first" );

// Actual native mapping/cache/placement facts; no inference from CPU visibility.
struct SIRRenderNativeMemoryInfoExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Native persistence, coherence, physical locality and atom alignment depend on backend.
	uint64_t nHostFlushAlignment;
	SIRRenderHostMapping eHostMapping;
	bool bDeviceLocal;
	bool bDeviceLocalKnown;
	bool bHostCached;
	bool bHostCachedKnown;
	bool bHostCoherent;
	// Native image mapping and layout are not universally observable.
	bool bLinearHostLayout;
};

static_assert( offsetof( SIRRenderNativeMemoryInfoExtension, header ) == 0, "Extension header must be first" );

// Native persistent/coherent mapping guarantees, not a staging approximation.
struct SIRRenderBufferMappingExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Native long-lived mapping and coherent visibility not generally available.
	SIRRenderHostMapping eHostMapping;
};

static_assert( offsetof( SIRRenderBufferMappingExtension, header ) == 0, "Extension header must be first" );

// Optional explicit allocation policy and alignment; native allocator owns physical backing.
struct SIRRenderMemoryPlacementExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Sparse is logical commitment even without explicit heap placement; other
	// physical placement/domain requirements remain capability-gated.
	SIRRenderMemoryRequest memory;
};

static_assert( offsetof( SIRRenderMemoryPlacementExtension, header ) == 0, "Extension header must be first" );

// Native placement, mapped-memory atom alignment; unsupported facts do not get invented.
struct SIRRenderBufferNativeSupportExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Native physical placement/flush granularity.
	uint64_t nHostFlushAlignment;
	bool bSupportsExplicitPlacement;
};

static_assert( offsetof( SIRRenderBufferNativeSupportExtension, header ) == 0, "Extension header must be first" );

// Optional depth/stencil resolve operations.
struct SIRRenderDepthStencilResolveExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Depth/stencil reduction cannot be inferred from color resolve.
	SIRRenderResolveMode eDepthResolve;
	SIRRenderResolveMode eStencilResolve;
};

static_assert( offsetof( SIRRenderDepthStencilResolveExtension, header ) == 0, "Extension header must be first" );

// Per-sample shading and programmable sample positions.
struct SIRRenderSampleShadingExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Native per-sample shading and programmable sample locations require advanced capabilities.
	float fMinSampleShading;
	bool bSampleShading;
	SIRSpan<const SIRRenderSamplePosition> samplePositions;
};

static_assert( offsetof( SIRRenderSampleShadingExtension, header ) == 0, "Extension header must be first" );
enum class SIRRenderGraphicsSections : uint8_t
{
	None = 0,
	Multisample = 1U << 0,
	Tessellation = 1U << 1,
	Viewports = 1U << 2,
	Restart = 1U << 3,
	ShadingRate = 1U << 4,
};

struct SIRRenderGraphicsStateExtension
{
	SIRRenderExtensionHeader header;
	SIRRenderGraphicsSections eSections;
	// Multisample
	// Optional sample behavior.
	SIRRenderMultisampleState multisample;
	// Tessellation
	// Programmable tessellation only.
	uint32_t nPatchControlPoints;
	// Viewports
	// Shader-indexed viewport routing has no general legacy emulation.
	uint32_t nViewportCount;
	uint32_t nScissorCount;
	// Restart
	// Split CPU-visible indexed stream at restart markers if draw/primitive IDs and strip winding remain equivalent; otherwise native or unsupported.
	uint32_t nPrimitiveRestartIndex;
	bool bPrimitiveRestart;
	// ShadingRate
	// Coarse shading is not equivalent to rendering at lower resolution.
	SIRRenderShadingRateState shadingRate;
};

static_assert( offsetof( SIRRenderGraphicsStateExtension, header ) == 0 );
static_assert( std::is_standard_layout_v<SIRRenderGraphicsStateExtension> && std::is_trivially_copyable_v<SIRRenderGraphicsStateExtension> );

constexpr SIRRenderGraphicsSections operator|( SIRRenderGraphicsSections eLeft, SIRRenderGraphicsSections eRight ) noexcept
{
	return static_cast<SIRRenderGraphicsSections>( static_cast<uint8_t>( eLeft ) | static_cast<uint8_t>( eRight ) );
}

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

SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderPipelineStage )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderAccess )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderQueueTypeMask )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderShadingRateCombinerMask )
#undef SIR_RENDER_DEFINE_FLAG_OPERATORS

[[nodiscard]] constexpr SIRRenderQueueTypeMask sirRenderMask( SIRRenderQueueType eValue ) noexcept
{
	return eValue < SIRRenderQueueType::Count ? static_cast<SIRRenderQueueTypeMask>( 1U << static_cast<uint32_t>( eValue ) ) : SIRRenderQueueTypeMask::None;
}

[[nodiscard]] constexpr SIRRenderShadingRateCombinerMask sirRenderMask( SIRRenderShadingRateCombiner eValue ) noexcept
{
	return eValue <= SIRRenderShadingRateCombiner::MultiplyExtent ? static_cast<SIRRenderShadingRateCombinerMask>( 1U << static_cast<uint32_t>( eValue ) )
																  : SIRRenderShadingRateCombinerMask::None;
}

static_assert(
	std::is_standard_layout<SIRRenderMemoryRequest>::value && std::is_trivially_copyable<SIRRenderMemoryRequest>::value,
	"SIRRenderMemoryRequest: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderMemoryRequirements>::value && std::is_trivially_copyable<SIRRenderMemoryRequirements>::value,
	"SIRRenderMemoryRequirements: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSparseTextureRequirements>::value && std::is_trivially_copyable<SIRRenderSparseTextureRequirements>::value,
	"SIRRenderSparseTextureRequirements: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSparseBufferRequirements>::value && std::is_trivially_copyable<SIRRenderSparseBufferRequirements>::value,
	"SIRRenderSparseBufferRequirements: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSparsePage>::value && std::is_trivially_copyable<SIRRenderSparsePage>::value,
	"SIRRenderSparsePage: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderShadingRate>::value && std::is_trivially_copyable<SIRRenderShadingRate>::value,
	"SIRRenderShadingRate: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderShadingRateAttachment>::value && std::is_trivially_copyable<SIRRenderShadingRateAttachment>::value,
	"SIRRenderShadingRateAttachment: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderShadingRateState>::value && std::is_trivially_copyable<SIRRenderShadingRateState>::value,
	"SIRRenderShadingRateState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSamplePosition>::value && std::is_trivially_copyable<SIRRenderSamplePosition>::value,
	"SIRRenderSamplePosition: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSyncScope>::value && std::is_trivially_copyable<SIRRenderSyncScope>::value,
	"SIRRenderSyncScope: value layout"
);
static_assert( std::is_standard_layout<SIRRenderBarrier>::value && std::is_trivially_copyable<SIRRenderBarrier>::value, "SIRRenderBarrier: value layout" );
static_assert(
	std::is_standard_layout<SIRRenderQueuesExtension>::value && std::is_trivially_copyable<SIRRenderQueuesExtension>::value,
	"SIRRenderQueuesExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderNativeMemoryInfoExtension>::value && std::is_trivially_copyable<SIRRenderNativeMemoryInfoExtension>::value,
	"SIRRenderNativeMemoryInfoExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferMappingExtension>::value && std::is_trivially_copyable<SIRRenderBufferMappingExtension>::value,
	"SIRRenderBufferMappingExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderMemoryPlacementExtension>::value && std::is_trivially_copyable<SIRRenderMemoryPlacementExtension>::value,
	"SIRRenderMemoryPlacementExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderBufferNativeSupportExtension>::value && std::is_trivially_copyable<SIRRenderBufferNativeSupportExtension>::value,
	"SIRRenderBufferNativeSupportExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderDepthStencilResolveExtension>::value && std::is_trivially_copyable<SIRRenderDepthStencilResolveExtension>::value,
	"SIRRenderDepthStencilResolveExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderSampleShadingExtension>::value && std::is_trivially_copyable<SIRRenderSampleShadingExtension>::value,
	"SIRRenderSampleShadingExtension: value layout"
);

#endif // __S_I_R_RENDER_ADVANCED_EXTENSIONS_H__
