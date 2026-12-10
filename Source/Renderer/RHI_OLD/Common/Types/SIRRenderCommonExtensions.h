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

#ifndef __SIR_RENDER_COMMON_EXTENSIONS_H__
#define __SIR_RENDER_COMMON_EXTENSIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTypes.h"

// Optional feature descriptions. Header placement groups the execution model, not a promise of support.
// The exact backend/device/profile combination must implement the declared semantics.

enum class SIRRenderReductionMode : uint8_t
{
	WeightedAverage,
	Minimum,
	Maximum
};

enum class SIRRenderTextureViewDimension : uint8_t
{
	Inherit,
	Texture1D,
	Texture1DArray,
	Texture2D,
	Texture2DArray,
	Texture3D,
	Cube,
	CubeArray,
	Texture2DMS,
	Texture2DMSArray
};

enum class SIRRenderTextureSwizzle : uint8_t
{
	Identity,
	Zero,
	One,
	Red,
	Green,
	Blue,
	Alpha
};

enum class SIRRenderLogicOp : uint8_t
{
	Clear,
	And,
	AndReverse,
	Copy,
	AndInverted,
	NoOp,
	Xor,
	Or,
	Nor,
	Equivalent,
	Invert,
	OrReverse,
	CopyInverted,
	OrInverted,
	Nand,
	Set
};

enum class SIRRenderResolveMode : uint8_t
{
	None,
	Average,
	Minimum,
	Maximum,
	SampleZero
};

struct SIRRenderTextureCopy
{
	SIRRenderTextureRegion source;
	SIRRenderTextureRegion destination;
};

struct SIRRenderBufferTextureCopy
{
	SIRRenderTextureFootprint buffer;
	SIRRenderTextureRegion texture;
};

struct SIRRenderTextureBlit
{
	SIRRenderTextureRegion source;
	SIRRenderTextureRegion destination;
	SIRRenderFilter eFilter;
};

struct SIRRenderTextureResolve
{
	SIRRenderTextureRegion source;
	SIRRenderTextureRegion destination;
	SIRRenderResolveMode eMode;
};

enum class SIRRenderQueryStatistic : uint64_t
{
	None = 0,
	InputVertices = 1ULL << 0,
	InputPrimitives = 1ULL << 1,
	VertexInvocations = 1ULL << 2,
	GeometryInvocations = 1ULL << 3,
	GeometryPrimitives = 1ULL << 4,
	ClippingInvocations = 1ULL << 5,
	ClippingPrimitives = 1ULL << 6,
	FragmentInvocations = 1ULL << 7,
	TessellationControlPatches = 1ULL << 8,
	TessellationEvaluationInvocations = 1ULL << 9,
	ComputeInvocations = 1ULL << 10
};

enum class SIRRenderPresentMode : uint8_t
{
	Fifo,
	Immediate,
	Mailbox,
	FIFORelaxed
};

enum class SIRRenderPresentModeMask : uint32_t
{
	None = 0,
	Fifo = 1U << static_cast<uint32_t>( SIRRenderPresentMode::Fifo ),
	Immediate = 1U << static_cast<uint32_t>( SIRRenderPresentMode::Immediate ),
	Mailbox = 1U << static_cast<uint32_t>( SIRRenderPresentMode::Mailbox ),
	FIFORelaxed = 1U << static_cast<uint32_t>( SIRRenderPresentMode::FIFORelaxed )
};

enum class SIRRenderBackbufferBehavior : uint8_t
{
	DontCare,
	Discard,
	Preserve
};

enum class SIRRenderBackbufferBehaviorMask : uint32_t
{
	None = 0,
	DontCare = 1U << static_cast<uint32_t>( SIRRenderBackbufferBehavior::DontCare ),
	Discard = 1U << static_cast<uint32_t>( SIRRenderBackbufferBehavior::Discard ),
	Preserve = 1U << static_cast<uint32_t>( SIRRenderBackbufferBehavior::Preserve )
};

struct SIRRenderTextureViewDesc
{
	// Arbitrary sampled/attachment view reinterpretation not universal; subresource selectors remain common for transfers, full image binding requires no view.
	SIRRenderSubresourceRange subresources;
	SIRRenderTextureUsage eUsage;
	SIRRenderTextureViewDimension eDimension;
	SIRRenderFormat eFormat;
	SIRRenderTextureSwizzle szSwizzle[4];
	uint32_t nFirstDepthSlice;
	uint32_t nDepthSliceCount;
};

