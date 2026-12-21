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

#ifndef __SIR_BVHTRAVERSAL_H__
#define __SIR_BVHTRAVERSAL_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Math/BVH/SIRBVHRefit.h>
#include <type_traits>

// Shared root and decoded bounds predicates retained for the legacy query API.
[[nodiscard]] bool sirBVHMatches( const SIRFrustum& q, const SIRAABB& b, float& t ) noexcept;
[[nodiscard]] bool sirBVHMatches( const SIRAABB& q, const SIRAABB& b, float& t ) noexcept;
[[nodiscard]] bool sirBVHMatches( const SIRSphere& q, const SIRAABB& b, float& t ) noexcept;
[[nodiscard]] bool sirBVHMatches( const SIRBVHRayQuery& q, const SIRAABB& b, float& t ) noexcept;
[[nodiscard]] bool sirBVHQueryValid( const SIRFrustum& q ) noexcept;
[[nodiscard]] bool sirBVHQueryValid( const SIRAABB& q ) noexcept;
[[nodiscard]] bool sirBVHQueryValid( const SIRSphere& q ) noexcept;
[[nodiscard]] bool sirBVHQueryValid( const SIRBVHRayQuery& q ) noexcept;

// Each packet borrows the node's SoA arrays. Fixed lane counts let the compiler
// specialize 2/4/8-wide loops without requiring a particular SIMD backend.
// The original packet predicates use double intermediates: rounding center +/-
// extent to float can change boundary hits and the ordering of near-equal rays.
template<typename TNode>
class SIRBVHBoundsPacket final
{
public:
	explicit SIRBVHBoundsPacket( const TNode& rNode ) noexcept;
	explicit SIRBVHBoundsPacket( const TNode&& ) = delete;
	explicit SIRBVHBoundsPacket( const SIRBVHBoundsPacket& ) = delete;
	explicit SIRBVHBoundsPacket( SIRBVHBoundsPacket&& ) = delete;
	~SIRBVHBoundsPacket() noexcept = default;

	SIRBVHBoundsPacket& operator=( const SIRBVHBoundsPacket& ) = delete;
	SIRBVHBoundsPacket& operator=( SIRBVHBoundsPacket&& ) = delete;

	template<typename TQuery>
	[[nodiscard]] uint32_t query( const TQuery& rQuery, uint32_t nValid, float ( &szEntries )[TNode::WIDTH] ) const noexcept;

private:
	[[nodiscard]] bool matches( const SIRAABB& rBox, uint32_t iLane, float& rEntry ) const noexcept;
	[[nodiscard]] bool matches( const SIRSphere& rSphere, uint32_t iLane, float& rEntry ) const noexcept;
	[[nodiscard]] bool matches( const SIRFrustum& rFrustum, uint32_t iLane, float& rEntry ) const noexcept;
	[[nodiscard]] bool matches( const SIRBVHRayQuery& rQuery, uint32_t iLane, float& rEntry ) const noexcept;

	const float *const m_pCenters[3];
	const float *const m_pExtents[3];
};

template<typename TNode>
SIRBVHBoundsPacket<TNode>::SIRBVHBoundsPacket( const TNode& rNode ) noexcept
	: m_pCenters{ rNode.bounds.szCenterX, rNode.bounds.szCenterY, rNode.bounds.szCenterZ },
	  m_pExtents{ rNode.bounds.szExtentX, rNode.bounds.szExtentY, rNode.bounds.szExtentZ }
{
}

template<typename TNode>
template<typename TQuery>
uint32_t SIRBVHBoundsPacket<TNode>::query( const TQuery& rQuery, const uint32_t nValid, float ( &szEntries )[TNode::WIDTH] ) const noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t iLane = 0; iLane < TNode::WIDTH; ++iLane ) {
		const uint32_t nBit = 1u << iLane;
		if ( ( nValid & nBit ) && matches( rQuery, iLane, szEntries[iLane] ) ) {
			nMask |= nBit;
		}
	}
	return nMask;
}

template<typename TNode>
bool SIRBVHBoundsPacket<TNode>::matches( const SIRAABB& rBox, const uint32_t iLane, float& rEntry ) const noexcept
{
	rEntry = 0;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		const double fCenter = m_pCenters[iAxis][iLane];
		const double fExtent = m_pExtents[iAxis][iLane];
		if ( fCenter + fExtent < rBox.min[iAxis] || fCenter - fExtent > rBox.max[iAxis] ) {
			return false;
		}
	}
	return true;
}

template<typename TNode>
bool SIRBVHBoundsPacket<TNode>::matches( const SIRSphere& rSphere, const uint32_t iLane, float& rEntry ) const noexcept
{
	rEntry = 0;
	double fDistanceSquared = 0;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		const double fDelta = static_cast<double>( rSphere.center[iAxis] ) - m_pCenters[iAxis][iLane];
		const double fDistance = std::fmax( 0.0, std::fabs( fDelta ) - m_pExtents[iAxis][iLane] );
		fDistanceSquared += fDistance * fDistance;
	}
	return fDistanceSquared <= static_cast<double>( rSphere.radius ) * rSphere.radius;
}

