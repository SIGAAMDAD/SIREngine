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

#ifndef __SIR_BVH_BUILDER_H__
#define __SIR_BVH_BUILDER_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRBVH.h"

struct SIRBVHBinaryBuildNode
{
	SIRAABB box{};
	uint32_t nFirst{};
	uint32_t nCount{};
	uint32_t nLeft{};
	uint32_t nRight{};
};

struct SIRBVHBuildBin
{
	SIRAABB box;
	uint32_t nCount{};
};

struct SIRBVHBuildState
{
	const SIRAABB *bounds;
	uint32_t *ids;
	uint32_t *temp;
	SIRBVHBinaryBuildNode *nodes;
	uint32_t used = 0;
	SIRBVHOptions options;
};

// Double precision keeps centroid ranges and SAH scores finite for float AABBs.
struct SIRBVHSplit
{
	uint32_t axis = 0, bin = 0;
	double lo = 0, hi = 0, cost = std::numeric_limits<double>::infinity();
};

class SIRBVHBinaryBuilder final
{
public:
	explicit SIRBVHBinaryBuilder( SIRBVHBuildState& rState ) noexcept;
	explicit SIRBVHBinaryBuilder( const SIRBVHBinaryBuilder& ) = delete;
	explicit SIRBVHBinaryBuilder( SIRBVHBinaryBuilder&& ) = delete;
	~SIRBVHBinaryBuilder() = default;

	SIRBVHBinaryBuilder& operator=( const SIRBVHBinaryBuilder& ) = delete;
	SIRBVHBinaryBuilder& operator=( SIRBVHBinaryBuilder&& ) = delete;

	[[nodiscard]] bool build( uint32_t nFirst, uint32_t nCount, uint32_t nDepth, uint32_t& rRef ) noexcept;
	[[nodiscard]] static uint32_t getFrontier( const SIRBVHBinaryBuildNode *pNodes, uint32_t iRoot, uint32_t nWidth, uint32_t *pFrontier ) noexcept;

private:
	[[nodiscard]] static double centroid( const SIRAABB& b, uint32_t axis ) noexcept;
	[[nodiscard]] static uint32_t getBin( double c, double lo, double hi ) noexcept;
	static void addToBin( SIRBVHBuildBin& bin, const SIRAABB& b, uint32_t n = 1 ) noexcept;
	[[nodiscard]] SIRAABB unionRange( uint32_t first, uint32_t count ) const noexcept;
	[[nodiscard]] SIRBVHSplit findSplit( uint32_t first, uint32_t count, const SIRAABB& parent ) const noexcept;
	[[nodiscard]] uint32_t partition( uint32_t first, uint32_t count, const SIRBVHSplit& split ) noexcept;

	SIRBVHBuildState& m_rState;
};

template<typename TNode>
class SIRBVHLinearBuilder final
{
public:
	explicit SIRBVHLinearBuilder( SIRBVHStorage<TNode>& rStorage ) noexcept;
	explicit SIRBVHLinearBuilder( const SIRBVHLinearBuilder& ) = delete;
	explicit SIRBVHLinearBuilder( SIRBVHLinearBuilder&& ) = delete;
	~SIRBVHLinearBuilder() = default;

	SIRBVHLinearBuilder& operator=( const SIRBVHLinearBuilder& ) = delete;
	SIRBVHLinearBuilder& operator=( SIRBVHLinearBuilder&& ) = delete;

	[[nodiscard]] SIRBVHStatus build( SIRMathRange<const SIRAABB> bounds, const SIRBVHOptions& options, SIRMathScratch scratch ) noexcept;

private:
	[[nodiscard]] bool flatten( const SIRBVHBuildState& rBinary, uint32_t iNode, uint32_t nDepth, uint32_t& rOut ) noexcept;

	SIRBVHStorage<TNode>& m_rStorage;
	SIRBVHMetadata m_Metadata{};
};

template<typename TNode>
SIRBVHLinearBuilder<TNode>::SIRBVHLinearBuilder( SIRBVHStorage<TNode>& rStorage ) noexcept
	: m_rStorage( rStorage )
{
}

template<typename TNode>
bool SIRBVHLinearBuilder<TNode>::flatten( const SIRBVHBuildState& rBinary, uint32_t iNode, uint32_t nDepth, uint32_t& rOut ) noexcept
{
	const SIRBVHBinaryBuildNode& n = rBinary.nodes[iNode];
	if ( n.nLeft == SIR_BVH_INVALID_REF ) {
		const uint32_t i = m_Metadata.nLeaves++;
		m_rStorage.leaves.pData[i] = { n.nFirst, n.nCount };
		rOut = SIR_BVH_LEAF_BIT | i;
		return true;
	}
	rOut = m_Metadata.nNodes++;
	TNode& node = m_rStorage.nodes.pData[rOut];
	node = TNode{};
	for ( uint32_t i = 0; i < TNode::WIDTH; ++i ) {
		node.szChildIndices[i] = SIR_BVH_INVALID_REF;
	}
	m_Metadata.nDepth = sirMax( m_Metadata.nDepth, nDepth + 1 );
	uint32_t f[TNode::WIDTH]{};
	const uint32_t num = SIRBVHBinaryBuilder::getFrontier( rBinary.nodes, iNode, TNode::WIDTH, f );
	for ( uint32_t i = 0; i < num; ++i ) {
		uint32_t child{};
		if ( !flatten( rBinary, f[i], nDepth + 1, child ) ) {
			return false;
		}
		if ( !sirBVHSetChild( node, i, child, rBinary.nodes[f[i]].box ) ) {
			return false;
		}
	}
	return true;
}

