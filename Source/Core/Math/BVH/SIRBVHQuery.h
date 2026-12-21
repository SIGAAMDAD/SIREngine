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

#ifndef __SIR_BVHQUERY_H__
#define __SIR_BVHQUERY_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Math/BVH/SIRBVHPageBuilder.h>
#include <Core/Math/BVH/SIRBVHTraversal.h>
#include <cstddef>
#include <cstring>
#include <new>
#include <type_traits>

struct SIRBVHQueryOptions
{
	uint8_t nCategoryMask = 0xff;
};

struct SIRBVHQueryScratch
{
	SIRMathScratch traversal;
	SIRMathRange<uint32_t> missingPages;
};

struct SIRBVHPagedQueryResult
{
	SIRBVHStatus eStatus;
	uint32_t nWritten, nRequired, nMissingWritten, nMissingRequired;
};

struct SIRBVHQueryOutput
{
	SIRMathRange<uint32_t> ids;
	SIRBVHQueryScratch scratch;
};

struct SIRBVHNearestQuery
{
	SIRVec3 point;
	float fMaxDistance;
};

struct SIRBVHSweepQuery
{
	SIRAABB bounds;
	SIRVec3 displacement;
};

struct SIRBVHCandidate
{
	uint32_t iPrimitive;
	float fLowerBound;
};

struct SIRBVHRefineResult
{
	bool bHit;
	float fDistance;
};

// Legacy callback type name retained for existing query clients.
using SIRBVHRefineKernel = SIRBVHRefineResult ( * )( void *, uint32_t, float ) noexcept;

// The caller owns the callback context. It must remain valid until queryClosest returns.
struct SIRBVHRefine
{
	void *pContext;
	SIRBVHRefineKernel pKernel;
};

struct SIRBVHClosestResult
{
	SIRBVHStatus eStatus;
	bool bHit;
	uint32_t iPrimitive;
	float fDistance;
};

struct SIRBVHPageStackEntry
{
	uint32_t iPage;
	uint16_t iRef;
	uint8_t nDepth, nPlanes;
	float fLowerBound = 0;
};

constexpr uint32_t SIR_BVH_QUERY_STACK_CAPACITY = 1 + 7 * 64;
[[nodiscard]] SIRBVHStatus getBVHTraversalScratch( const SIRBVHPagedView& view, SIRBVHPackRequirements& out ) noexcept;
bool bvhQueryValid( const SIRVec3& q ) noexcept;
bool bvhQueryValid( const SIRBVHNearestQuery& q ) noexcept;
bool bvhQueryValid( const SIRBVHSweepQuery& q ) noexcept;

template<typename TQuery>
bool bvhQueryValid( const TQuery& q ) noexcept
{
	return sirBVHQueryValid( q );
}

double bvhDistanceSquared( const SIRVec3& p, const SIRAABB& b ) noexcept;
bool bvhMatch( const SIRVec3& q, const SIRAABB& b ) noexcept;
bool bvhMatch( const SIRBVHNearestQuery& q, const SIRAABB& b ) noexcept;
bool bvhMatch( const SIRBVHSweepQuery& q, const SIRAABB& b ) noexcept;

template<typename TQuery>
bool bvhMatch( const TQuery& q, const SIRAABB& b ) noexcept
{
	float t{};
	return sirBVHMatches( q, b, t );
}

uint8_t bvhChildMask( const uint8_t *p, const SIRBVHPageHeader& h, uint32_t i, uint32_t slot ) noexcept;
uint8_t bvhLeafMask( const uint8_t *p, const SIRBVHPageHeader& h, uint32_t i ) noexcept;

// Decoded pages use the same center/extent packet predicates as linear trees.
// If a bound cannot be represented by center/extent, scalar tests retain it.
template<typename TQuery>
uint32_t bvhPagedPacket( const TQuery& q, const SIRAABB ( &boxes )[8], uint32_t mask, uint32_t width ) noexcept
{
	uint32_t out = 0;
	for ( uint32_t i = 0; i < width; ++i ) {
		if ( ( mask & ( 1u << i ) ) && bvhMatch( q, boxes[i] ) ) {
			out |= 1u << i;
		}
	}
	return out;
}

