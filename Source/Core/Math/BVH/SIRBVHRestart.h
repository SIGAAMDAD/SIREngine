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

#ifndef __SIR_BVH_RESTART_H__
#define __SIR_BVH_RESTART_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include <Core/Math/BVH/SIRBVHCursor.h>

// Unordered restart traversal. Cache at most N ancestor references; the path
// and pending masks preserve exact DFS progress if a reference is evicted.
// Input directory and page contents must stay immutable for the query.
template<uint32_t N>
struct SIRBVHRestartState
{
	static_assert( N == 5 || N == 8 || N == 16, "supported restart cache capacities" );
	SIRBVHPageStackEntry szCache[N];
	uint8_t szPath[64], szRemaining[64], szPlanes[64];
	uint32_t nDepth;
};

template<uint32_t N>
SIRBVHStatus getBVHRestartScratch( const SIRBVHPagedView& rView, SIRBVHPackRequirements& rOut ) noexcept
{
	rOut = {};
	const uint64_t nBytes = sizeof( SIRBVHRestartState<N> ) + ( uint64_t( rView.pages.nCount ) + 7 ) / 8;
	if ( nBytes > SIZE_MAX ) {
		return SIRBVHStatus::Overflow;
	}
	rOut.nScratchBytes = size_t( nBytes );
	rOut.nScratchAlignment = alignof( SIRBVHRestartState<N> );
	return SIRBVHStatus::Success;
}