template<typename TNode>
bool SIRBVHBoundsPacket<TNode>::matches( const SIRFrustum& rFrustum, const uint32_t iLane, float& rEntry ) const noexcept
{
	rEntry = 0;
	for ( uint32_t iPlane = 0; iPlane < 6; ++iPlane ) {
		if ( !( rFrustum.nPlaneMask & ( 1u << iPlane ) ) ) {
			continue;
		}
		const float *pPlane = rFrustum.szPlanes[iPlane];
		double fProjection = 0;
		double fMagnitude = 0;
		double fRadius = 0;
		for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
			const double fNormal = pPlane[iAxis];
			const double fTerm = fNormal * m_pCenters[iAxis][iLane];
			fProjection += fTerm;
			fMagnitude += std::fabs( fTerm );
			fRadius += std::fabs( fNormal ) * m_pExtents[iAxis][iLane];
		}
		// Preserve the conservative packet guard when plane terms cancel.
		const double fMargin = 1e-14 * ( fMagnitude + std::fabs( pPlane[3] ) + fRadius );
		if ( fProjection + pPlane[3] + fRadius < -fMargin ) {
			return false;
		}
	}
	return true;
}

template<typename TNode>
bool SIRBVHBoundsPacket<TNode>::matches( const SIRBVHRayQuery& rQuery, const uint32_t iLane, float& rEntry ) const noexcept
{
	double fEntry = rQuery.interval.tMin;
	double fExit = rQuery.interval.tMax;
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		const double fCenter = m_pCenters[iAxis][iLane];
		const double fExtent = m_pExtents[iAxis][iLane];
		const double fOrigin = rQuery.pRay->origin[iAxis];
		const double fDirection = rQuery.pRay->direction[iAxis];
		if ( fDirection == 0 ) {
			if ( fOrigin < fCenter - fExtent || fOrigin > fCenter + fExtent ) {
				return false;
			}
			continue;
		}
		const double fFirst = ( fCenter - fExtent - fOrigin ) / fDirection;
		const double fLast = ( fCenter + fExtent - fOrigin ) / fDirection;
		fEntry = std::fmax( fEntry, std::fmin( fFirst, fLast ) );
		fExit = std::fmin( fExit, std::fmax( fFirst, fLast ) );
		if ( fEntry > fExit ) {
			return false;
		}
	}
	rEntry = static_cast<float>( fEntry );
	return true;
}

// The query is copied. Its referenced ray, tree buffers and query buffers must
// remain available until run() returns.
template<typename TNode, typename TQuery>
class SIRBVHLinearTraversal final
{
public:
	explicit SIRBVHLinearTraversal( const SIRBVHView<TNode>& rTree, const TQuery& rQuery, SIRBVHQueryBuffers buffers ) noexcept;
	explicit SIRBVHLinearTraversal( const SIRBVHLinearTraversal& ) = delete;
	explicit SIRBVHLinearTraversal( SIRBVHLinearTraversal&& ) = delete;
	~SIRBVHLinearTraversal() noexcept = default;

	SIRBVHLinearTraversal& operator=( const SIRBVHLinearTraversal& ) = delete;
	SIRBVHLinearTraversal& operator=( SIRBVHLinearTraversal&& ) = delete;

	[[nodiscard]] SIRBVHQueryResult run( void ) noexcept;

private:
	[[nodiscard]] bool collectLeaf( uint32_t iLeaf ) noexcept;
	[[nodiscard]] bool pushChildren( const TNode& rNode, uint32_t nCapacity ) noexcept;

	const SIRBVHView<TNode> m_Tree;
	const TQuery m_Query;
	SIRBVHQueryBuffers m_Buffers;
	SIRBVHQueryResult m_Result{};
	uint32_t m_nPending{};
};

template<typename TNode, typename TQuery>
SIRBVHLinearTraversal<TNode, TQuery>::SIRBVHLinearTraversal( const SIRBVHView<TNode>& rTree, const TQuery& rQuery, const SIRBVHQueryBuffers buffers ) noexcept
	: m_Tree( rTree ),
	  m_Query( rQuery ),
	  m_Buffers( buffers )
{
}