template<typename TQuery>
uint32_t bvhDecodedPacket( const TQuery& q, const SIRAABB ( &boxes )[8], uint32_t mask, uint32_t width ) noexcept
{
	SIRBVH8Node node{};
	uint32_t scalar = 0;
	for ( uint32_t i = 0; i < width; ++i ) {
		if ( !( mask & ( 1u << i ) ) ) {
			continue;
		}
		if ( !sirBVHSetChild( node, i, 0, boxes[i] ) ) {
			scalar |= 1u << i;
		}
	}
	float entries[8]{};
	const SIRBVHBoundsPacket<SIRBVH8Node> packet( node );
	return packet.query( q, mask & ~scalar, entries ) | bvhPagedPacket<TQuery>( q, boxes, scalar, width );
}

uint32_t bvhPagedPacket( const SIRFrustum& q, const SIRAABB ( &b )[8], uint32_t m, uint32_t w ) noexcept;
uint32_t bvhPagedPacket( const SIRSphere& q, const SIRAABB ( &b )[8], uint32_t m, uint32_t w ) noexcept;
uint32_t bvhPagedPacket( const SIRBVHRayQuery& q, const SIRAABB ( &b )[8], uint32_t m, uint32_t w ) noexcept;

// Conservative support-point classification clears a plane only when the
// entire outward-decoded child is inside.
bool classifyBVHFrustum( const SIRFrustum& rFrustum, const SIRAABB& rBox, uint8_t& nPlanes ) noexcept;

// The page bytes, validated header and decoded bounds are borrowed for one node.
class SIRBVHPagePacket final
{
public:
	explicit SIRBVHPagePacket( const uint8_t *pBytes, const SIRBVHPageHeader& rHeader, uint32_t iNode, const SIRAABB ( &szBounds )[8] ) noexcept;
	explicit SIRBVHPagePacket( const uint8_t *, const SIRBVHPageHeader&&, uint32_t, const SIRAABB ( & )[8] ) = delete;
	explicit SIRBVHPagePacket( const uint8_t *, const SIRBVHPageHeader&, uint32_t, const SIRAABB ( && )[8] ) = delete;
	explicit SIRBVHPagePacket( const SIRBVHPagePacket& ) = delete;
	explicit SIRBVHPagePacket( SIRBVHPagePacket&& ) = delete;
	~SIRBVHPagePacket() noexcept = default;

	SIRBVHPagePacket& operator=( const SIRBVHPagePacket& ) = delete;
	SIRBVHPagePacket& operator=( SIRBVHPagePacket&& ) = delete;

	template<typename TQuery>
	[[nodiscard]] uint32_t candidates( const TQuery& rQuery, uint32_t nMask, uint8_t nPlanes, uint8_t ( &szPlanes )[8] ) const noexcept;

private:
	[[nodiscard]] uint32_t integerOverlap( const SIRAABB& rQuery, uint32_t nValid ) const noexcept;

	const uint8_t *m_pBytes;
	const SIRBVHPageHeader& m_Header;
	uint32_t m_iNode;
	const SIRAABB ( &m_szBounds )[8];
};

template<typename TQuery>
uint32_t SIRBVHPagePacket::candidates( const TQuery& rQuery, uint32_t nMask, const uint8_t nPlanes, uint8_t ( &szPlanes )[8] ) const noexcept
{
	for ( uint32_t i = 0; i < m_Header.nWidth; ++i ) {
		szPlanes[i] = nPlanes;
		if constexpr ( std::is_same<TQuery, SIRFrustum>::value ) {
			if ( ( nMask & ( 1u << i ) ) && !classifyBVHFrustum( rQuery, m_szBounds[i], szPlanes[i] ) ) {
				nMask &= ~( 1u << i );
			}
		}
	}
	if constexpr ( std::is_same<TQuery, SIRFrustum>::value ) {
		return nMask;
	} else if constexpr ( std::is_same<TQuery, SIRAABB>::value ) {
		return integerOverlap( rQuery, nMask );
	} else {
		return bvhPagedPacket( rQuery, m_szBounds, nMask, m_Header.nWidth );
	}
}

