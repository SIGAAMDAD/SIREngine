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

#ifndef __SIR_MESH_ATTRIBUTE_LOD_H__
#define __SIR_MESH_ATTRIBUTE_LOD_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRArray.h>

// Attribute samples have independent quality and residency from geometry LOD.
// The existing five base streams remain the independently decoded geometry
// record; cooked attribute variants are addressed by meshlet ID and semantic.
enum class SIRMeshAttributeSemantic : uint8_t
{
	UV0,
	Normal,
	Tangent,
	LightmapUV,
	JointIndices,
	JointWeights,
	Count
};

enum class SIRMeshAttributeQuality : uint8_t
{
	Near,
	Medium,
	Far,
	Count
};

// One semantic/quality choice. Passing the pair together keeps resource
// operations below SIR Engine's four-argument interface limit.
struct SIRMeshAttributeSelection
{
	SIRMeshAttributeSemantic eSemantic;
	SIRMeshAttributeQuality eQuality;
};

constexpr uint32_t SIR_MESH_ATTRIBUTE_SEMANTICS = static_cast<uint32_t>( SIRMeshAttributeSemantic::Count );
constexpr uint32_t SIR_MESH_ATTRIBUTE_QUALITIES = static_cast<uint32_t>( SIRMeshAttributeQuality::Count );

enum class SIRMeshAttributeEncoding : uint8_t
{
	None,
	UV16x2,
	UV12x2,
	UV4x2,
	NormalOct16x2,
	NormalOct12x2,
	NormalOct4x2,
	TangentOct15x16Sign,
	TangentOct11x12Sign,
	TangentOct3x4Sign,
	LightmapUV16x2,
	JointU8x4,
	JointU8x2,
	JointU8x1,
	WeightUNorm8x4,
	WeightUNorm8x2
};

constexpr uint32_t SIRMeshAttributeEncodingBytes( SIRMeshAttributeEncoding eEncoding ) noexcept
{
	switch ( eEncoding ) {
	case SIRMeshAttributeEncoding::UV16x2:
	case SIRMeshAttributeEncoding::NormalOct16x2:
	case SIRMeshAttributeEncoding::TangentOct15x16Sign:
	case SIRMeshAttributeEncoding::LightmapUV16x2:
	case SIRMeshAttributeEncoding::JointU8x4:
	case SIRMeshAttributeEncoding::WeightUNorm8x4:
		return 4;
	case SIRMeshAttributeEncoding::UV12x2:
	case SIRMeshAttributeEncoding::NormalOct12x2:
	case SIRMeshAttributeEncoding::TangentOct11x12Sign:
		return 3;
	case SIRMeshAttributeEncoding::JointU8x2:
	case SIRMeshAttributeEncoding::WeightUNorm8x2:
		return 2;
	case SIRMeshAttributeEncoding::UV4x2:
	case SIRMeshAttributeEncoding::NormalOct4x2:
	case SIRMeshAttributeEncoding::TangentOct3x4Sign:
	case SIRMeshAttributeEncoding::JointU8x1:
		return 1;
	default:
		return 0;
	}
}

// A compact directory: the encoding and length are determined by semantic,
// quality and meshlet vertex count, so only one offset and a residency/source
// presence bit are required for each possible variant (18 * 4 + 4 + 8 = 84B).
constexpr uint32_t SIR_MESH_ATTRIBUTE_VARIANT_COUNT = SIR_MESH_ATTRIBUTE_SEMANTICS * SIR_MESH_ATTRIBUTE_QUALITIES;

constexpr uint32_t SIRMeshAttributeVariantIndex( SIRMeshAttributeSemantic eSemantic, SIRMeshAttributeQuality eQuality ) noexcept
{
	return static_cast<uint32_t>( eSemantic ) * SIR_MESH_ATTRIBUTE_QUALITIES + static_cast<uint32_t>( eQuality );
}

