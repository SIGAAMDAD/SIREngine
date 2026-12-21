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

#include <Core/SIRPCH.h>
#include <Core/Math/BVH/SIRBVHQuery.h>

// These definitions retain the public predicates used by legacy BVH views.
bool sirBVHMatches( const SIRFrustum& q, const SIRAABB& b, float& t ) noexcept
{
	t = 0;
	return sirCullCandidate( q, b );
}

bool sirBVHMatches( const SIRAABB& q, const SIRAABB& b, float& t ) noexcept
{
	t = 0;
	return sirIntersects( q, b );
}

bool sirBVHMatches( const SIRSphere& q, const SIRAABB& b, float& t ) noexcept
{
	t = 0;
	return sirIntersects( q, b );
}

bool sirBVHMatches( const SIRBVHRayQuery& q, const SIRAABB& b, float& t ) noexcept
{
	if ( !q.pRay ) {
		return false;
	}
	SIRRayInterval interval = q.interval;
	const bool hit = sirIntersectRay( *q.pRay, b, interval );
	t = interval.tMin;
	return hit;
}

bool sirBVHQueryValid( const SIRFrustum& q ) noexcept
{
	if ( q.nPlaneMask & ~63u ) {
		return false;
	}
	for ( uint32_t i = 0; i < 6; ++i ) {
		if ( !( q.nPlaneMask & ( 1u << i ) ) ) {
			continue;
		}
		for ( uint32_t j = 0; j < 4; ++j ) {
			if ( !std::isfinite( q.szPlanes[i][j] ) ) {
				return false;
			}
		}
	}
	return true;
}

bool sirBVHQueryValid( const SIRAABB& q ) noexcept
{
	return sirIsValid( q );
}

bool sirBVHQueryValid( const SIRSphere& q ) noexcept
{
	return sirIsValid( q );
}

bool sirBVHQueryValid( const SIRBVHRayQuery& q ) noexcept
{
	if ( !q.pRay || !sirIsValid( *q.pRay ) ) {
		return false;
	}
	return q.interval.tMin >= 0 && q.interval.tMax >= q.interval.tMin;
}

// Use double precision for distances, clipping and quantization to avoid
// rejecting candidates at grid or plane boundaries.

float bvhQueryLimit( const SIRBVHRayQuery& q ) noexcept
{
	return q.interval.tMax;
}

float bvhQueryLimit( const SIRBVHNearestQuery& q ) noexcept
{
	return q.fMaxDistance;
}

float bvhCandidateLowerBound( const SIRBVHRayQuery& rQuery, const SIRAABB& rBox ) noexcept
{
	double fEntry = std::fmax( 0.0, double( rQuery.interval.tMin ) );
	for ( uint32_t i = 0; i < 3; ++i ) {
		const double fDirection = rQuery.pRay->direction[i];
		if ( fDirection == 0 ) {
			continue;
		}
		const double fNear = ( double( fDirection > 0 ? rBox.min[i] : rBox.max[i] ) - rQuery.pRay->origin[i] ) / fDirection;
		fEntry = std::fmax( fEntry, fNear - std::fabs( fNear ) * 8 * std::numeric_limits<double>::epsilon() );
	}
	return std::fmax( 0.0f, sirBVHOutward( fEntry, false ) );
}

float bvhCandidateLowerBound( const SIRBVHNearestQuery& rQuery, const SIRAABB& rBox ) noexcept
{
	const double fDistance = std::sqrt( bvhDistanceSquared( rQuery.point, rBox ) );
	return std::fmax( 0.0f, sirBVHOutward( fDistance * ( 1 - 8 * std::numeric_limits<double>::epsilon() ), false ) );
}

bool bvhRecordMissing( uint8_t *seen, uint32_t page, SIRBVHPagedQueryResult& r, SIRMathRange<uint32_t> output ) noexcept
{
	const uint8_t bit = uint8_t( 1u << ( page & 7 ) );
	if ( seen[page / 8] & bit ) {
		return true;
	}
	seen[page / 8] |= bit;
	if ( r.nMissingWritten < output.nCount ) {
		output.pData[r.nMissingWritten++] = page;
	}
	++r.nMissingRequired;
	return true;
}