// Legacy restart traversal supplies the page and the decoded node separately.
template<typename TQuery>
[[nodiscard]] uint32_t bvhMaskedCandidates(
	const TQuery& rQuery,
	const uint8_t *pBytes,
	const SIRBVHPageHeader& rHeader,
	const uint32_t iNode,
	const SIRAABB ( &szBounds )[8],
	const uint32_t nMask,
	const uint8_t nPlanes,
	uint8_t ( &szPlanes )[8]
) noexcept
{
	return SIRBVHPagePacket( pBytes, rHeader, iNode, szBounds ).candidates( rQuery, nMask, nPlanes, szPlanes );
}

bool bvhRecordMissing( uint8_t *seen, uint32_t page, SIRBVHPagedQueryResult& r, SIRMathRange<uint32_t> output ) noexcept;

template<typename TQuery>
float bvhCandidateLowerBound( const TQuery&, const SIRAABB& ) noexcept
{
	return 0;
}

float bvhCandidateLowerBound( const SIRBVHNearestQuery& rQuery, const SIRAABB& rBox ) noexcept;
float bvhCandidateLowerBound( const SIRBVHRayQuery& rQuery, const SIRAABB& rBox ) noexcept;

struct SIRBVHIDCollector
{
	SIRMathRange<uint32_t> ids;
	static constexpr bool bOrdered = false;

	[[nodiscard]] constexpr float distanceLimit( void ) const noexcept
	{
		return INFINITY;
	}

	[[nodiscard]] bool operator()( uint32_t id, SIRBVHPagedQueryResult& r ) noexcept;
};

// The query and view descriptors are copied. Their referenced data and the
// collector must outlive run(), which also requires exclusive scratch.
template<typename TQuery, typename TCollector>
class SIRBVHPagedTraversal final
{
public:
	explicit SIRBVHPagedTraversal( const SIRBVHPagedView& rView, const TQuery& rQuery, const SIRBVHQueryOptions& rOptions, TCollector& rCollector ) noexcept;
	explicit SIRBVHPagedTraversal( const SIRBVHPagedTraversal& ) = delete;
	explicit SIRBVHPagedTraversal( SIRBVHPagedTraversal&& ) = delete;
	~SIRBVHPagedTraversal() noexcept = default;

	SIRBVHPagedTraversal& operator=( const SIRBVHPagedTraversal& ) = delete;
	SIRBVHPagedTraversal& operator=( SIRBVHPagedTraversal&& ) = delete;

	[[nodiscard]] SIRBVHPagedQueryResult run( SIRBVHQueryScratch scratch ) noexcept;

private:
	[[nodiscard]] SIRBVHStatus prepare( SIRBVHQueryScratch scratch ) noexcept;
	[[nodiscard]] SIRBVHStatus visit( SIRBVHPageStackEntry entry ) noexcept;
	[[nodiscard]] SIRBVHStatus collectLeaf( const uint8_t *pBytes, const SIRBVHPageHeader& rHeader, uint16_t iRef ) noexcept;
	[[nodiscard]] SIRBVHStatus pushChildren( const uint8_t *pBytes, const SIRBVHPageHeader& rHeader, const SIRBVHPageStackEntry& rParent ) noexcept;
	void insertChild( const SIRBVHPageStackEntry& rEntry, uint32_t iStart ) noexcept;

	const SIRBVHPagedView m_View;
	const TQuery m_Query;
	const SIRBVHQueryOptions m_Options;
	TCollector& m_Collector;
	SIRBVHPagedQueryResult m_Result{};
	SIRMathRange<uint32_t> m_MissingPages{};
	SIRBVHPageStackEntry *m_pStack{};
	uint8_t *m_pSeen{};
	uint32_t m_nPending{};
	uint64_t m_nLimit{};
};

template<typename TQuery, typename TCollector>
SIRBVHPagedTraversal<TQuery, TCollector>::SIRBVHPagedTraversal(
	const SIRBVHPagedView& rView,
	const TQuery& rQuery,
	const SIRBVHQueryOptions& rOptions,
	TCollector& rCollector
) noexcept
	: m_View( rView ),
	  m_Query( rQuery ),
	  m_Options( rOptions ),
	  m_Collector( rCollector )
{
}