struct SIRRenderMultisampleState
{
	// Multisample state lives in common optional header; exact sample masks are capability-gated.
	SIRRenderSampleDesc samples;
	bool bRasterizationEnabled;
	uint64_t nSampleMask;
	SIRRenderExtensions extensions; // Borrowed; flags and chain must match exactly.
};

struct SIRRenderQueryPoolDesc
{
	// Actual hardware query counters/readiness not universally exposed; software timestamps do not equal GPU timestamps.
	SIRRenderQueryType eType;
	uint32_t nQueryCount;
	SIRRenderQueryStatistic eStatistics;
};

struct SIRRenderQueryResultsDesc
{
	// Actual hardware query counters/readiness not universally exposed; software timestamps do not equal GPU timestamps.
	uint32_t nFirstQuery;
	uint32_t nQueryCount;
	uint64_t nDestinationOffsetBytes;
	uint64_t nStrideBytes;
	bool bWait;
	bool bIncludeAvailability;
	uint64_t nDestinationSizeBytes;
	bool b64Bit;
};

// Optional shape/attachment limits. Zero means unavailable, never an assumed minimum.
struct SIRRenderTextureLimitsExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Optional dimensions, simultaneous target/state counts and filtering.
	uint32_t nMaxTexture1D;
	uint32_t nMaxTexture3D;
	uint32_t nMaxCubeDimension;
	uint32_t nMaxTextureLayers;
	uint32_t nMaxColorAttachments;
	uint32_t nMaxViewports;
	uint32_t nMaxFramebufferLayers;
	uint32_t nMaxSamplerBindings;
	float fMaxAnisotropy;
};

static_assert( offsetof( SIRRenderTextureLimitsExtension, header ) == 0, "Extension header must be first" );

// Optional supported sample count/quality information.
struct SIRRenderFormatSamplesExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Native sample configuration capability.
	uint64_t nSampleCountMask;
	bool bNonMaskableSamples;
	// Optional sample capabilities.
	uint32_t nSampleQualityLevels;
};

static_assert( offsetof( SIRRenderFormatSamplesExtension, header ) == 0, "Extension header must be first" );

// Optional block depth of volume/compressed formats.
struct SIRRenderFormatVolumeExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Optional 3D block extent; base depth is one.
	uint8_t nBlockDepth;
};

static_assert( offsetof( SIRRenderFormatVolumeExtension, header ) == 0, "Extension header must be first" );

// Optional volume and layer limits.
struct SIRRenderTextureShapeSupportExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Optional resource shapes.
	uint32_t nMaxDepth;
	uint32_t nMaxLayers;
};

static_assert( offsetof( SIRRenderTextureShapeSupportExtension, header ) == 0, "Extension header must be first" );

// Optional multisample color resolve.
struct SIRRenderColorResolveExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Arbitrary resolve modes and multisample sources require capable backend.
	SIRRenderResolveMode eResolve;
};

static_assert( offsetof( SIRRenderColorResolveExtension, header ) == 0, "Extension header must be first" );

// Optional read-only attachment aspect use; distinct from disabling writes in pipeline.
struct SIRRenderReadOnlyDepthStencilExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Read-only attachment feedback/aliasing semantics cannot be guaranteed on legacy APIs.
	bool bDepthReadOnly;
	bool bStencilReadOnly;
};

static_assert( offsetof( SIRRenderReadOnlyDepthStencilExtension, header ) == 0, "Extension header must be first" );

// Native presentation image count, acquire/release and usage support.
struct SIRRenderPresentationImageSupportExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Platform/native image chain metadata optional.
	bool bImageCountKnown;
	bool bSupportsExplicitAcquisition;
	bool bSupportsAbandon;
	bool bSupportsSingleBufferedDrawable;
	uint32_t nMinImageCount;
	uint32_t nMaxImageCount;
	SIRRenderTextureUsage eSupportedUsage;
};

static_assert( offsetof( SIRRenderPresentationImageSupportExtension, header ) == 0, "Extension header must be first" );

// Native scheduling and preservation capability.
struct SIRRenderPresentationModeSupportExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Actual platform-specific presentation modes.
	SIRRenderPresentModeMask eSupportedPresentModes;
	SIRRenderBackbufferBehaviorMask eSupportedBackbufferBehaviors;
	bool bSupportsTearing;
};

