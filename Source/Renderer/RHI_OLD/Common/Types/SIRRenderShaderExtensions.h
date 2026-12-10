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

#ifndef __S_I_R_RENDER_PROGRAMMABLE_EXTENSIONS_H__
#define __S_I_R_RENDER_PROGRAMMABLE_EXTENSIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTypes.h"
#include "SIRRenderCommonExtensions.h"

// Optional feature descriptions. Header placement groups the execution model, not a promise of support.
// The exact backend/device/profile combination must implement the declared semantics.

enum class SIRRenderShaderStageMask : uint32_t
{
	None = 0,
	Vertex = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Vertex ),
	Fragment = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Fragment ),
	Geometry = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Geometry ),
	TessellationControl = 1U << static_cast<uint32_t>( SIRRenderShaderStage::TessellationControl ),
	TessellationEvaluation = 1U << static_cast<uint32_t>( SIRRenderShaderStage::TessellationEvaluation ),
	Compute = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Compute ),
	Task = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Task ),
	Mesh = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Mesh ),
	RayGeneration = 1U << static_cast<uint32_t>( SIRRenderShaderStage::RayGeneration ),
	AnyHit = 1U << static_cast<uint32_t>( SIRRenderShaderStage::AnyHit ),
	ClosestHit = 1U << static_cast<uint32_t>( SIRRenderShaderStage::ClosestHit ),
	Miss = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Miss ),
	Intersection = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Intersection ),
	Callable = 1U << static_cast<uint32_t>( SIRRenderShaderStage::Callable )
};

enum class SIRRenderColorValueType : uint8_t
{
	Float,
	SignedInteger,
	UnsignedInteger
};

// Typed integer clear: keep integer bits; never convert through float.
union SIRRenderTypedColorComponents
{
	int32_t szInt[4];
	uint32_t szUInt[4];
};

struct SIRRenderTypedColorValue
{
	SIRRenderTypedColorComponents components;
	SIRRenderColorValueType eType; // SignedInteger or UnsignedInteger; Float invalid here.
};

// Programmable resource and inline constant limits.
struct SIRRenderShaderLimitsExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Shader/compute/indirect limits unavailable on fixed-function baselines.
	uint32_t nMaxUniformBufferBindings;
	uint32_t nMaxStorageBufferBindings;
	uint32_t nMaxStorageImageBindings;
	uint32_t nMaxInlineConstantBytes;
	uint64_t nMaxUniformBufferRange;
	uint64_t nMaxStorageBufferRange;
	uint32_t nMaxDrawIndirectCount;
	uint32_t nMaxComputeInvocations;
	uint32_t nMaxComputeGroups[3];
	uint32_t nMaxComputeWorkgroup[3];
	uint32_t nMaxComputeSharedBytes;
};

static_assert( offsetof( SIRRenderShaderLimitsExtension, header ) == 0, "Extension header must be first" );

// Shader-stage support, independent of era label.
struct SIRRenderShaderStagesExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Programmable stages do not exist on GL1.x/D3D7.
	SIRRenderShaderStageMask eShaderStages;
};

static_assert( offsetof( SIRRenderShaderStagesExtension, header ) == 0, "Extension header must be first" );

// Structured record stride, where native creation requires a stride.
struct SIRRenderStructuredBufferExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	// Structured shader storage requires programmable access.
	uint32_t nStructureStrideBytes;
};

static_assert( offsetof( SIRRenderStructuredBufferExtension, header ) == 0, "Extension header must be first" );

// Exact signed/unsigned clear values for integer targets. Base float clear is ignored only when this extension is present.
struct SIRRenderTypedColorExtension
{
	SIRRenderExtensionHeader header; // First member; exact type and byte size required.
	SIRRenderTypedColorValue typedColor;
};

static_assert( offsetof( SIRRenderTypedColorExtension, header ) == 0, "Extension header must be first" );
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

SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderShaderStageMask )
#undef SIR_RENDER_DEFINE_FLAG_OPERATORS

[[nodiscard]] constexpr SIRRenderShaderStageMask sirRenderMask( SIRRenderShaderStage eValue ) noexcept
{
	return eValue < SIRRenderShaderStage::Count ? static_cast<SIRRenderShaderStageMask>( 1U << static_cast<uint32_t>( eValue ) )
												: SIRRenderShaderStageMask::None;
}

static_assert(
	std::is_standard_layout<SIRRenderShaderLimitsExtension>::value && std::is_trivially_copyable<SIRRenderShaderLimitsExtension>::value,
	"SIRRenderShaderLimitsExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderShaderStagesExtension>::value && std::is_trivially_copyable<SIRRenderShaderStagesExtension>::value,
	"SIRRenderShaderStagesExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderStructuredBufferExtension>::value && std::is_trivially_copyable<SIRRenderStructuredBufferExtension>::value,
	"SIRRenderStructuredBufferExtension: value layout"
);
static_assert(
	std::is_standard_layout<SIRRenderTypedColorExtension>::value && std::is_trivially_copyable<SIRRenderTypedColorExtension>::value,
	"SIRRenderTypedColorExtension: value layout"
);

#endif // __S_I_R_RENDER_PROGRAMMABLE_EXTENSIONS_H__