constexpr SIRMeshAttributeEncoding SIRMeshAttributeSelectEncoding( SIRMeshAttributeSemantic eSemantic, SIRMeshAttributeQuality eQuality ) noexcept
{
	const uint32_t iQuality = static_cast<uint32_t>( eQuality );
	switch ( eSemantic ) {
	case SIRMeshAttributeSemantic::UV0:
		return iQuality == 0 ? SIRMeshAttributeEncoding::UV16x2 : ( iQuality == 1 ? SIRMeshAttributeEncoding::UV12x2 : SIRMeshAttributeEncoding::UV4x2 );
	case SIRMeshAttributeSemantic::Normal:
		return iQuality == 0 ? SIRMeshAttributeEncoding::NormalOct16x2
							 : ( iQuality == 1 ? SIRMeshAttributeEncoding::NormalOct12x2 : SIRMeshAttributeEncoding::NormalOct4x2 );
	case SIRMeshAttributeSemantic::Tangent:
		return iQuality == 0 ? SIRMeshAttributeEncoding::TangentOct15x16Sign
							 : ( iQuality == 1 ? SIRMeshAttributeEncoding::TangentOct11x12Sign : SIRMeshAttributeEncoding::TangentOct3x4Sign );
	case SIRMeshAttributeSemantic::LightmapUV:
		return iQuality == 0 ? SIRMeshAttributeEncoding::LightmapUV16x2 : SIRMeshAttributeEncoding::None;
	case SIRMeshAttributeSemantic::JointIndices:
		return iQuality == 0 ? SIRMeshAttributeEncoding::JointU8x4
							 : ( iQuality == 1 ? SIRMeshAttributeEncoding::JointU8x2 : SIRMeshAttributeEncoding::JointU8x1 );
	case SIRMeshAttributeSemantic::JointWeights:
		return iQuality == 0 ? SIRMeshAttributeEncoding::WeightUNorm8x4
							 : ( iQuality == 1 ? SIRMeshAttributeEncoding::WeightUNorm8x2 : SIRMeshAttributeEncoding::None );
	default:
		return SIRMeshAttributeEncoding::None;
	}
}

struct SIRMeshAttributeRange
{
	uint32_t nOffset = 0;
	uint32_t nSize = 0;
	SIRMeshAttributeEncoding eEncoding = SIRMeshAttributeEncoding::None;
};

struct SIRMeshletAttributes
{
	SIRArray<uint32_t, SIR_MESH_ATTRIBUTE_VARIANT_COUNT> szVariantOffsets{};
	uint32_t nAvailableMask = 0;
	uint32_t iJointPaletteOffset = 0; // uint16 units in cooked palette
	uint16_t nJointPaletteCount = 0;
	uint16_t nReserved = 0;

	inline SIRMeshAttributeRange getRange( uint32_t nVertices, SIRMeshAttributeSemantic eSemantic, SIRMeshAttributeQuality eQuality )
	{
		const uint32_t iVariant = SIRMeshAttributeVariantIndex( eSemantic, eQuality );
		if ( iVariant >= SIR_MESH_ATTRIBUTE_VARIANT_COUNT || ( nAvailableMask & ( 1u << iVariant ) ) == 0 ) {
			return {};
		}
		const SIRMeshAttributeEncoding eEncoding = SIRMeshAttributeSelectEncoding( eSemantic, eQuality );
		return { szVariantOffsets[iVariant], nVertices * SIRMeshAttributeEncodingBytes( eEncoding ), eEncoding };
	}
};

static_assert( sizeof( SIRMeshletAttributes ) == 84, "Cold meshlet attribute directory" );

// CPU request. Geometry LOD is independently chosen by the SIRMesh group tree.
struct SIRMeshAttributeRequest
{
	uint32_t iMeshletIndex;
	uint32_t nMeshletGeneration;
	SIRMeshAttributeSemantic eSemantic;
	SIRMeshAttributeQuality eQuality;
};

#endif // __SIR_MESH_ATTRIBUTE_LOD_H__