template<typename TQuery, typename TCollector>
SIRBVHStatus SIRBVHPagedTraversal<TQuery, TCollector>::prepare( const SIRBVHQueryScratch scratch ) noexcept
{
	m_nPending = 0;
	m_nLimit = 0;
	if ( !bvhQueryValid( m_Query ) || !sirBVHRangeValid( m_View.pages, m_View.pages.nCount ) ||
		 !sirBVHRangeValid( scratch.missingPages, scratch.missingPages.nCount ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( m_View.iRootPage == SIR_BVH_PAGE_INVALID ) {
		return m_View.pages.nCount ? SIRBVHStatus::InvalidTree : SIRBVHStatus::Success;
	}
	if ( m_View.iRootPage >= m_View.pages.nCount ) {
		return SIRBVHStatus::InvalidTree;
	}
	SIRBVHPackRequirements requirements{};
	const SIRBVHStatus eStatus = getBVHTraversalScratch( m_View, requirements );
	if ( eStatus != SIRBVHStatus::Success ) {
		return eStatus;
	}
	const SIRMathScratch& rStorage = scratch.traversal;
	if ( !rStorage.pData || rStorage.nBytes < requirements.nScratchBytes || reinterpret_cast<uintptr_t>( rStorage.pData ) % requirements.nScratchAlignment ) {
		return SIRBVHStatus::InsufficientScratch;
	}
	// The caller's aligned raw scratch contains a fixed stack followed by
	// one bit per page. Entries are trivially destructible and reusable.
	m_pStack = static_cast<SIRBVHPageStackEntry *>( rStorage.pData );
	for ( uint32_t i = 0; i < SIR_BVH_QUERY_STACK_CAPACITY; ++i ) {
		::new ( m_pStack + i ) SIRBVHPageStackEntry{};
	}
	m_MissingPages = scratch.missingPages;
	m_pSeen = reinterpret_cast<uint8_t *>( m_pStack + SIR_BVH_QUERY_STACK_CAPACITY );
	std::memset( m_pSeen, 0, ( static_cast<uint64_t>( m_View.pages.nCount ) + 7 ) / 8 );

	// Bound the walk even for corrupted graphs containing duplicate arcs.
	for ( uint32_t i = 0; i < m_View.pages.nCount; ++i ) {
		const SIRBVHPageView& rPage = m_View.pages.pData[i];
		if ( !rPage.pBytes ) {
			++m_nLimit;
			continue;
		}
		SIRBVHPageHeader header{};
		if ( !readBVHPageHeader( rPage, header ) ) {
			return SIRBVHStatus::InvalidTree;
		}
		m_nLimit += static_cast<uint64_t>( header.nNodes ) + header.nLinks + header.nPrimitives + 1;
	}
	m_pStack[m_nPending++] = { m_View.iRootPage, SIR_BVH_Q_INVALID, 0, 0x3f };
	return SIRBVHStatus::Success;
}

template<typename TQuery, typename TCollector>
SIRBVHStatus SIRBVHPagedTraversal<TQuery, TCollector>::collectLeaf( const uint8_t *pBytes, const SIRBVHPageHeader& rHeader, const uint16_t iRef ) noexcept
{
	const uint32_t iFirst = bvhLeafStart( iRef );
	const uint32_t nPrimitives = bvhLeafCount( iRef );
	for ( uint32_t i = 0; i < nPrimitives; ++i ) {
		if ( !( bvhLeafMask( pBytes, rHeader, iFirst + i ) & m_Options.nCategoryMask ) ) {
			continue;
		}
		uint32_t iPrimitive{};
		if ( !bvhPrimitiveID( pBytes, rHeader, iFirst + i, iPrimitive ) ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( !m_Collector( iPrimitive, m_Result ) ) {
			return SIRBVHStatus::Overflow;
		}
	}
	return SIRBVHStatus::Success;
}

template<typename TQuery, typename TCollector>
void SIRBVHPagedTraversal<TQuery, TCollector>::insertChild( const SIRBVHPageStackEntry& rEntry, const uint32_t iStart ) noexcept
{
	uint32_t iInsert = m_nPending++;
	if constexpr ( TCollector::bOrdered ) {
		while ( iInsert > iStart && m_pStack[iInsert - 1].fLowerBound < rEntry.fLowerBound ) {
			m_pStack[iInsert] = m_pStack[iInsert - 1];
			--iInsert;
		}
	}
	m_pStack[iInsert] = rEntry;
}

template<typename TQuery, typename TCollector>
SIRBVHStatus SIRBVHPagedTraversal<TQuery, TCollector>::pushChildren(
	const uint8_t *pBytes,
	const SIRBVHPageHeader& rHeader,
	const SIRBVHPageStackEntry& rParent
) noexcept
{
	const uint32_t iNode = bvhRefIndex( rParent.iRef );
	SIRAABB szBounds[8]{};
	uint16_t szRefs[8]{};
	uint32_t nValid = 0;
	for ( uint32_t i = 0; i < rHeader.nWidth; ++i ) {
		if ( !decodeBVHChild( pBytes, rHeader, iNode, i, szBounds[i], szRefs[i] ) ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( szRefs[i] == SIR_BVH_Q_INVALID ) {
			continue;
		}
		if ( bvhRefType( szRefs[i] ) == 0 && szRefs[i] <= iNode ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( bvhChildMask( pBytes, rHeader, iNode, i ) & m_Options.nCategoryMask ) {
			nValid |= 1u << i;
		}
	}
	uint8_t szPlanes[8]{};
	const SIRBVHPagePacket packet( pBytes, rHeader, iNode, szBounds );
	const uint32_t nMask = packet.candidates( m_Query, nValid, rParent.nPlanes, szPlanes );
	const uint32_t iStart = m_nPending;
	for ( uint32_t i = rHeader.nWidth; i > 0; --i ) {
		const uint32_t iLane = i - 1;
		if ( !( nMask & ( 1u << iLane ) ) ) {
			continue;
		}
		const float fLower = TCollector::bOrdered ? bvhCandidateLowerBound( m_Query, szBounds[iLane] ) : 0;
		if ( fLower > m_Collector.distanceLimit() ) {
			continue;
		}
		if ( m_nPending == SIR_BVH_QUERY_STACK_CAPACITY || rParent.nDepth == 64 ) {
			return SIRBVHStatus::InvalidTree;
		}
		insertChild( { rParent.iPage, szRefs[iLane], static_cast<uint8_t>( rParent.nDepth + 1 ), szPlanes[iLane], fLower }, iStart );
	}
	return SIRBVHStatus::Success;
}

template<typename TQuery, typename TCollector>
SIRBVHStatus SIRBVHPagedTraversal<TQuery, TCollector>::visit( SIRBVHPageStackEntry entry ) noexcept
{
	if ( entry.iPage >= m_View.pages.nCount || entry.nDepth > 64 ) {
		return SIRBVHStatus::InvalidTree;
	}
	const SIRBVHPageView& rPage = m_View.pages.pData[entry.iPage];
	if ( !rPage.pBytes ) {
		bvhRecordMissing( m_pSeen, entry.iPage, m_Result, m_MissingPages );
		return SIRBVHStatus::Success;
	}
	SIRBVHPageHeader header{};
	if ( !readBVHPageHeader( rPage, header ) ) {
		return SIRBVHStatus::InvalidTree;
	}
	if ( entry.iRef == SIR_BVH_Q_INVALID ) {
		if ( !( header.nRootMask & m_Options.nCategoryMask ) || !bvhMatch( m_Query, bvhGridBounds( header ) ) ) {
			return SIRBVHStatus::Success;
		}
		entry.iRef = header.iRoot;
	}
	if ( !bvhLocalRefValid( header, entry.iRef ) ) {
		return SIRBVHStatus::InvalidTree;
	}
	switch ( bvhRefType( entry.iRef ) ) {
		case 0:
			return pushChildren( rPage.pBytes, header, entry );
		case 1: {
			const uint32_t iPage = readBVHWord( rPage.pBytes + header.iLinks + 4 * bvhRefIndex( entry.iRef ), 4 );
			if ( iPage <= entry.iPage || iPage >= m_View.pages.nCount ) {
				return SIRBVHStatus::InvalidTree;
			}
			// Replace the popped external reference without changing the depth.
			m_pStack[m_nPending++] = { iPage, SIR_BVH_Q_INVALID, entry.nDepth, entry.nPlanes, entry.fLowerBound };
			return SIRBVHStatus::Success;
		}
		case 2:
			return collectLeaf( rPage.pBytes, header, entry.iRef );
		default:
			return SIRBVHStatus::InvalidTree;
	}
}

template<typename TQuery, typename TCollector>
SIRBVHPagedQueryResult SIRBVHPagedTraversal<TQuery, TCollector>::run( const SIRBVHQueryScratch scratch ) noexcept
{
	m_Result = { prepare( scratch ), 0, 0, 0, 0 };
	if ( m_Result.eStatus != SIRBVHStatus::Success ) {
		return m_Result;
	}
	uint64_t nVisited = 0;
	while ( m_nPending ) {
		const SIRBVHPageStackEntry entry = m_pStack[--m_nPending];
		if ( entry.fLowerBound > m_Collector.distanceLimit() ) {
			continue;
		}
		const SIRBVHStatus eVisit = ++nVisited > m_nLimit ? SIRBVHStatus::InvalidTree : visit( entry );
		if ( eVisit != SIRBVHStatus::Success ) {
			m_Result.eStatus = eVisit;
			return m_Result;
		}
	}
	if ( m_Result.nMissingRequired ) {
		m_Result.eStatus = SIRBVHStatus::Incomplete;
	} else if ( m_Result.nRequired > m_Result.nWritten ) {
		m_Result.eStatus = SIRBVHStatus::OutputTooSmall;
	}
	return m_Result;
}

// Preserve the legacy view-based API, including its five-argument overloads.
template<typename TQuery, typename TCollector>
[[nodiscard]] SIRBVHPagedQueryResult traverseBVHPages(
	const SIRBVHPagedView& view,
	const TQuery& query,
	const SIRBVHQueryOptions& options,
	SIRBVHQueryScratch scratch,
	TCollector& collector
) noexcept
{
	return SIRBVHPagedTraversal<TQuery, TCollector>( view, query, options, collector ).run( scratch );
}

template<typename TQuery>
[[nodiscard]] SIRBVHPagedQueryResult queryBVH(
	const SIRBVHPagedView& view,
	const TQuery& query,
	const SIRBVHQueryOptions& options,
	SIRBVHQueryOutput output
) noexcept
{
	if ( !sirBVHRangeValid( output.ids, output.ids.nCount ) ) {
		return { SIRBVHStatus::InvalidInput, 0, 0, 0, 0 };
	}
	SIRBVHIDCollector collector{ output.ids };
	return traverseBVHPages( view, query, options, output.scratch, collector );
}

struct SIRBVHClosestCollector
{
	SIRBVHRefine refine;
	SIRBVHClosestResult result;
	static constexpr bool bOrdered = true;

	[[nodiscard]] constexpr float distanceLimit( void ) const noexcept
	{
		return result.fDistance;
	}

	[[nodiscard]] bool operator()( uint32_t id, SIRBVHPagedQueryResult& r ) noexcept;
};

float bvhQueryLimit( const SIRBVHNearestQuery& q ) noexcept;
float bvhQueryLimit( const SIRBVHRayQuery& q ) noexcept;

template<typename TQuery>
[[nodiscard]] SIRBVHClosestResult queryClosestBVH(
	const SIRBVHPagedView& view,
	const TQuery& q,
	const SIRBVHQueryOptions& o,
	SIRBVHRefine refine,
	SIRBVHQueryScratch scratch
) noexcept
{
	if ( !refine.pKernel ) {
		return { SIRBVHStatus::InvalidInput, false, UINT32_MAX, 0 };
	}
	SIRBVHClosestCollector c{ refine, { SIRBVHStatus::Success, false, UINT32_MAX, bvhQueryLimit( q ) } };
	const SIRBVHPagedQueryResult r = traverseBVHPages( view, q, o, scratch, c );
	c.result.eStatus = r.eStatus;
	return c.result;
}

template<typename TQuery>
[[nodiscard]] SIRBVHStatus queryBVHBatch(
	const SIRBVHPagedView& view,
	SIRMathRange<const TQuery> q,
	const SIRBVHQueryOptions& o,
	SIRMathRange<SIRBVHQueryOutput> outputs,
	SIRMathRange<SIRBVHPagedQueryResult> results
) noexcept
{
	if ( !sirBVHRangeValid( q, q.nCount ) || outputs.nCount != q.nCount || results.nCount != q.nCount ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( !sirBVHRangeValid( outputs, q.nCount ) || !sirBVHRangeValid( results, q.nCount ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	for ( uint32_t i = 0; i < q.nCount; ++i ) {
		results.pData[i] = queryBVH( view, q.pData[i], o, outputs.pData[i] );
	}
	return SIRBVHStatus::Success;
}
#endif // __SIR_BVHQUERY_H__