static_assert( offsetof( SIRRenderPresentationModeSupportExtension, header ) == 0, "Extension header must be first" );

enum class SIRRenderSamplerSections : uint8_t
{
	None = 0,
	Reduction = 1U << 2
};

struct SIRRenderSamplerStateExtension
{
	SIRRenderExtensionHeader header;
	SIRRenderSamplerSections eSections;
	SIRRenderReductionMode eReduction;
	bool bUnnormalizedCoordinates;
};

static_assert( offsetof( SIRRenderSamplerStateExtension, header ) == 0 );
static_assert( std::is_standard_layout_v<SIRRenderSamplerStateExtension> && std::is_trivially_copyable_v<SIRRenderSamplerStateExtension> );

constexpr SIRRenderSamplerSections operator|( SIRRenderSamplerSections eLeft, SIRRenderSamplerSections eRight ) noexcept
{
	return static_cast<SIRRenderSamplerSections>( static_cast<uint8_t>( eLeft ) | static_cast<uint8_t>( eRight ) );
}

enum class SIRRenderRasterSections : uint8_t
{
	None = 0,
	Raster = 1U << 0,
	Advanced = 1U << 1,
};

struct SIRRenderRasterStateExtension
{
	SIRRenderExtensionHeader header;
	SIRRenderRasterSections eSections;
	float fLineWidth;
	bool bDither;
	bool bLineSmooth;
	bool bPointSmooth;
	float fDepthBiasClamp;
	bool bDepthClamp;
	bool bConservative;
	bool bRasterizerDiscard;
};

static_assert( offsetof( SIRRenderRasterStateExtension, header ) == 0 );
static_assert( std::is_standard_layout_v<SIRRenderRasterStateExtension> && std::is_trivially_copyable_v<SIRRenderRasterStateExtension> );

constexpr SIRRenderRasterSections operator|( SIRRenderRasterSections eLeft, SIRRenderRasterSections eRight ) noexcept
{
	return static_cast<SIRRenderRasterSections>( static_cast<uint8_t>( eLeft ) | static_cast<uint8_t>( eRight ) );
}

enum class SIRRenderDepthStencilSections : uint8_t
{
	None = 0,
	DepthBounds = 1U << 1
};

struct SIRRenderDepthStencilStateExtension
{
	SIRRenderExtensionHeader header;
	SIRRenderDepthStencilSections eSections;
	float fMinDepthBounds;
	float fMaxDepthBounds;
	bool bDepthBounds;
};

static_assert( offsetof( SIRRenderDepthStencilStateExtension, header ) == 0 );
static_assert( std::is_standard_layout_v<SIRRenderDepthStencilStateExtension> && std::is_trivially_copyable_v<SIRRenderDepthStencilStateExtension> );

constexpr SIRRenderDepthStencilSections operator|( SIRRenderDepthStencilSections eLeft, SIRRenderDepthStencilSections eRight ) noexcept
{
	return static_cast<SIRRenderDepthStencilSections>( static_cast<uint8_t>( eLeft ) | static_cast<uint8_t>( eRight ) );
}

enum class SIRRenderBlendSections : uint8_t
{
	None = 0,
	Constants = 1U << 0,
	Coverage = 1U << 1,
};

struct SIRRenderBlendStateExtension
{
	SIRRenderExtensionHeader header;
	SIRRenderBlendSections eSections;
	// Constants
	// Constant factors and logic operations are not generally available or exact.
	float szConstants[4];
	SIRRenderLogicOp eLogicOp;
	bool bLogicOp;
	// Coverage
	// Sample coverage and independent MRT blend need native equivalent.
	bool bAlphaToCoverage;
	bool bAlphaToOne;
	bool bIndependentBlend;
};

static_assert( offsetof( SIRRenderBlendStateExtension, header ) == 0 );
static_assert( std::is_standard_layout_v<SIRRenderBlendStateExtension> && std::is_trivially_copyable_v<SIRRenderBlendStateExtension> );

constexpr SIRRenderBlendSections operator|( SIRRenderBlendSections eLeft, SIRRenderBlendSections eRight ) noexcept
{
	return static_cast<SIRRenderBlendSections>( static_cast<uint8_t>( eLeft ) | static_cast<uint8_t>( eRight ) );
}

enum class SIRRenderPresentationSections : uint8_t
{
	None = 0,
	Scheduling = 1U << 0,
	Images = 1U << 1,
};