bool classifyBVHFrustum( const SIRFrustum& rFrustum, const SIRAABB& rBox, uint8_t& nPlanes ) noexcept
{
	nPlanes &= uint8_t( rFrustum.nPlaneMask );
	for ( uint32_t iPlane = 0; iPlane < 6; ++iPlane ) {
		const uint8_t nBit = uint8_t( 1u << iPlane );
		if ( !( nPlanes & nBit ) ) {
			continue;
		}
		const float *pPlane = rFrustum.szPlanes[iPlane];
		double fLow = pPlane[3];
		double fHigh = pPlane[3];
		double fMagnitude = std::fabs( double( pPlane[3] ) );
		for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
			const double fA = double( pPlane[iAxis] ) * rBox.min[iAxis];
			const double fB = double( pPlane[iAxis] ) * rBox.max[iAxis];
			fLow += std::fmin( fA, fB );
			fHigh += std::fmax( fA, fB );
			fMagnitude += std::fmax( std::fabs( fA ), std::fabs( fB ) );
		}
		const double fGuard = 8 * std::numeric_limits<double>::epsilon() * fMagnitude;
		if ( fHigh < -fGuard ) {
			return false;
		}
		if ( fLow >= fGuard ) {
			nPlanes &= uint8_t( ~nBit );
		}
	}
	return true;
}

SIRBVHPagePacket::SIRBVHPagePacket( const uint8_t *pBytes, const SIRBVHPageHeader& rHeader, const uint32_t iNode, const SIRAABB ( &szBounds )[8] ) noexcept
	: m_pBytes( pBytes ),
	  m_Header( rHeader ),
	  m_iNode( iNode ),
	  m_szBounds( szBounds )
{
}

// Clip to the grid and quantize conservatively before comparing integer codes.
uint32_t SIRBVHPagePacket::integerOverlap( const SIRAABB& rQuery, uint32_t nValid ) const noexcept
{
	const SIRAABB grid = bvhGridBounds( m_Header );
	if ( !sirIntersects( rQuery, grid ) ) {
		return 0;
	}
	const uint32_t nMaxCode = maskBits<uint32_t>( m_Header.nPrecision );
	const uint32_t nWidth = m_Header.nWidth;
	const uint32_t nBytes = m_Header.nPrecision / 8;
	uint32_t lo[3]{};
	uint32_t hi[3]{};
	for ( uint32_t a = 0; a < 3; ++a ) {
		lo[a] = 0;
		hi[a] = nMaxCode;
		const double end = decodeQuantized( nMaxCode, m_Header.szOrigin[a], m_Header.szScale[a] );
		if ( rQuery.min[a] > m_Header.szOrigin[a] && rQuery.min[a] <= end ) {
			if ( quantizeLower( rQuery.min[a], m_Header.szOrigin[a], m_Header.szScale[a], m_Header.nPrecision, lo[a] ) != SIRPackStatus::Ok ) {
				lo[a] = 0;
			}
		}
		if ( rQuery.max[a] < end && rQuery.max[a] >= m_Header.szOrigin[a] ) {
			if ( quantizeUpper( rQuery.max[a], m_Header.szOrigin[a], m_Header.szScale[a], m_Header.nPrecision, hi[a] ) != SIRPackStatus::Ok ) {
				hi[a] = nMaxCode;
			}
		}
	}
	const uint8_t *pNode = m_pBytes + m_Header.iNodes + m_iNode * bvhNodeBytes( m_Header.nWidth, m_Header.nPrecision );

	// Compare in the original unsigned code domain. Each min/max pair is
	// contiguous in the wire layout, so no temporary expanded packet is needed.
	for ( uint32_t iAxis = 0; iAxis < 3; ++iAxis ) {
		const uint8_t *pLower = pNode + 2 * iAxis * nWidth * nBytes;
		const uint8_t *pUpper = pLower + nWidth * nBytes;
		uint32_t nAxisMask = 0;
		for ( uint32_t iLane = 0; iLane < nWidth; ++iLane ) {
			const uint32_t nLow = readBVHWord( pLower + iLane * nBytes, nBytes );
			const uint32_t nHigh = readBVHWord( pUpper + iLane * nBytes, nBytes );
			if ( nLow <= hi[iAxis] && nHigh >= lo[iAxis] ) {
				nAxisMask |= 1u << iLane;
			}
		}
		nValid &= nAxisMask;
	}
	return nValid;
}

uint32_t bvhPagedPacket( const SIRBVHRayQuery& q, const SIRAABB ( &b )[8], uint32_t m, uint32_t w ) noexcept
{
	return bvhDecodedPacket( q, b, m, w );
}

uint32_t bvhPagedPacket( const SIRSphere& q, const SIRAABB ( &b )[8], uint32_t m, uint32_t w ) noexcept
{
	return bvhDecodedPacket( q, b, m, w );
}