template<uint32_t N>
SIRBVHStatus bvhReplayAncestor( const SIRBVHPagedView& rView, SIRBVHRestartState<N>& rState, uint32_t iDepth, SIRBVHPageStackEntry& rOut ) noexcept
{
	SIRBVHPageStackEntry& cached = rState.szCache[iDepth % N];
	if ( cached.nDepth == iDepth ) {
		rOut = cached;
		return SIRBVHStatus::Success;
	}
	SIRBVHPageStackEntry entry{ rView.iRootPage, SIR_BVH_Q_INVALID, 0, 0x3f };
	SIRBVHPageHeader header{};
	SIRBVHPageView page{};
	for ( uint32_t i = 0; i <= iDepth; ++i ) {
		SIRBVHStatus eStatus = bvhCursorResolve( rView, entry, header, page );
		if ( eStatus != SIRBVHStatus::Success || bvhRefType( entry.iRef ) != 0 ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( i == iDepth ) {
			break;
		}
		const uint32_t iSlot = rState.szPath[i];
		if ( iSlot >= header.nWidth ) {
			return SIRBVHStatus::InvalidTree;
		}
		SIRAABB bounds;
		uint16_t ref;
		if ( !decodeBVHChild( page.pBytes, header, bvhRefIndex( entry.iRef ), iSlot, bounds, ref ) || ref == SIR_BVH_Q_INVALID ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( bvhRefType( ref ) == 0 && ref <= entry.iRef ) {
			return SIRBVHStatus::InvalidTree;
		}
		entry.iRef = ref;
		entry.nDepth = uint8_t( i + 1 );
	}
	entry.nPlanes = rState.szPlanes[iDepth];
	cached = entry;
	rOut = entry;
	return SIRBVHStatus::Success;
}

template<typename Q>
uint8_t bvhRestartPlanes( const Q&, const SIRAABB&, uint8_t nPlanes ) noexcept
{
	return nPlanes;
}

inline uint8_t bvhRestartPlanes( const SIRFrustum& rQuery, const SIRAABB& rBounds, uint8_t nPlanes ) noexcept
{
	classifyBVHFrustum( rQuery, rBounds, nPlanes );
	return nPlanes;
}

template<uint32_t N, typename Q>
SIRBVHStatus bvhRestartNext( const SIRBVHPagedView& rView, const Q& rQuery, SIRBVHRestartState<N>& rState, SIRBVHPageStackEntry& rOut, bool& rDone ) noexcept
{
	rDone = false;
	while ( rState.nDepth ) {
		const uint32_t iDepth = rState.nDepth - 1;
		if ( !rState.szRemaining[iDepth] ) {
			if ( rState.szCache[iDepth % N].nDepth == iDepth ) {
				rState.szCache[iDepth % N].nDepth = 255;
			}
			--rState.nDepth;
			continue;
		}
		SIRBVHPageStackEntry parent{};
		const SIRBVHStatus eStatus = bvhReplayAncestor( rView, rState, iDepth, parent );
		if ( eStatus != SIRBVHStatus::Success ) {
			return eStatus;
		}
		const SIRBVHPageView page = rView.pages.pData[parent.iPage];
		SIRBVHPageHeader header{};
		if ( !readBVHPageHeader( page, header ) ) {
			return SIRBVHStatus::InvalidTree;
		}
		uint32_t iSlot = 0;
		while ( !( rState.szRemaining[iDepth] & ( 1u << iSlot ) ) ) {
			++iSlot;
		}
		rState.szRemaining[iDepth] &= uint8_t( ~( 1u << iSlot ) );
		rState.szPath[iDepth] = uint8_t( iSlot );
		if ( iSlot >= header.nWidth ) {
			return SIRBVHStatus::InvalidTree;
		}
		SIRAABB bounds;
		uint16_t ref;
		if ( !decodeBVHChild( page.pBytes, header, bvhRefIndex( parent.iRef ), iSlot, bounds, ref ) || ref == SIR_BVH_Q_INVALID ) {
			return SIRBVHStatus::InvalidTree;
		}
		rOut = { parent.iPage, ref, uint8_t( iDepth + 1 ), bvhRestartPlanes( rQuery, bounds, parent.nPlanes ) };
		return SIRBVHStatus::Success;
	}
	rDone = true;
	return SIRBVHStatus::Success;
}

template<uint32_t N, typename Q>
SIRBVHPagedQueryResult queryBVHRestart( const SIRBVHPagedView& rView, const Q& rQuery, const SIRBVHQueryOptions& rOptions, SIRBVHQueryOutput output ) noexcept
{
	SIRBVHPagedQueryResult result{ SIRBVHStatus::Success, 0, 0, 0, 0 };
	if ( !bvhQueryValid( rQuery ) || !sirBVHRangeValid( rView.pages, rView.pages.nCount ) || !sirBVHRangeValid( output.ids, output.ids.nCount ) ) {
		result.eStatus = SIRBVHStatus::InvalidInput;
		return result;
	}
	if ( !sirBVHRangeValid( output.scratch.missingPages, output.scratch.missingPages.nCount ) ) {
		result.eStatus = SIRBVHStatus::InvalidInput;
		return result;
	}
	if ( rView.iRootPage == UINT32_MAX ) {
		if ( rView.pages.nCount ) {
			result.eStatus = SIRBVHStatus::InvalidTree;
		}
		return result;
	}
	SIRBVHPackRequirements req{};
	getBVHRestartScratch<N>( rView, req );
	SIRMathScratch scratch = output.scratch.traversal;
	if ( !scratch.pData || scratch.nBytes < req.nScratchBytes || uintptr_t( scratch.pData ) % req.nScratchAlignment ) {
		result.eStatus = SIRBVHStatus::InsufficientScratch;
		return result;
	}
	SIRBVHRestartState<N>& state = *::new ( scratch.pData ) SIRBVHRestartState<N>{};
	for ( uint32_t i = 0; i < N; ++i ) {
		state.szCache[i].nDepth = 255;
	}
	uint8_t *pSeen = reinterpret_cast<uint8_t *>( &state + 1 );
	memset( pSeen, 0, ( uint64_t( rView.pages.nCount ) + 7 ) / 8 );
	SIRBVHIDCollector collector{ output.ids };
	SIRBVHPageStackEntry entry{ rView.iRootPage, SIR_BVH_Q_INVALID, 0, 0x3f };
	uint64_t nLimit = 0, nVisited = 0;
	for ( uint32_t i = 0; i < rView.pages.nCount; ++i ) {
		const SIRBVHPageView page = rView.pages.pData[i];
		if ( !page.pBytes ) {
			++nLimit;
			continue;
		}
		SIRBVHPageHeader header{};
		if ( !readBVHPageHeader( page, header ) ) {
			result.eStatus = SIRBVHStatus::InvalidTree;
			return result;
		}
		nLimit += uint64_t( header.nNodes ) + header.nLinks + header.nPrimitives + 1;
	}
	for ( ;; ) {
		if ( ++nVisited > nLimit || entry.iPage >= rView.pages.nCount || entry.nDepth > 64 ) {
			result.eStatus = SIRBVHStatus::InvalidTree;
			return result;
		}
		const SIRBVHPageView page = rView.pages.pData[entry.iPage];
		if ( !page.pBytes ) {
			bvhRecordMissing( pSeen, entry.iPage, result, output.scratch.missingPages );
		} else {
			SIRBVHPageHeader h{};
			if ( !readBVHPageHeader( page, h ) ) {
				result.eStatus = SIRBVHStatus::InvalidTree;
				return result;
			}
			bool bVisit = true;
			if ( entry.iRef == SIR_BVH_Q_INVALID ) {
				bVisit = ( h.nRootMask & rOptions.nCategoryMask ) && bvhMatch( rQuery, bvhGridBounds( h ) );
				entry.iRef = h.iRoot;
			}
			if ( bVisit ) {
				if ( !bvhLocalRefValid( h, entry.iRef ) ) {
					result.eStatus = SIRBVHStatus::InvalidTree;
					return result;
				}
				const uint32_t type = bvhRefType( entry.iRef ), idx = bvhRefIndex( entry.iRef );
				if ( type == 1 ) {
					const uint32_t target = readBVHWord( page.pBytes + h.iLinks + 4 * idx, 4 );
					if ( target <= entry.iPage || target >= rView.pages.nCount ) {
						result.eStatus = SIRBVHStatus::InvalidTree;
						return result;
					}
					entry.iPage = target;
					entry.iRef = SIR_BVH_Q_INVALID;
					continue;
				}
				if ( type == 2 ) {
					for ( uint32_t j = 0; j < bvhLeafCount( entry.iRef ); ++j ) {
						const uint32_t iOrdinal = bvhLeafStart( entry.iRef ) + j;
						if ( !( bvhLeafMask( page.pBytes, h, iOrdinal ) & rOptions.nCategoryMask ) ) {
							continue;
						}
						uint32_t id;
						if ( !bvhPrimitiveID( page.pBytes, h, iOrdinal, id ) ) {
							result.eStatus = SIRBVHStatus::InvalidTree;
							return result;
						}
						if ( !collector( id, result ) ) {
							result.eStatus = SIRBVHStatus::Overflow;
							return result;
						}
					}
				} else if ( type == 0 ) {
					SIRAABB bounds[8]{};
					uint32_t mask = 0;
					uint8_t planes[8]{};
					for ( uint32_t j = 0; j < h.nWidth; ++j ) {
						uint16_t ref;
						if ( !decodeBVHChild( page.pBytes, h, idx, j, bounds[j], ref ) ) {
							result.eStatus = SIRBVHStatus::InvalidTree;
							return result;
						}
						if ( ref == SIR_BVH_Q_INVALID ) {
							continue;
						}
						if ( bvhRefType( ref ) == 0 && ref <= idx ) {
							result.eStatus = SIRBVHStatus::InvalidTree;
							return result;
						}
						if ( bvhChildMask( page.pBytes, h, idx, j ) & rOptions.nCategoryMask ) {
							mask |= 1u << j;
						}
					}
					mask = bvhMaskedCandidates( rQuery, page.pBytes, h, idx, bounds, mask, entry.nPlanes, planes );
					if ( mask ) {
						if ( entry.nDepth >= 64 || state.nDepth != entry.nDepth ) {
							result.eStatus = SIRBVHStatus::DepthLimit;
							return result;
						}
						state.szCache[entry.nDepth % N] = entry;
						state.szPlanes[entry.nDepth] = entry.nPlanes;
						state.szRemaining[entry.nDepth] = uint8_t( mask );
						++state.nDepth;
					}
				} else {
					result.eStatus = SIRBVHStatus::InvalidTree;
					return result;
				}
			}
		}
		bool bDone = false;
		const SIRBVHStatus eStatus = bvhRestartNext( rView, rQuery, state, entry, bDone );
		if ( eStatus != SIRBVHStatus::Success ) {
			result.eStatus = eStatus;
			return result;
		}
		if ( bDone ) {
			break;
		}
	}
	if ( result.nMissingRequired ) {
		result.eStatus = SIRBVHStatus::Incomplete;
	} else if ( result.nRequired > result.nWritten ) {
		result.eStatus = SIRBVHStatus::OutputTooSmall;
	}
	return result;
}
#endif
