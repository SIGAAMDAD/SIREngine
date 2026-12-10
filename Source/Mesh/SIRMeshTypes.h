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

#ifndef __SIR_MESH_TYPES_H__
#define __SIR_MESH_TYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRArray.h>
#include "SIRMeshAttributeLOD.h"
#include <Core/Containers/Views/SIRSpan.h>
#include <Core/Math/SIRVec2.h>
#include <Core/Math/SIRVec3.h>
#include <Core/Math/SIRIntegerVectors.h>
#include <cstdint>
#include <cstddef>
#include <cmath>

constexpr uint32_t SIR_MESH_PAGE_BYTES = 64u * 1024u;
constexpr uint32_t SIR_MESH_INVALID_GROUP = std::numeric_limits<uint32_t>::max();
constexpr uint64_t SIR_MESH_INVALID_OFFSET = std::numeric_limits<uint64_t>::max();

// Runtime meshlet identity. The index addresses the global descriptor table;
// the generation rejects references retained after asset unregistration.
struct SIRMeshletID
{
	uint32_t iIndex;
	uint32_t nGeneration;
};

static_assert( sizeof( SIRMeshletID ) == 8, "Global meshlet ID ABI" );

// Logical streams share one asset-relative virtual byte address space.
enum class SIRMeshStream : uint8_t
{
	Position,
	Normal,
	Tangent,
	UV,
	Index,
	Count
};

constexpr uint32_t SIR_MESH_STREAM_COUNT = static_cast<uint32_t>( SIRMeshStream::Count );

// The format is fixed by the cooker for each meshlet, not selected per vertex.
enum class SIRMeshEncoding : uint8_t
{
	None,
	Position8x3,
	Position10x3,
	NormalOct4x2,
	NormalOct8x2,
	NormalOct12x2,
	NormalOct16x2,
	TangentOct8x2Sign,
	UVUNorm4x2,
	UVUNorm12x2,
	UVUNorm16x2,
	UVHalf2,
	UVFloat2,
	Index8
};

constexpr uint32_t SIRMeshEncodingSize( SIRMeshEncoding encoding ) noexcept
{
	switch ( encoding ) {
	case SIRMeshEncoding::Position8x3:
	case SIRMeshEncoding::NormalOct12x2:
	case SIRMeshEncoding::TangentOct8x2Sign:
	case SIRMeshEncoding::UVUNorm12x2:
		return 3;
	case SIRMeshEncoding::Position10x3:
	case SIRMeshEncoding::NormalOct16x2:
	case SIRMeshEncoding::UVUNorm16x2:
	case SIRMeshEncoding::UVHalf2:
		return 4;
	case SIRMeshEncoding::NormalOct8x2:
		return 2;
	case SIRMeshEncoding::NormalOct4x2:
	case SIRMeshEncoding::UVUNorm4x2:
	case SIRMeshEncoding::Index8:
		return 1;
	case SIRMeshEncoding::UVFloat2:
		return 8;
	default:
		return 0;
	}
}

constexpr bool SIRMeshEncodingMatches( SIRMeshStream stream, SIRMeshEncoding encoding ) noexcept
{
	switch ( stream ) {
	case SIRMeshStream::Position:
		return encoding == SIRMeshEncoding::Position8x3 || encoding == SIRMeshEncoding::Position10x3;
	case SIRMeshStream::Normal:
		return encoding == SIRMeshEncoding::None || ( encoding >= SIRMeshEncoding::NormalOct4x2 && encoding <= SIRMeshEncoding::NormalOct16x2 );
	case SIRMeshStream::Tangent:
		return encoding == SIRMeshEncoding::None || encoding == SIRMeshEncoding::TangentOct8x2Sign;
	case SIRMeshStream::UV:
		return encoding == SIRMeshEncoding::None || ( encoding >= SIRMeshEncoding::UVUNorm4x2 && encoding <= SIRMeshEncoding::UVFloat2 );
	case SIRMeshStream::Index:
		return encoding == SIRMeshEncoding::Index8;
	default:
		return false;
	}
}

struct SIRMeshStreamRange
{
	uint32_t nOffset; // dense asset-relative byte offset (not page-aligned)
	uint32_t nSize; // includes only rare record-boundary padding
};

enum class SIRMeshPageCodec : uint8_t
{
	Raw,
	Meshopt,
	Zstd,
	MeshoptZstd
};

struct SIRMeshPageSource
{
	uint64_t nFileOffset; // relative to the containing SIRPack shard
	uint32_t nStoredSize;
	uint32_t nDecodedSize;
	SIRMeshPageCodec eCodec;
	uint8_t szReserved[7];
};

struct SIRMeshlet
{
	// Byte offsets relative to the corresponding SIRMeshStreamRange.
	SIRArray<uint32_t, SIRMeshStream::Count> szOffsets;
	// Integer origin in the common mesh quantization grid.
	SIRiVec3 gridOrigin;
	SIRVec3 center;
	float fRadius;
	uint32_t iGroup;
	uint32_t iRefinedGroup; // INVALID_GROUP for original geometry
	uint32_t iMaterial;
	uint16_t nVertexCount;
	uint16_t nTriangleCount;
	SIRArray<SIRMeshEncoding, SIRMeshStream::Count> szEncodings;
	uint8_t szReserved[3];
};

