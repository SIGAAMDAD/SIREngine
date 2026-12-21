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

#ifndef __SIR_BVHPAGE_H__
#define __SIR_BVHPAGE_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Math/BVH/SIRBVH.h>
#include <Core/Math/Packing/SIRQuantization.h>

template<uint32_t W>
struct alignas( W * 8 ) SIRBVHQ8Node
{
	static_assert( W == 2 || W == 4 || W == 8 );
	uint8_t szMinX[W], szMaxX[W], szMinY[W], szMaxY[W], szMinZ[W], szMaxZ[W];
	uint16_t szChildren[W];
};

template<uint32_t W>
struct alignas( 4 ) SIRBVHQ16Node
{
	static_assert( W == 2 || W == 4 || W == 8 );
	uint16_t szMinX[W], szMaxX[W], szMinY[W], szMaxY[W], szMinZ[W], szMaxZ[W];
	uint16_t szChildren[W];
};

struct alignas( 4 ) SIRBVHPageHeader
{
	float szOrigin[3], szScale[3];
	uint32_t iNodes, iLinks, iPrimitiveIndices, iMasks, nBytes, iPrimitiveBase;
	uint16_t nNodes, nLinks, nPrimitives, iRoot;
	uint8_t nWidth, nPrecision, nFlags, nVersion, nRootMask, szReserved[3];
};

static_assert(
	sizeof( SIRBVHPageHeader ) == 64 && offsetof( SIRBVHPageHeader, iNodes ) == 24 && offsetof( SIRBVHPageHeader, iRoot ) == 54 &&
	offsetof( SIRBVHPageHeader, nWidth ) == 56
);
static_assert( sizeof( SIRBVHQ8Node<2> ) == 16 && sizeof( SIRBVHQ8Node<4> ) == 32 && sizeof( SIRBVHQ8Node<8> ) == 64 );
static_assert( sizeof( SIRBVHQ16Node<2> ) == 28 && sizeof( SIRBVHQ16Node<4> ) == 56 && sizeof( SIRBVHQ16Node<8> ) == 112 );
constexpr uint16_t SIR_BVH_Q_INVALID = 0xffffu;
constexpr uint32_t SIR_BVH_PAGE_INVALID = UINT32_MAX;

constexpr uint16_t bvhLeafRef( uint32_t i, uint32_t n ) noexcept
{
	return n >= 1 && n <= 4 && i < 4096 && n <= 4096 - i ? uint16_t( 0x8000u | ( ( n - 1 ) << 12 ) | i ) : SIR_BVH_Q_INVALID;
}

constexpr uint16_t bvhNodeRef( uint32_t i ) noexcept
{
	return i < 16384 ? uint16_t( i ) : SIR_BVH_Q_INVALID;
}

constexpr uint16_t bvhExternalRef( uint32_t i ) noexcept
{
	return i < 16384 ? uint16_t( 0x4000u | i ) : SIR_BVH_Q_INVALID;
}

constexpr uint32_t bvhRefType( uint16_t n ) noexcept
{
	return n >> 14;
}

constexpr uint32_t bvhRefIndex( uint16_t n ) noexcept
{
	return n & 0x3fffu;
}

constexpr uint32_t bvhLeafStart( uint16_t n ) noexcept
{
	return n & 0xfffu;
}

constexpr uint32_t bvhLeafCount( uint16_t n ) noexcept
{
	return ( ( n >> 12 ) & 3 ) + 1;
}

struct SIRBVHPageView
{
	const uint8_t *pBytes;
	uint32_t nBytes;
};

struct SIRBVHPagedView
{
	SIRMathRange<const SIRBVHPageView> pages;
	uint32_t iRootPage;
};

struct SIRBVHPagedStorage
{
	SIRMathRange<uint8_t> bytes;
	SIRMathRange<SIRBVHPageView> pages;
	uint32_t iRootPage, nUsedBytes, nUsedPages;
};

struct SIRBVHPackOptions
{
	SIRBVHOptions build;
	uint32_t nPageBytes = 4096;
	uint8_t nWidth = 8, nPrecision = 8, nIndexMode = 0;
	bool bCategoryMasks = false;
};

struct SIRBVHInput
{
	SIRMathRange<const SIRAABB> bounds;
	SIRMathRange<const uint32_t> ids;
	SIRMathRange<const uint8_t> masks;
};

struct SIRBVHPackRequirements
{
	size_t nBytes, nScratchBytes, nAlignment, nScratchAlignment;
	uint32_t nPages;
};

struct SIRBVHPlanView
{
	const void *pData;
	size_t nBytes;
};

struct SIRBVHBuildPlan
{
	SIRBVHPlanView plan;
	SIRBVHPackRequirements requirements;
};

constexpr uint32_t bvhNodeBytes( uint8_t w, uint8_t p ) noexcept
{
	return w * ( p == 8 ? 8u : 14u );
}

constexpr uint32_t bvhAlignBytes( uint32_t n, uint32_t a ) noexcept
{
	return ( n + a - 1 ) & ~( a - 1 );
}