uint32_t bvhPagedPacket( const SIRFrustum& q, const SIRAABB ( &b )[8], uint32_t m, uint32_t w ) noexcept
{
	return bvhDecodedPacket( q, b, m, w );
}

uint8_t bvhLeafMask( const uint8_t *p, const SIRBVHPageHeader& h, uint32_t i ) noexcept
{
	return ( h.nFlags & 1 ) ? p[h.iMasks + h.nNodes * h.nWidth + i] : 0xff;
}

uint8_t bvhChildMask( const uint8_t *p, const SIRBVHPageHeader& h, uint32_t i, uint32_t slot ) noexcept
{
	return ( h.nFlags & 1 ) ? p[h.iMasks + i * h.nWidth + slot] : 0xff;
}

bool bvhMatch( const SIRBVHSweepQuery& q, const SIRAABB& b ) noexcept
{
	// Conservative broad phase: union of start/end AABB. Exact time of impact is caller refinement.
	SIRAABB swept = q.bounds;
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( q.displacement[i] < 0 ) {
			swept.min[i] = sirBVHOutward( double( swept.min[i] ) + q.displacement[i], false );
		} else {
			swept.max[i] = sirBVHOutward( double( swept.max[i] ) + q.displacement[i], true );
		}
	}
	return sirIntersects( swept, b );
}

bool bvhMatch( const SIRBVHNearestQuery& q, const SIRAABB& b ) noexcept
{
	return bvhDistanceSquared( q.point, b ) <= double( q.fMaxDistance ) * q.fMaxDistance;
}

bool bvhMatch( const SIRVec3& q, const SIRAABB& b ) noexcept
{
	return bvhDistanceSquared( q, b ) == 0;
}

double bvhDistanceSquared( const SIRVec3& p, const SIRAABB& b ) noexcept
{
	double sum = 0;
	for ( uint32_t i = 0; i < 3; ++i ) {
		const double d = p[i] < b.min[i] ? double( b.min[i] ) - p[i] : p[i] > b.max[i] ? double( p[i] ) - b.max[i] : 0;
		sum += d * d;
	}
	return sum;
}

bool bvhQueryValid( const SIRBVHSweepQuery& q ) noexcept
{
	return sirIsValid( q.bounds ) && bvhQueryValid( q.displacement );
}

bool bvhQueryValid( const SIRBVHNearestQuery& q ) noexcept
{
	return bvhQueryValid( q.point ) && q.fMaxDistance >= 0 && std::isfinite( q.fMaxDistance );
}

bool bvhQueryValid( const SIRVec3& q ) noexcept
{
	return std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z );
}

SIRBVHStatus getBVHTraversalScratch( const SIRBVHPagedView& view, SIRBVHPackRequirements& out ) noexcept
{
	out = {};
	const uint64_t nBytes = sizeof( SIRBVHPageStackEntry ) * SIR_BVH_QUERY_STACK_CAPACITY + ( uint64_t( view.pages.nCount ) + 7 ) / 8;
	if ( nBytes > SIZE_MAX ) {
		return SIRBVHStatus::Overflow;
	}
	out.nScratchBytes = size_t( nBytes );
	out.nScratchAlignment = alignof( std::max_align_t );
	return SIRBVHStatus::Success;
}

bool SIRBVHIDCollector::operator()( uint32_t id, SIRBVHPagedQueryResult& r ) noexcept
{
	if ( r.nRequired == UINT32_MAX ) {
		return false;
	}
	if ( r.nWritten < ids.nCount ) {
		ids.pData[r.nWritten++] = id;
	}
	++r.nRequired;
	return true;
}

bool SIRBVHClosestCollector::operator()( uint32_t id, SIRBVHPagedQueryResult& r ) noexcept
{
	const SIRBVHRefineResult hit = refine.pKernel( refine.pContext, id, result.fDistance );
	const bool bValidHit = hit.bHit && std::isfinite( hit.fDistance ) && hit.fDistance >= 0;
	if ( bValidHit && hit.fDistance <= result.fDistance ) {
		if ( !result.bHit || hit.fDistance < result.fDistance || id < result.iPrimitive ) {
			result.bHit = true;
			result.iPrimitive = id;
			result.fDistance = hit.fDistance;
		}
	}
	if ( r.nRequired == UINT32_MAX ) {
		return false;
	}
	++r.nRequired;
	++r.nWritten;
	return true;
}