// Offline LOD groups. Discrete LODs form a single-child chain; cluster LODs
// form binary trees with independently renderable subtrees. Error is in
// object-space units. Parent references always point to coarser geometry.
struct SIRMeshletGroup
{
	SIRVec3 center;
	float fRadius;
	float fError;
	uint32_t iFirstMeshlet;
	uint32_t nMeshletCount;
	uint32_t nDepth;
	uint32_t iRefinedGroup; // first finer child; INVALID for a leaf
	uint32_t iMaterial;
	uint32_t iSecondRefinedGroup = SIR_MESH_INVALID_GROUP; // second finer child for cluster LOD
	uint32_t iParentGroup = SIR_MESH_INVALID_GROUP; // INVALID means a root group
};

struct SIRMeshHeader
{
	SIRArray<SIRMeshStreamRange, SIRMeshStream::Count> szStreams;
	SIRVec3 gridOrigin;
	SIRVec3 gridStep; // shared positive step per axis
	SIRVec2 uvMin;
	SIRVec2 uvMax;
	uint32_t nPageCount;
	uint32_t nMeshletCount;
	uint32_t nGroupCount;
};

// Cooked-on-disk metadata uses asset-local meshlet indices. SIRMeshCache
// converts these to globally unique runtime identities during registration.
struct SIRMeshManifest
{
	SIRMeshHeader meshHeader;
	SIRSpan<const SIRMeshPageSource> spPages;
	SIRSpan<const SIRMeshlet> spMeshlets;
	SIRSpan<const SIRMeshletGroup> spGroups;
	SIRSpan<const SIRMeshletAttributes> spAttributeSets;
	SIRSpan<const uint8_t> spAttributePayload;
	SIRSpan<const uint16_t> spJointPalette;
};

// One entry in the global meshlet table, independent of physical residency.
// meshletSource is a cooked descriptor with asset-relative stream offsets; the
// upload offsets refer to a single densely packed resident meshlet record.
struct SIRCachedMeshlet
{
	SIRMeshlet meshletSource{};
	SIRArray<uint32_t, SIRMeshStream::Count> szUploadOffsets{};
	uint32_t nUploadBytes = 0;
	uint32_t iAssetIndex = std::numeric_limits<uint32_t>::max();
	uint32_t iSourceOrdinal = std::numeric_limits<uint32_t>::max();
	uint32_t iReservedSlot = std::numeric_limits<uint32_t>::max(); // staged or published physical slot
	uint32_t nGeneration = 1;
	bool bRegistered = false;
};

// Physical GPU offsets are computed after a page-table publication.
// The renderer can read the global descriptor using meshletID.iIndex
// and the per-instance transform using its separate instance ID.
struct SIRMeshletBinding
{
	SIRArray<uint64_t, SIRMeshStream::Count> szOffsets{};
	SIRMeshletID meshletID{ std::numeric_limits<uint32_t>::max(), 0 };
	uint32_t iAssetIndex = std::numeric_limits<uint32_t>::max();
	uint32_t iMaterial = std::numeric_limits<uint32_t>::max();
};

// Explicit GPU mirror ABI, independent of SIRVector/SIRArray and native
// C++ descriptor padding. One entry per GLOBAL meshlet index. The shader
// looks up the physical slot in SIRGPUPageTable and adds these relative
// stream offsets to that slot's base byte address.
struct alignas( 16 ) SIRMeshletGPUDescriptor
{
	uint32_t iAssetIndex;
	uint32_t iMaterial;
	uint32_t nVertexCount;
	uint32_t nTriangleCount;
	uint32_t szStreamOffsets[5];
	uint32_t nPackedEncodings;
	SIRiVec3 gridOrigin;
	SIRVec3 center;
	float fRadius;
	uint32_t szReserved[3];
};

// GPU mirror of per-asset decode parameters. Indexed by the global
// descriptor's iAssetIndex, never by an instance transform ID.
struct alignas( 16 ) SIRMeshGPUAssetHeader
{
	SIRVec3 gridOrigin;
	SIRVec3 gridStep;
	SIRVec2 uvMin;
	SIRVec2 uvMax;
	uint32_t szReserved[2];
};

static_assert( sizeof( SIRMeshGPUAssetHeader ) == 48, "GPU asset decode ABI mismatch" );

// Shader-compatible slot table. Split 64-bit offsets for older APIs.
struct SIRMeshletGPUSlot
{
	uint32_t nOffsetLow;
	uint32_t nOffsetHigh;
	uint32_t nSize;
	uint32_t nGeneration;
};

static_assert( sizeof( SIRMeshletGPUDescriptor ) == 80, "GPU meshlet descriptor ABI mismatch" );
static_assert( sizeof( SIRMeshletGPUSlot ) == 16, "GPU physical slot ABI mismatch" );