inline bool bvhPageFormat( uint8_t w, uint8_t p, uint8_t f ) noexcept
{
	return ( w == 2 || w == 4 || w == 8 ) && ( p == 8 || p == 16 ) && f < 8 && ( f & 6 ) != 6;
}

// Canonical section offsets. All individual counts are bounded by the reference encoding.
inline bool bvhPageLayout( SIRBVHPageHeader& h ) noexcept
{
	if ( !bvhPageFormat( h.nWidth, h.nPrecision, h.nFlags ) || h.nNodes > 16384 || h.nLinks > 16384 || h.nPrimitives > 4096 ) {
		return false;
	}
	uint32_t i = 64;
	h.iNodes = h.nNodes ? i : 0;
	i += h.nNodes * bvhNodeBytes( h.nWidth, h.nPrecision );
	i = bvhAlignBytes( i, 4 );
	h.iLinks = h.nLinks ? i : 0;
	i += h.nLinks * 4u;
	i = bvhAlignBytes( i, 4 );
	h.iPrimitiveIndices = ( h.nPrimitives && !( h.nFlags & 4 ) ) ? i : 0;
	i += h.nPrimitives * ( ( h.nFlags & 4 ) ? 0u : ( h.nFlags & 2 ) ? 2u : 4u );
	const uint32_t nMasks = ( h.nFlags & 1 ) ? h.nNodes * h.nWidth + h.nPrimitives : 0;
	h.iMasks = nMasks ? i : 0;
	i += nMasks;
	h.nBytes = bvhAlignBytes( i, 64 );
	return true;
}

inline uint32_t readBVHWord( const uint8_t *p, uint32_t n ) noexcept
{
	uint32_t v = 0;
	for ( uint32_t i = 0; i < n; ++i ) {
		v |= uint32_t( p[i] ) << ( 8 * i );
	}
	return v;
}

inline void writeBVHWord( uint8_t *p, uint32_t n, uint32_t v ) noexcept
{
	for ( uint32_t i = 0; i < n; ++i ) {
		p[i] = uint8_t( v >> ( 8 * i ) );
	}
}

inline void writeBVHPageHeader( uint8_t *p, const SIRBVHPageHeader& h ) noexcept
{
	for ( uint32_t i = 0; i < 3; ++i ) {
		writeBVHWord( p + 4 * i, 4, bitCast<uint32_t>( h.szOrigin[i] ) );
		writeBVHWord( p + 12 + 4 * i, 4, bitCast<uint32_t>( h.szScale[i] ) );
	}
	const uint32_t szWords[6] = { h.iNodes, h.iLinks, h.iPrimitiveIndices, h.iMasks, h.nBytes, h.iPrimitiveBase };
	for ( uint32_t i = 0; i < 6; ++i ) {
		writeBVHWord( p + 24 + 4 * i, 4, szWords[i] );
	}
	writeBVHWord( p + 48, 2, h.nNodes );
	writeBVHWord( p + 50, 2, h.nLinks );
	writeBVHWord( p + 52, 2, h.nPrimitives );
	writeBVHWord( p + 54, 2, h.iRoot );
	p[56] = h.nWidth;
	p[57] = h.nPrecision;
	p[58] = h.nFlags;
	p[59] = h.nVersion;
	p[60] = h.nRootMask;
	p[61] = p[62] = p[63] = 0;
}

inline bool bvhLocalRefValid( const SIRBVHPageHeader& h, uint16_t r ) noexcept
{
	switch ( bvhRefType( r ) ) {
		case 0:
			return bvhRefIndex( r ) < h.nNodes;
		case 1:
			return bvhRefIndex( r ) < h.nLinks;
		case 2:
			return bvhLeafStart( r ) + bvhLeafCount( r ) <= h.nPrimitives;
		default:
			return r == SIR_BVH_Q_INVALID;
	}
}

