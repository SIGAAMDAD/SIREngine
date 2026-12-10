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

#ifndef __SIR_RENDER_COMMON_TYPES_H__
#define __SIR_RENDER_COMMON_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#include <type_traits>

struct SIRRenderBufferRange
{
	// Byte range relative to the logical buffer, not its native backing allocation.
	uint64_t nOffsetBytes;
	uint64_t nSizeBytes;

	constexpr bool fits( uint64_t nCapacity ) const noexcept
	{
		return nOffsetBytes <= nCapacity && nSizeBytes <= nCapacity - nOffsetBytes;
	}
};

enum class SIRRenderQueryType : uint8_t
{
	Timestamp,
	Occlusion,
	PipelineStatistics,
	Event,
	OcclusionPredicate,
	TimestampDisjoint,
	StreamOutputStatistics,
	AccelerationCompactedSize
};

enum class SIRRenderColorWriteMask : uint8_t
{
	None = 0,
	Red = 1U << 0,
	Green = 1U << 1,
	Blue = 1U << 2,
	Alpha = 1U << 3,
	All = 0x0FU
};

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

SIR_RENDER_DEFINE_FLAG_OPERATORS( SIRRenderColorWriteMask )
#undef SIR_RENDER_DEFINE_FLAG_OPERATORS

#endif // __SIR_RENDER_COMMON_TYPES_H__