template<typename TNode>
SIRBVHStatus sirGetBVHBuildRequirements( uint32_t n, const SIRBVHOptions& o, SIRBVHRequirements& out ) noexcept
{
	if ( !o.nMaxLeafPrimitives || o.nMaxDepth > 64 ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( n > 0x7fffffffu ) {
		return SIRBVHStatus::Overflow;
	}
	const uint64_t bytes = uint64_t( n ) * 2 * sizeof( uint32_t ) + ( n ? uint64_t( 2 ) * n - 1 : 0 ) * sizeof( SIRBVHBinaryBuildNode );
	if ( bytes > SIZE_MAX ) {
		return SIRBVHStatus::Overflow;
	}
	out = { n ? n - 1 : 0, n, n, size_t( bytes ), alignof( SIRBVHBinaryBuildNode ) };
	return SIRBVHStatus::Success;
}

template<typename TNode>
SIRBVHStatus SIRBVHLinearBuilder<TNode>::build( SIRMathRange<const SIRAABB> bounds, const SIRBVHOptions& options, SIRMathScratch scratch ) noexcept
{
	const uint32_t n = bounds.nCount;
	SIRBVHRequirements req{};
	const SIRBVHStatus status = sirGetBVHBuildRequirements<TNode>( n, options, req );
	if ( status != SIRBVHStatus::Success ) {
		return status;
	}
	if ( !m_rStorage.pMetadata || !sirBVHRangeValid( bounds, n ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( !sirBVHRangeValid( m_rStorage.nodes, req.nNodes ) || !sirBVHRangeValid( m_rStorage.leaves, n ) ||
		 !sirBVHRangeValid( m_rStorage.primitiveIndices, n ) ) {
		return SIRBVHStatus::InsufficientStorage;
	}
	m_Metadata = {};
	m_Metadata.iRoot = SIR_BVH_INVALID_REF;
	if ( !n ) {
		*m_rStorage.pMetadata = m_Metadata;
		return SIRBVHStatus::Success;
	}
	if ( !scratch.pData || scratch.nBytes < req.nScratchBytes || uintptr_t( scratch.pData ) % req.nScratchAlignment ) {
		return SIRBVHStatus::InsufficientScratch;
	}
	for ( uint32_t i = 0; i < n; ++i ) {
		if ( !sirIsValid( bounds.pData[i] ) ) {
			return SIRBVHStatus::InvalidInput;
		}
	}
	uint32_t *ids = static_cast<uint32_t *>( scratch.pData );
	uint32_t *temp = ids + n;
	SIRBVHBinaryBuildNode *nodes = reinterpret_cast<SIRBVHBinaryBuildNode *>( temp + n );
	for ( uint32_t i = 0; i < n; ++i ) {
		::new ( ids + i ) uint32_t( i );
		::new ( temp + i ) uint32_t( 0 );
	}
	for ( uint64_t i = 0; i < uint64_t( n ) * 2 - 1; ++i ) {
		::new ( nodes + i ) SIRBVHBinaryBuildNode{};
	}
	SIRBVHBuildState b{ bounds.pData, ids, temp, nodes, 0, options };
	SIRBVHBinaryBuilder builder( b );
	uint32_t root{};
	if ( !builder.build( 0, n, 0, root ) ) {
		return SIRBVHStatus::DepthLimit;
	}
	for ( uint32_t i = 0; i < b.used; ++i ) {
		const SIRAABB& box = b.nodes[i].box;
		for ( uint32_t j = 0; j < 3; ++j ) {
			float c{};
			float e{};
			if ( !sirBVHEncodeAxis( box.min[j], box.max[j], c, e ) ) {
				return SIRBVHStatus::Overflow;
			}
		}
	}
	if ( !flatten( b, root, 0, m_Metadata.iRoot ) ) {
		return SIRBVHStatus::Overflow;
	}
	m_Metadata.nPrimitiveIndices = n;
	for ( uint32_t i = 0; i < n; ++i ) {
		m_rStorage.primitiveIndices.pData[i] = ids[i];
	}
	sirBVHSetRootBounds( m_Metadata, nodes[root].box );
	*m_rStorage.pMetadata = m_Metadata;
	return SIRBVHStatus::Success;
}

template<typename TNode>
[[nodiscard]] SIRBVHStatus sirBuildBVH(
	SIRMathRange<const SIRAABB> bounds,
	const SIRBVHOptions& options,
	SIRBVHStorage<TNode>& storage,
	SIRMathScratch scratch
) noexcept
{
	SIRBVHLinearBuilder<TNode> builder( storage );
	return builder.build( bounds, options, scratch );
}

#endif // __SIR_BVH_BUILDER_H__
