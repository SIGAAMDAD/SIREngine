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

#ifndef __SIR_BVH_H__
#define __SIR_BVH_H__

#include <Core/SIRPCH.h>
#include <cmath>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Math/Geometry/SIRIntersection.h>

template<typename T>
struct SIRMathRange
{
	T *pData;
	uint32_t nCount;
};

struct SIRMathScratch
{
	void *pData;
	size_t nBytes;
};

struct SIRBVHLeaf
{
	uint32_t iFirstPrimitive;
	uint32_t nPrimitives;
};

struct SIRBVHOptions
{
	uint32_t nMaxLeafPrimitives = 4;
	uint32_t nMaxDepth = 32;
};

enum class SIRBVHStatus : uint8_t
{
	Success,
	InvalidInput,
	Overflow,
	InsufficientStorage,
	InsufficientScratch,
	DepthLimit,
	InvalidTree,
	OutputTooSmall,
	GridOverflow,
	RebuildRequired,
	Incomplete
};

struct SIRBVHRequirements
{
	uint32_t nNodes;
	uint32_t nLeaves;
	uint32_t nPrimitiveIndices;
	size_t nScratchBytes;
	size_t nScratchAlignment;
};

struct SIRBVHRayQuery
{
	const SIRRay *pRay{};
	SIRRayInterval interval{};
};

struct SIRBVHQueryResult
{
	SIRBVHStatus eStatus;
	uint32_t nWritten;
	uint32_t nRequired;
};

struct SIRBVHQueryBuffers
{
	SIRMathRange<uint32_t> output;
	SIRMathRange<uint32_t> stack;
};

// Metadata has one root bound, explicit empty/root reference and used counts.
struct SIRBVHMetadata
{
	float szRootMin[3], szRootMax[3];
	uint32_t iRoot, nNodes, nLeaves, nPrimitiveIndices, nDepth;
}; // empty: invalid root, zero counts, zeroed bound arrays; depth counts internals

template<typename TNode>
struct SIRBVHStorage
{
	SIRMathRange<TNode> nodes;
	SIRMathRange<SIRBVHLeaf> leaves;
	SIRMathRange<uint32_t> primitiveIndices;
	SIRBVHMetadata *pMetadata;
};

template<typename TNode>
struct SIRBVHView
{
	SIRMathRange<const TNode> nodes;
	SIRMathRange<const SIRBVHLeaf> leaves;
	SIRMathRange<const uint32_t> primitiveIndices;
	const SIRBVHMetadata *pMetadata;
};

using SIRBVH2 = SIRBVHView<SIRBVH2Node>;
using SIRBVH4 = SIRBVHView<SIRBVH4Node>;
using SIRBVH8 = SIRBVHView<SIRBVH8Node>;

constexpr bool sirBVHIsLeaf( uint32_t ref ) noexcept
{
	return ref != SIR_BVH_INVALID_REF && ( ref & SIR_BVH_LEAF_BIT ) != 0;
}

template<typename T>
SIRBVHView<T> sirGetBVHView( const SIRBVHStorage<T>& s ) noexcept
{
	if ( !s.pMetadata ) {
		return {};
	}
	const SIRBVHMetadata& m = *s.pMetadata;
	return {
		{ s.nodes.pData, sirMin( m.nNodes, s.nodes.nCount ) },
		{ s.leaves.pData, sirMin( m.nLeaves, s.leaves.nCount ) },
		{ s.primitiveIndices.pData, sirMin( m.nPrimitiveIndices, s.primitiveIndices.nCount ) },
		s.pMetadata
	};
}

template<typename T>
bool sirBVHRangeValid( SIRMathRange<T> v, uint32_t n ) noexcept
{
	return v.nCount >= n && ( n == 0 || v.pData != nullptr );
}

SIR_FORCEINLINE SIRAABB sirBVHRootBounds( const SIRBVHMetadata& m ) noexcept
{
	return { sirLoad<SIRVec3>( m.szRootMin ), sirLoad<SIRVec3>( m.szRootMax ) };
}

SIR_FORCEINLINE void sirBVHSetRootBounds( SIRBVHMetadata& m, const SIRAABB& b ) noexcept
{
	sirStore( m.szRootMin, b.min );
	sirStore( m.szRootMax, b.max );
}

SIR_FORCEINLINE bool sirBVHEncodeAxis( float lo, float hi, float& c, float& e ) noexcept
{
	c = float( ( double( lo ) + hi ) * 0.5 );
	const double d = std::fmax( double( c ) - lo, double( hi ) - c );
	e = float( d );
	if ( double( e ) < d ) {
		e = std::nextafter( e, std::numeric_limits<float>::infinity() );
	}
	return std::isfinite( c ) && std::isfinite( e );
}

template<typename T>
bool sirBVHSetChild( T& n, uint32_t i, uint32_t ref, const SIRAABB& b ) noexcept
{
	n.szChildIndices[i] = ref;
	return sirBVHEncodeAxis( b.min.x, b.max.x, n.bounds.szCenterX[i], n.bounds.szExtentX[i] ) &&
		sirBVHEncodeAxis( b.min.y, b.max.y, n.bounds.szCenterY[i], n.bounds.szExtentY[i] ) &&
		sirBVHEncodeAxis( b.min.z, b.max.z, n.bounds.szCenterZ[i], n.bounds.szExtentZ[i] );
}

SIR_FORCEINLINE float sirBVHOutward( double x, bool up ) noexcept
{
	const double max = FLT_MAX;
	if ( x > max ) {
		return float( max );
	}
	if ( x < -max ) {
		return float( -max );
	}
	float f = float( x );
	if ( up ? double( f ) < x : double( f ) > x ) {
		f = std::nextafter( f, up ? INFINITY : -INFINITY );
	}
	return f;
}

template<typename T>
SIRAABB sirBVHChildBounds( const T& n, uint32_t i ) noexcept
{
	const double x = n.bounds.szCenterX[i];
	const double y = n.bounds.szCenterY[i];
	const double z = n.bounds.szCenterZ[i];
	const double a = n.bounds.szExtentX[i];
	const double b = n.bounds.szExtentY[i];
	const double c = n.bounds.szExtentZ[i];
	return {
		SIRVec3( sirBVHOutward( x - a, false ), sirBVHOutward( y - b, false ), sirBVHOutward( z - c, false ) ),
		SIRVec3( sirBVHOutward( x + a, true ), sirBVHOutward( y + b, true ), sirBVHOutward( z + c, true ) )
	};
}

#endif
