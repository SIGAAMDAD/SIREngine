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

#ifndef __SIR_BVHUPDATE_H__
#define __SIR_BVHUPDATE_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Math/BVH/SIRBVHQuery.h>
#include <algorithm>

struct SIRBVHPrimitiveLocation
{
	uint32_t iPage;
	uint16_t iNode;
	uint8_t iSlot, nReserved;
};

struct SIRBVHDirtyInput
{
	SIRBVHInput input;
	SIRMathRange<const uint32_t> dirtyInputIndices;
	SIRMathRange<const SIRBVHPrimitiveLocation> locations;
};

struct SIRBVHUpdateOutput
{
	SIRMathRange<uint32_t> dirtyPages;
	uint32_t nWritten, nRequired;
};

struct SIRBVHUpdateBound
{
	SIRAABB box;
	uint8_t mask;
	bool used;
};

struct SIRBVHUpdateID
{
	uint32_t id, index;
	bool used;

	bool operator<( const SIRBVHUpdateID& b ) const noexcept
	{
		return id < b.id;
	}
};

struct SIRBVHUpdateInfo
{
	uint32_t nPrimitives, nMaxNodes, nMaxLinks, nMaxPrimitives, nMaxBytes;
};

inline SIRBVHStatus bvhUpdateInfo( const SIRBVHPagedView& v, SIRBVHUpdateInfo& info ) noexcept
{
	info = {};
	if ( !sirBVHRangeValid( v.pages, v.pages.nCount ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( !v.pages.nCount ) {
		return v.iRootPage == UINT32_MAX ? SIRBVHStatus::Success : SIRBVHStatus::InvalidTree;
	}
	if ( v.iRootPage != 0 ) {
		return SIRBVHStatus::InvalidTree;
	}
	for ( uint32_t i = 0; i < v.pages.nCount; ++i ) {
		const SIRBVHPageView p = v.pages.pData[i];
		if ( !p.pBytes ) {
			return SIRBVHStatus::Incomplete;
		}
		SIRBVHPageHeader h{};
		if ( !readBVHPageHeader( p, h ) ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( h.nPrimitives > UINT32_MAX - info.nPrimitives ) {
			return SIRBVHStatus::Overflow;
		}
		info.nPrimitives += h.nPrimitives;
		info.nMaxNodes = sirMax( info.nMaxNodes, uint32_t( h.nNodes ) );
		info.nMaxLinks = sirMax( info.nMaxLinks, uint32_t( h.nLinks ) );
		info.nMaxPrimitives = sirMax( info.nMaxPrimitives, uint32_t( h.nPrimitives ) );
		info.nMaxBytes = sirMax( info.nMaxBytes, h.nBytes );
	}
	return SIRBVHStatus::Success;
}

inline SIRBVHStatus getBVHPageRefitScratch( const SIRBVHPagedView& v, SIRBVHPackRequirements& out ) noexcept
{
	out = {};
	SIRBVHUpdateInfo i{};
	const SIRBVHStatus e = bvhUpdateInfo( v, i );
	if ( e != SIRBVHStatus::Success ) {
		return e;
	}
	const uint64_t bytes = uint64_t( i.nPrimitives ) * sizeof( SIRBVHUpdateID ) + ( uint64_t( v.pages.nCount ) + i.nMaxNodes ) * sizeof( SIRBVHUpdateBound ) +
		i.nMaxLinks + i.nMaxPrimitives + i.nMaxBytes + 64;
	if ( bytes > SIZE_MAX ) {
		return SIRBVHStatus::Overflow;
	}
	out.nScratchBytes = size_t( bytes );
	out.nScratchAlignment = alignof( SIRBVHUpdateBound );
	out.nAlignment = 64;
	out.nPages = v.pages.nCount;
	return SIRBVHStatus::Success;
}

inline void mergeBVHUpdateBound( SIRBVHUpdateBound& a, const SIRBVHUpdateBound& b, bool& first ) noexcept
{
	a.box = first ? b.box : sirUnion( a.box, b.box );
	a.mask |= b.mask;
	first = false;
}

inline bool bvhContains( const SIRAABB& a, const SIRAABB& b ) noexcept
{
	for ( uint32_t i = 0; i < 3; ++i ) {
		if ( a.min[i] > b.min[i] || a.max[i] < b.max[i] ) {
			return false;
		}
	}
	return true;
}

struct SIRBVHUpdateState
{
	const SIRBVHInput *pInput;
	const SIRBVHPagedView *pView;
	SIRBVHUpdateID *pIDs;
	SIRBVHUpdateBound *pRoots;
	SIRBVHUpdateBound *pNodes;
	uint8_t *pSeenLinks;
	uint8_t *pSeenPrimitives;
	uint8_t *pStaging;
};

inline SIRBVHUpdateID *findBVHUpdateID( SIRBVHUpdateState& s, uint32_t id ) noexcept
{
	uint32_t lo = 0, hi = s.pInput->bounds.nCount;
	while ( lo < hi ) {
		const uint32_t mid = lo + ( hi - lo ) / 2;
		if ( s.pIDs[mid].id < id ) {
			lo = mid + 1;
		} else {
			hi = mid;
		}
	}
	return lo < s.pInput->bounds.nCount && s.pIDs[lo].id == id ? s.pIDs + lo : nullptr;
}

inline bool bvhResolveUpdateBound(
	SIRBVHUpdateState& s,
	const SIRBVHPageHeader& h,
	const uint8_t *p,
	uint32_t page,
	uint16_t ref,
	SIRBVHUpdateBound& out,
	bool validate
) noexcept
{
	out = {};
	const uint32_t type = bvhRefType( ref ), idx = bvhRefIndex( ref );
	if ( !bvhLocalRefValid( h, ref ) || type == 3 ) {
		return false;
	}
	if ( type == 0 ) {
		SIRBVHUpdateBound& b = s.pNodes[idx];
		if ( b.used ) {
			return false;
		}
		b.used = true;
		out = b;
		return true;
	}
	if ( type == 1 ) {
		const uint32_t target = readBVHWord( p + h.iLinks + 4 * idx, 4 );
		if ( target <= page || target >= s.pView->pages.nCount || s.pSeenLinks[idx] || s.pRoots[target].used ) {
			return false;
		}
		s.pSeenLinks[idx] = 1;
		s.pRoots[target].used = true;
		out = s.pRoots[target];
		return true;
	}
	const uint32_t first = bvhLeafStart( ref ), n = bvhLeafCount( ref );
	bool initial = true;
	for ( uint32_t j = 0; j < n; ++j ) {
		const uint32_t ordinal = first + j;
		uint32_t id;
		if ( s.pSeenPrimitives[ordinal] || !bvhPrimitiveID( p, h, ordinal, id ) ) {
			return false;
		}
		SIRBVHUpdateID *mapped = findBVHUpdateID( s, id );
		if ( !mapped || mapped->used ) {
			return false;
		}
		mapped->used = true;
		s.pSeenPrimitives[ordinal] = 1;
		const uint8_t mask = ( h.nFlags & 1 ) ? bvhInputMask( *s.pInput, mapped->index ) : 0xff;
		if ( validate && bvhLeafMask( p, h, ordinal ) != mask ) {
			return false;
		}
		if ( !validate && ( h.nFlags & 1 ) ) {
			s.pStaging[h.iMasks + h.nNodes * h.nWidth + ordinal] = mask;
		}
		const SIRBVHUpdateBound b{ s.pInput->bounds.pData[mapped->index], mask, false };
		mergeBVHUpdateBound( out, b, initial );
	}
	return true;
}

// Process nodes backwards, computing exact descendant bounds. For validation
// verify all references and containment; for update re-encode into a private page.
inline bool bvhUpdatePageBounds( SIRBVHUpdateState& s, const SIRBVHPageHeader& h, const uint8_t *p, uint32_t page, bool validate ) noexcept
{
	for ( uint32_t i = 0; i < h.nNodes; ++i ) {
		s.pNodes[i] = {};
	}
	std::memset( s.pSeenLinks, 0, h.nLinks );
	std::memset( s.pSeenPrimitives, 0, h.nPrimitives );
	for ( uint32_t n = h.nNodes; n > 0; --n ) {
		const uint32_t idx = n - 1;
		SIRBVHUpdateBound& result = s.pNodes[idx];
		bool first = true;
		for ( uint32_t j = 0; j < h.nWidth; ++j ) {
			uint16_t ref;
			SIRAABB box{};
			if ( !decodeBVHChild( p, h, idx, j, box, ref ) ) {
				return false;
			}
			if ( ref == SIR_BVH_Q_INVALID ) {
				continue;
			}
			if ( bvhRefType( ref ) == 0 && ref <= idx ) {
				return false;
			}
			SIRBVHUpdateBound child{};
			if ( !bvhResolveUpdateBound( s, h, p, page, ref, child, validate ) ) {
				return false;
			}
			if ( validate && ( !bvhContains( box, child.box ) || bvhChildMask( p, h, idx, j ) != child.mask ) ) {
				return false;
			}
			mergeBVHUpdateBound( result, child, first );
		}
		if ( first ) {
			return false;
		}
	}
	SIRBVHUpdateBound& root = s.pRoots[page];
	if ( !bvhResolveUpdateBound( s, h, p, page, h.iRoot, root, validate ) ) {
		return false;
	}
	root.used = false;
	for ( uint32_t i = 0; i < h.nNodes; ++i ) {
		if ( !s.pNodes[i].used ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < h.nLinks; ++i ) {
		if ( !s.pSeenLinks[i] ) {
			return false;
		}
	}
	for ( uint32_t i = 0; i < h.nPrimitives; ++i ) {
		if ( !s.pSeenPrimitives[i] ) {
			return false;
		}
	}
	return !validate || ( bvhContains( bvhGridBounds( h ), root.box ) && h.nRootMask == root.mask );
}

// Re-encode a page from already validated topology, with exact node/leaf bounds.
inline bool bvhReencodePage( SIRBVHUpdateState& s, SIRBVHPageHeader h, const uint8_t *p, uint32_t page ) noexcept
{
	if ( !initBVHGrid( s.pRoots[page].box, h ) ) {
		return false;
	}
	h.nRootMask = s.pRoots[page].mask;
	writeBVHPageHeader( s.pStaging, h );
	const uint32_t w = h.nWidth, n = h.nPrecision / 8;
	for ( uint32_t i = 0; i < h.nNodes; ++i ) {
		uint8_t *node = s.pStaging + h.iNodes + i * bvhNodeBytes( h.nWidth, h.nPrecision );
		for ( uint32_t j = 0; j < w; ++j ) {
			const uint16_t ref = uint16_t( readBVHWord( node + 6 * w * n + 2 * j, 2 ) );
			if ( ref == SIR_BVH_Q_INVALID ) {
				continue;
			}
			SIRBVHUpdateBound b{};
			const uint32_t type = bvhRefType( ref ), idx = bvhRefIndex( ref );
			if ( type == 0 ) {
				b = s.pNodes[idx];
			} else if ( type == 1 ) {
				b = s.pRoots[readBVHWord( p + h.iLinks + 4 * idx, 4 )];
			} else {
				bool first = true;
				for ( uint32_t k = 0; k < bvhLeafCount( ref ); ++k ) {
					uint32_t id;
					if ( !bvhPrimitiveID( p, h, bvhLeafStart( ref ) + k, id ) ) {
						return false;
					}
					SIRBVHUpdateID *m = findBVHUpdateID( s, id );
					if ( !m ) {
						return false;
					}
					const SIRBVHUpdateBound c{
						s.pInput->bounds.pData[m->index],
						( h.nFlags & 1 ) ? bvhInputMask( *s.pInput, m->index ) : uint8_t( 0xff ),
						false
					};
					mergeBVHUpdateBound( b, c, first );
				}
			}
			for ( uint32_t a = 0; a < 3; ++a ) {
				uint32_t lo, hi;
				if ( quantizeLower( b.box.min[a], h.szOrigin[a], h.szScale[a], h.nPrecision, lo ) != SIRPackStatus::Ok ||
					 quantizeUpper( b.box.max[a], h.szOrigin[a], h.szScale[a], h.nPrecision, hi ) != SIRPackStatus::Ok ) {
					return false;
				}
				writeBVHWord( node + ( ( 2 * a ) * w + j ) * n, n, lo );
				writeBVHWord( node + ( ( 2 * a + 1 ) * w + j ) * n, n, hi );
			}
			if ( h.nFlags & 1 ) {
				s.pStaging[h.iMasks + i * w + j] = b.mask;
			}
		}
	}
	return true;
}

inline SIRBVHStatus processBVHPageUpdate(
	const SIRBVHPagedView& v,
	const SIRBVHInput& in,
	SIRMathScratch scratch,
	SIRBVHPagedStorage *candidate,
	SIRBVHUpdateOutput *output
) noexcept
{
	if ( !validBVHInput( in ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	SIRBVHUpdateInfo info{};
	SIRBVHStatus e = bvhUpdateInfo( v, info );
	if ( e != SIRBVHStatus::Success ) {
		return e;
	}
	if ( info.nPrimitives != in.bounds.nCount ) {
		return candidate ? SIRBVHStatus::RebuildRequired : SIRBVHStatus::InvalidTree;
	}
	if ( !v.pages.nCount ) {
		return SIRBVHStatus::Success;
	}
	SIRBVHPackRequirements req{};
	e = getBVHPageRefitScratch( v, req );
	if ( e != SIRBVHStatus::Success ) {
		return e;
	}
	if ( !scratch.pData || scratch.nBytes < req.nScratchBytes || uintptr_t( scratch.pData ) % req.nScratchAlignment ) {
		return SIRBVHStatus::InsufficientScratch;
	}
	SIRBVHUpdateBound *roots = static_cast<SIRBVHUpdateBound *>( scratch.pData );
	SIRBVHUpdateBound *nodes = roots + v.pages.nCount;
	SIRBVHUpdateID *ids = reinterpret_cast<SIRBVHUpdateID *>( nodes + info.nMaxNodes );
	uint8_t *links = reinterpret_cast<uint8_t *>( ids + info.nPrimitives );
	SIRBVHUpdateState s{ &in, &v, ids, roots, nodes, links, links + info.nMaxLinks, links + info.nMaxLinks + info.nMaxPrimitives };
	for ( uint32_t i = 0; i < v.pages.nCount; ++i ) {
		::new ( roots + i ) SIRBVHUpdateBound{};
	}
	for ( uint32_t i = 0; i < info.nMaxNodes; ++i ) {
		::new ( nodes + i ) SIRBVHUpdateBound{};
	}
	for ( uint32_t i = 0; i < info.nPrimitives; ++i ) {
		if ( !sirIsValid( in.bounds.pData[i] ) ) {
			return SIRBVHStatus::InvalidInput;
		}
		::new ( ids + i ) SIRBVHUpdateID{ bvhInputID( in, i ), i, false };
	}
	std::sort( ids, ids + info.nPrimitives );
	for ( uint32_t i = 1; i < info.nPrimitives; ++i ) {
		if ( ids[i].id == ids[i - 1].id ) {
			return SIRBVHStatus::InvalidInput;
		}
	}
	for ( uint32_t i = v.pages.nCount; i > 0; --i ) {
		const uint32_t page = i - 1;
		const SIRBVHPageView p = v.pages.pData[page];
		SIRBVHPageHeader h{};
		if ( !readBVHPageHeader( p, h ) ) {
			return SIRBVHStatus::InvalidTree;
		}
		if ( candidate ) {
			const uintptr_t base = uintptr_t( candidate->bytes.pData ), address = uintptr_t( p.pBytes );
			if ( address < base || address - base > candidate->bytes.nCount || p.nBytes > candidate->bytes.nCount - ( address - base ) ) {
				return SIRBVHStatus::InvalidInput;
			}
			std::memcpy( s.pStaging, p.pBytes, p.nBytes );
		}
		if ( !bvhUpdatePageBounds( s, h, p.pBytes, page, !candidate ) ) {
			return candidate ? SIRBVHStatus::RebuildRequired : SIRBVHStatus::InvalidTree;
		}
		if ( candidate ) {
			if ( !bvhReencodePage( s, h, p.pBytes, page ) ) {
				return SIRBVHStatus::RebuildRequired;
			}
			if ( std::memcmp( s.pStaging, p.pBytes, p.nBytes ) != 0 ) {
				std::memcpy( candidate->bytes.pData + ( uintptr_t( p.pBytes ) - uintptr_t( candidate->bytes.pData ) ), s.pStaging, p.nBytes );
				if ( output->nWritten < output->dirtyPages.nCount ) {
					output->dirtyPages.pData[output->nWritten++] = page;
				}
				++output->nRequired;
			}
		}
	}
	for ( uint32_t i = 1; i < v.pages.nCount; ++i ) {
		if ( !roots[i].used ) {
			return SIRBVHStatus::InvalidTree;
		}
	}
	for ( uint32_t i = 0; i < info.nPrimitives; ++i ) {
		if ( !ids[i].used ) {
			return SIRBVHStatus::InvalidTree;
		}
	}
	return output && output->nWritten < output->nRequired ? SIRBVHStatus::OutputTooSmall : SIRBVHStatus::Success;
}

inline SIRBVHStatus validateBVHPages( const SIRBVHPagedView& v, const SIRBVHInput& in, SIRMathScratch scratch ) noexcept
{
	return processBVHPageUpdate( v, in, scratch, nullptr, nullptr );
}

inline SIRBVHStatus refitBVHPages( const SIRBVHDirtyInput& in, SIRBVHPagedStorage& candidate, SIRMathScratch scratch, SIRBVHUpdateOutput& out ) noexcept
{
	out.nWritten = out.nRequired = 0;
	if ( !sirBVHRangeValid( out.dirtyPages, out.dirtyPages.nCount ) || !sirBVHRangeValid( in.dirtyInputIndices, in.dirtyInputIndices.nCount ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	for ( uint32_t i = 0; i < in.dirtyInputIndices.nCount; ++i ) {
		if ( in.dirtyInputIndices.pData[i] >= in.input.bounds.nCount ) {
			return SIRBVHStatus::InvalidInput;
		}
	}
	// Full topology-preserving refit fallback: optional dirty locations are not required.
	// Candidate may be partially written on error; caller never publishes failed output.
	const SIRBVHPagedView v = getBVHPagedView( candidate );
	return processBVHPageUpdate( v, in.input, scratch, &candidate, &out );
}
#endif