template<typename TNode, typename TQuery>
bool SIRBVHLinearTraversal<TNode, TQuery>::collectLeaf( const uint32_t iLeaf ) noexcept
{
	const SIRBVHMetadata& rMetadata = *m_Tree.pMetadata;
	if ( iLeaf >= rMetadata.nLeaves ) {
		return false;
	}
	const SIRBVHLeaf& rLeaf = m_Tree.leaves.pData[iLeaf];
	const uint32_t nIndices = rMetadata.nPrimitiveIndices;
	if ( rLeaf.iFirstPrimitive > nIndices || rLeaf.nPrimitives > nIndices - rLeaf.iFirstPrimitive || rLeaf.nPrimitives > nIndices - m_Result.nRequired ) {
		return false;
	}
	const uint32_t nWrite = sirMin( rLeaf.nPrimitives, m_Buffers.output.nCount - m_Result.nWritten );
	for ( uint32_t i = 0; i < nWrite; ++i ) {
		m_Buffers.output.pData[m_Result.nWritten++] = m_Tree.primitiveIndices.pData[rLeaf.iFirstPrimitive + i];
	}
	m_Result.nRequired += rLeaf.nPrimitives;
	return true;
}

template<typename TNode, typename TQuery>
bool SIRBVHLinearTraversal<TNode, TQuery>::pushChildren( const TNode& rNode, const uint32_t nCapacity ) noexcept
{
	uint32_t nValid = 0;
	for ( uint32_t i = 0; i < TNode::WIDTH; ++i ) {
		if ( rNode.szChildIndices[i] != SIR_BVH_INVALID_REF ) {
			nValid |= 1u << i;
		}
	}
	float szEntries[TNode::WIDTH]{};
	const SIRBVHBoundsPacket<TNode> packet( rNode );
	const uint32_t nMask = packet.query( m_Query, nValid, szEntries );
	// Sort stably by entry, then push in reverse so ties pop in ascending lane order.
	uint32_t szLanes[TNode::WIDTH]{};
	uint32_t nHits = 0;
	for ( uint32_t i = 0; i < TNode::WIDTH; ++i ) {
		if ( !( nMask & ( 1u << i ) ) ) {
			continue;
		}
		uint32_t j = nHits++;
		if constexpr ( std::is_same<TQuery, SIRBVHRayQuery>::value ) {
			while ( j && szEntries[szLanes[j - 1]] > szEntries[i] ) {
				szLanes[j] = szLanes[j - 1];
				--j;
			}
		}
		szLanes[j] = i;
	}
	if ( nHits > nCapacity - m_nPending ) {
		return false;
	}
	while ( nHits ) {
		m_Buffers.stack.pData[m_nPending++] = rNode.szChildIndices[szLanes[--nHits]];
	}
	return true;
}

template<typename TNode, typename TQuery>
SIRBVHQueryResult SIRBVHLinearTraversal<TNode, TQuery>::run( void ) noexcept
{
	m_Result = { SIRBVHStatus::Success, 0, 0 };
	if ( !sirBVHViewCounts( m_Tree ) ) {
		return { SIRBVHStatus::InvalidTree, 0, 0 };
	}
	if ( !sirBVHQueryValid( m_Query ) || !sirBVHRangeValid( m_Buffers.output, m_Buffers.output.nCount ) ) {
		return { SIRBVHStatus::InvalidInput, 0, 0 };
	}
	const SIRBVHMetadata& rMetadata = *m_Tree.pMetadata;
	if ( rMetadata.iRoot == SIR_BVH_INVALID_REF ) {
		return m_Result;
	}
	const uint32_t nCapacity = 1 + ( TNode::WIDTH - 1 ) * rMetadata.nDepth;
	if ( !sirBVHRangeValid( m_Buffers.stack, nCapacity ) ) {
		return { SIRBVHStatus::InsufficientScratch, 0, 0 };
	}
	float fEntry{};
	if ( !sirBVHMatches( m_Query, sirBVHRootBounds( rMetadata ), fEntry ) ) {
		return m_Result;
	}
	uint32_t nVisited = 0;
	m_nPending = 1;
	m_Buffers.stack.pData[0] = rMetadata.iRoot;
	while ( m_nPending ) {
		const uint32_t iRef = m_Buffers.stack.pData[--m_nPending];
		if ( sirBVHIsLeaf( iRef ) ) {
			if ( !collectLeaf( iRef & ~SIR_BVH_LEAF_BIT ) ) {
				m_Result.eStatus = SIRBVHStatus::InvalidTree;
				return m_Result;
			}
		} else if ( iRef >= rMetadata.nNodes || nVisited++ >= rMetadata.nNodes || !pushChildren( m_Tree.nodes.pData[iRef], nCapacity ) ) {
			m_Result.eStatus = SIRBVHStatus::InvalidTree;
			return m_Result;
		}
	}
	if ( m_Result.nRequired > m_Result.nWritten ) {
		m_Result.eStatus = SIRBVHStatus::OutputTooSmall;
	}
	return m_Result;
}

// Source compatibility for clients querying an immutable linear view.
template<typename TNode, typename TQuery>
[[nodiscard]] SIRBVHQueryResult sirQueryBVH( const SIRBVHView<TNode>& rTree, const TQuery& rQuery, const SIRBVHQueryBuffers buffers ) noexcept
{
	return SIRBVHLinearTraversal<TNode, TQuery>( rTree, rQuery, buffers ).run();
}

#endif // __SIR_BVHTRAVERSAL_H__