struct SIRRenderPresentationStateExtension
{
	SIRRenderExtensionHeader header;
	SIRRenderPresentationSections eSections;
	// Scheduling
	// Timing, tearing and preserved image identity are platform capabilities.
	SIRRenderPresentMode ePresentMode;
	SIRRenderBackbufferBehavior eBackbufferBehavior;
	bool bAllowTearing;
	// Images
	// Default framebuffer is not an enumerable image chain; offscreen resolve may emulate rendering but not image acquisition.
	uint32_t nImageCount;
	SIRRenderTextureUsage eUsage;
	SIRRenderSampleDesc samples;
};

static_assert( offsetof( SIRRenderPresentationStateExtension, header ) == 0 );
static_assert( std::is_standard_layout_v<SIRRenderPresentationStateExtension> && std::is_trivially_copyable_v<SIRRenderPresentationStateExtension> );

constexpr SIRRenderPresentationSections operator|( SIRRenderPresentationSections eLeft, SIRRenderPresentationSections eRight ) noexcept
{
	return static_cast<SIRRenderPresentationSections>( static_cast<uint8_t>( eLeft ) | static_cast<uint8_t>( eRight ) );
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

SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderQueryStatistic )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderPresentModeMask )
SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderBackbufferBehaviorMask )
#undef SIR_RENDER_DEFINE_FLAG_OPERATORS

[[nodiscard]] constexpr SIRRenderPresentModeMask sirRenderMask( SIRRenderPresentMode eValue ) noexcept
{
	return eValue <= SIRRenderPresentMode::FIFORelaxed ? static_cast<SIRRenderPresentModeMask>( 1U << static_cast<uint32_t>( eValue ) )
													   : SIRRenderPresentModeMask::None;
}

[[nodiscard]] constexpr SIRRenderBackbufferBehaviorMask sirRenderMask( SIRRenderBackbufferBehavior eValue ) noexcept
{
	return eValue <= SIRRenderBackbufferBehavior::Preserve ? static_cast<SIRRenderBackbufferBehaviorMask>( 1U << static_cast<uint32_t>( eValue ) )
														   : SIRRenderBackbufferBehaviorMask::None;
}

static_assert(
	std::is_standard_layout<SIRRenderTextureViewDesc>::value && std::is_trivially_copyable<SIRRenderTextureViewDesc>::value,
	"SIRRenderTextureViewDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderMultisampleState>::value && std::is_trivially_copyable<SIRRenderMultisampleState>::value,
	"SIRRenderMultisampleState: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderQueryPoolDesc>::value && std::is_trivially_copyable<SIRRenderQueryPoolDesc>::value,
	"SIRRenderQueryPoolDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderQueryResultsDesc>::value && std::is_trivially_copyable<SIRRenderQueryResultsDesc>::value,
	"SIRRenderQueryResultsDesc: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureLimitsExtension>::value && std::is_trivially_copyable<SIRRenderTextureLimitsExtension>::value,
	"SIRRenderTextureLimitsExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderFormatSamplesExtension>::value && std::is_trivially_copyable<SIRRenderFormatSamplesExtension>::value,
	"SIRRenderFormatSamplesExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderFormatVolumeExtension>::value && std::is_trivially_copyable<SIRRenderFormatVolumeExtension>::value,
	"SIRRenderFormatVolumeExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTextureShapeSupportExtension>::value && std::is_trivially_copyable<SIRRenderTextureShapeSupportExtension>::value,
	"SIRRenderTextureShapeSupportExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderColorResolveExtension>::value && std::is_trivially_copyable<SIRRenderColorResolveExtension>::value,
	"SIRRenderColorResolveExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderReadOnlyDepthStencilExtension>::value && std::is_trivially_copyable<SIRRenderReadOnlyDepthStencilExtension>::value,
	"SIRRenderReadOnlyDepthStencilExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderPresentationImageSupportExtension>::value && std::is_trivially_copyable<SIRRenderPresentationImageSupportExtension>::value,
	"SIRRenderPresentationImageSupportExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderPresentationModeSupportExtension>::value && std::is_trivially_copyable<SIRRenderPresentationModeSupportExtension>::value,
	"SIRRenderPresentationModeSupportExtension: value layout"
);

#endif // __SIR_RENDER_COMMON_EXTENSIONS_H__