inline bool readBVHPageHeader( SIRBVHPageView v, SIRBVHPageHeader& h ) noexcept
{
	if ( !v.pBytes || v.nBytes < 64 ) {
		return false;
	}
	const uint8_t *p = v.pBytes;
	for ( uint32_t i = 0; i < 3; ++i ) {
		h.szOrigin[i] = bitCast<float>( readBVHWord( p + 4 * i, 4 ) );
		h.szScale[i] = bitCast<float>( readBVHWord( p + 12 + 4 * i, 4 ) );
	}
	h.iNodes = readBVHWord( p + 24, 4 );
	h.iLinks = readBVHWord( p + 28, 4 );
	h.iPrimitiveIndices = readBVHWord( p + 32, 4 );
	h.iMasks = readBVHWord( p + 36, 4 );
	h.nBytes = readBVHWord( p + 40, 4 );
	h.iPrimitiveBase = readBVHWord( p + 44, 4 );
	h.nNodes = uint16_t( readBVHWord( p + 48, 2 ) );
	h.nLinks = uint16_t( readBVHWord( p + 50, 2 ) );
	h.nPrimitives = uint16_t( readBVHWord( p + 52, 2 ) );
	h.iRoot = uint16_t( readBVHWord( p + 54, 2 ) );
	h.nWidth = p[56];
	h.nPrecision = p[57];
	h.nFlags = p[58];
	h.nVersion = p[59];
	h.nRootMask = p[60];
	if ( h.nVersion != 1 || p[61] || p[62] || p[63] ) {
		return false;
	}
	SIRBVHPageHeader expected = h;
	if ( !bvhPageLayout( expected ) || expected.nBytes != h.nBytes || h.nBytes != v.nBytes ) {
		return false;
	}
	if ( expected.iNodes != h.iNodes || expected.iLinks != h.iLinks || expected.iPrimitiveIndices != h.iPrimitiveIndices || expected.iMasks != h.iMasks ) {
		return false;
	}
	if ( ( bvhRefType( h.iRoot ) != 0 && bvhRefType( h.iRoot ) != 2 ) || !bvhLocalRefValid( h, h.iRoot ) ) {
		return false;
	}
	if ( !( h.nFlags & 1 ) && h.nRootMask != 0xff ) {
		return false;
	}
	if ( !( h.nFlags & 6 ) && h.iPrimitiveBase ) {
		return false;
	}
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( !std::isfinite( h.szOrigin[i] ) || !std::isfinite( h.szScale[i] ) || h.szScale[i] <= 0 ) {
			return false;
		}
	}
	return true;
}

inline bool initBVHGrid( const SIRAABB& box, SIRBVHPageHeader& h ) noexcept
{
	const uint32_t nMax = maskBits<uint32_t>( h.nPrecision );
	for ( uint32_t i = 0; i < 3; ++i ) {
		h.szOrigin[i] = box.min[i];
		const double fRange = double( box.max[i] ) - box.min[i];
		int nExponent = 0;
		if ( fRange > 0 ) {
			const double fMantissa = std::frexp( fRange / nMax, &nExponent );
			if ( fMantissa == 0.5 ) {
				--nExponent;
			}
		} else {
			nExponent = -149;
		}
		if ( nExponent < -149 ) {
			nExponent = -149;
		}
		h.szScale[i] = std::ldexp( 1.0f, nExponent );
		while ( decodeQuantized( nMax, h.szOrigin[i], h.szScale[i] ) < box.max[i] ) {
			h.szScale[i] *= 2;
		}
		if ( !std::isfinite( h.szScale[i] ) ) {
			return false;
		}
	}
	return true;
}

inline SIRAABB bvhGridBounds( const SIRBVHPageHeader& h ) noexcept
{
	SIRAABB b{};
	for ( uint32_t i = 0; i < 3; ++i ) {
		b.min[i] = h.szOrigin[i];
		b.max[i] = sirBVHOutward( decodeQuantized( maskBits<uint32_t>( h.nPrecision ), h.szOrigin[i], h.szScale[i] ), true );
	}
	return b;
}

inline bool decodeBVHChild( const uint8_t *p, const SIRBVHPageHeader& h, uint32_t iNode, uint32_t iSlot, SIRAABB& b, uint16_t& rRef ) noexcept
{
	const uint32_t w = h.nWidth, n = h.nPrecision / 8;
	p += h.iNodes + iNode * bvhNodeBytes( h.nWidth, h.nPrecision );
	rRef = uint16_t( readBVHWord( p + 6 * w * n + 2 * iSlot, 2 ) );
	if ( !bvhLocalRefValid( h, rRef ) ) {
		return false;
	}
	if ( rRef == SIR_BVH_Q_INVALID ) {
		return true;
	}
	for ( uint32_t a = 0; a < 3; ++a ) {
		const uint32_t lo = readBVHWord( p + ( ( 2 * a ) * w + iSlot ) * n, n ), hi = readBVHWord( p + ( ( 2 * a + 1 ) * w + iSlot ) * n, n );
		if ( lo > hi ) {
			return false;
		}
		b.min[a] = sirBVHOutward( decodeQuantized( lo, h.szOrigin[a], h.szScale[a] ), false );
		b.max[a] = sirBVHOutward( decodeQuantized( hi, h.szOrigin[a], h.szScale[a] ), true );
	}
	return true;
}

inline bool bvhPrimitiveID( const uint8_t *p, const SIRBVHPageHeader& h, uint32_t i, uint32_t& id ) noexcept
{
	if ( i >= h.nPrimitives ) {
		return false;
	}
	if ( !( h.nFlags & 6 ) ) {
		id = readBVHWord( p + h.iPrimitiveIndices + 4 * i, 4 );
		return true;
	}
	const uint32_t j = ( h.nFlags & 4 ) ? i : readBVHWord( p + h.iPrimitiveIndices + 2 * i, 2 );
	if ( j > UINT32_MAX - h.iPrimitiveBase ) {
		return false;
	}
	id = h.iPrimitiveBase + j;
	return true;
}
#endif