// One physical suballocation in the RHI-owned global meshlet buffer.
// The slot is independent of the immutable logical meshlet ID.
struct SIRMeshCacheSlot
{
	uint64_t nPhysicalOffset = 0;
	uint32_t nSize = 0;
	uint32_t iMeshletIndex = std::numeric_limits<uint32_t>::max();
};

struct SIRMeshletRequest
{
	SIRMeshletID meshletID;
	uint32_t nPriority;
};

// Attribute tiers are independent virtual resources, not embedded in the
// geometry slot. Physical byte ranges share the same RHI-owned buffer budget.
struct SIRMeshAttributeSlot
{
	uint64_t nPhysicalOffset = 0;
	uint32_t nSize = 0;
	uint32_t iVariantKey = UINT32_MAX;
};

struct SIRMeshAttributeBinding
{
	SIRMeshletID meshletID{ UINT32_MAX, 0 };
	uint64_t nPhysicalOffset = UINT64_MAX;
	uint32_t nSize = 0;
	SIRMeshAttributeEncoding eEncoding = SIRMeshAttributeEncoding::None;
};

// Shader-visible slot layout, with split 64-bit addresses for D3D11/GL.
struct SIRMeshJointPaletteBlock
{
	uint32_t iStart = 0;
	uint32_t nCount = 0;
};

struct SIRMeshAttributeGPUSlot
{
	uint32_t nOffsetLow = 0;
	uint32_t nOffsetHigh = 0;
	uint32_t nSize = 0;
	uint32_t nReserved = 0;
};

// Pack relative to a common grid, so neighboring meshlets can encode the
// same boundary vertex using different integer origins without cracking.
// Returns false when the chosen meshlet bit width cannot represent a position.
inline bool SIRPackMeshPosition( uint8_t ( &bytes )[4], const float ( &position )[3], const SIRMeshHeader& header, const SIRMeshlet& meshlet ) noexcept
{
	const SIRMeshEncoding encoding = meshlet.szEncodings[0];
	if ( encoding != SIRMeshEncoding::Position8x3 && encoding != SIRMeshEncoding::Position10x3 ) {
		return false;
	}
	const uint32_t limit = encoding == SIRMeshEncoding::Position8x3 ? 255 : 1023;
	uint32_t q[3];
	for ( uint32_t axis = 0; axis < 3; ++axis ) {
		if ( !std::isfinite( header.gridStep[axis] ) || header.gridStep[axis] <= 0 ) {
			return false;
		}
		const double grid = std::round( ( double( position[axis] ) - header.gridOrigin[axis] ) / header.gridStep[axis] );
		const double delta = grid - meshlet.gridOrigin[axis];
		if ( !std::isfinite( delta ) || delta < 0 || delta > limit ) {
			return false;
		}
		q[axis] = static_cast<uint32_t>( delta );
	}
	if ( limit == 255 ) {
		bytes[0] = uint8_t( q[0] );
		bytes[1] = uint8_t( q[1] );
		bytes[2] = uint8_t( q[2] );
		bytes[3] = 0;
	} else {
		const uint32_t packed = q[0] | ( q[1] << 10 ) | ( q[2] << 20 );
		for ( uint32_t i = 0; i < 4; ++i ) {
			bytes[i] = uint8_t( packed >> ( i * 8 ) );
		}
	}
	return true;
}

// Caller provides at least 3 or 4 bytes, according to the position encoding.
inline bool SIRDecodeMeshPosition( float ( &position )[3], const uint8_t *pBytes, const SIRMeshHeader& header, const SIRMeshlet& meshlet ) noexcept
{
	const SIRMeshEncoding encoding = meshlet.szEncodings[0];
	if ( !pBytes || ( encoding != SIRMeshEncoding::Position8x3 && encoding != SIRMeshEncoding::Position10x3 ) ) {
		return false;
	}
	uint32_t q[3] = { pBytes[0], pBytes[1], pBytes[2] };
	if ( encoding == SIRMeshEncoding::Position10x3 ) {
		const uint32_t packed = uint32_t( pBytes[0] ) | ( uint32_t( pBytes[1] ) << 8 ) | ( uint32_t( pBytes[2] ) << 16 ) | ( uint32_t( pBytes[3] ) << 24 );
		for ( uint32_t axis = 0; axis < 3; ++axis ) {
			q[axis] = ( packed >> ( axis * 10 ) ) & 1023u;
		}
	}
	for ( uint32_t axis = 0; axis < 3; ++axis ) {
		const int64_t grid = int64_t( meshlet.gridOrigin[axis] ) + q[axis];
		position[axis] = header.gridOrigin[axis] + static_cast<float>( grid ) * header.gridStep[axis];
	}
	return true;
}

static_assert( sizeof( SIRMeshStreamRange ) == 8, "Stream range layout" );
static_assert( sizeof( SIRMeshletGroup ) == 48, "LOD group layout" );

#endif // __SIR_MESH_TYPES_H__
