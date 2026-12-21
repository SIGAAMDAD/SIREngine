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
#include <Core/Math/BVH/SIRBVHPageBuilder.h>

struct SIRBVHPageRecord
{
	uint32_t iPage = UINT32_MAX;
	uint16_t iRef = SIR_BVH_Q_INVALID;
	uint8_t nMask = 0;
};

struct SIRBVHPagePlanRecord
{
	SIRBVHPageHeader header{};
	uint32_t iOffset = 0;
	uint32_t iRoot = 0;
	uint32_t nLinksWritten = 0;
	uint32_t nMinID = UINT32_MAX;
	uint32_t nMaxID = 0;
};

struct SIRBVHPageBuilder::SIRPlanState
{
	SIRBVHInput input{};
	SIRBVHPackOptions options{};
	SIRBVHBuildState binary{};
	SIRBVHPageRecord *pRecords = nullptr;
	SIRBVHPagePlanRecord *pPages = nullptr;
	uint32_t nPages = 0;
	uint32_t nBytes = 0;
};

bool validBVHPackOptions( const SIRBVHPackOptions& o ) noexcept
{
	if ( !bvhPageFormat( o.nWidth, o.nPrecision, 0 ) || o.nIndexMode > 2 ) {
		return false;
	}
	if ( !o.build.nMaxLeafPrimitives || o.build.nMaxLeafPrimitives > 4 || o.build.nMaxDepth > 64 ) {
		return false;
	}
	SIRBVHPageHeader h{};
	h.nWidth = o.nWidth;
	h.nPrecision = o.nPrecision;
	h.nFlags = o.bCategoryMasks ? 1 : 0;
	h.nNodes = 1;
	h.nLinks = o.nWidth;
	return bvhPageLayout( h ) && h.nBytes <= o.nPageBytes;
}

SIRBVHStatus getBVHPackScratch( uint32_t n, const SIRBVHPackOptions& o, SIRBVHPackRequirements& out ) noexcept
{
	out = {};
	if ( !validBVHPackOptions( o ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( n > 0x7fffffffu ) {
		return SIRBVHStatus::Overflow;
	}
	const uint64_t nRecords = n ? uint64_t( n ) * 2 - 1 : 0;
	const uint64_t nScratch = sizeof( SIRBVHPageBuilder::SIRPlanState ) + uint64_t( n ) * 8 +
		nRecords * ( sizeof( SIRBVHBinaryBuildNode ) + sizeof( SIRBVHPageRecord ) + sizeof( SIRBVHPagePlanRecord ) ) + 64;
	if ( nScratch > SIZE_MAX ) {
		return SIRBVHStatus::Overflow;
	}
	out.nScratchBytes = size_t( nScratch );
	out.nScratchAlignment = alignof( SIRBVHPageBuilder::SIRPlanState );
	out.nAlignment = 64;
	return SIRBVHStatus::Success;
}

uint32_t bvhInputID( const SIRBVHInput& in, uint32_t i ) noexcept
{
	return in.ids.nCount ? in.ids.pData[i] : i;
}

uint8_t bvhInputMask( const SIRBVHInput& in, uint32_t i ) noexcept
{
	return in.masks.nCount ? in.masks.pData[i] : 0xff;
}

bool validBVHInput( const SIRBVHInput& in ) noexcept
{
	const uint32_t n = in.bounds.nCount;
	if ( !sirBVHRangeValid( in.bounds, n ) ) {
		return false;
	}
	if ( in.ids.nCount && ( in.ids.nCount != n || !in.ids.pData ) ) {
		return false;
	}
	if ( in.masks.nCount && ( in.masks.nCount != n || !in.masks.pData ) ) {
		return false;
	}
	return true;
}

void SIRBVHPageBuilder::buildMasks( SIRPlanState& s ) noexcept
{
	for ( uint32_t i = s.binary.used; i > 0; --i ) {
		const SIRBVHBinaryBuildNode& b = s.binary.nodes[i - 1];
		uint8_t m = 0;
		if ( b.nLeft == SIR_BVH_INVALID_REF ) {
			for ( uint32_t j = 0; j < b.nCount; ++j ) {
				m |= bvhInputMask( s.input, s.binary.ids[b.nFirst + j] );
			}
		} else {
			m = s.pRecords[b.nLeft].nMask | s.pRecords[b.nRight].nMask;
		}
		s.pRecords[i - 1].nMask = s.options.bCategoryMasks ? m : 0xff;
	}
}

// Add a node or leaf in place of one reserved outgoing link. A page can always
// fall back to a new subtree page rather than extending an unrepresentable grid.
bool SIRBVHPageBuilder::tryPlace( SIRPlanState& s, uint32_t r, uint32_t iPage, bool bRoot ) noexcept
{
	SIRBVHPagePlanRecord& p = s.pPages[iPage];
	SIRBVHPageHeader h = p.header;
	if ( !bRoot ) {
		--h.nLinks;
	}
	uint32_t f[8]{};
	const uint32_t n = SIRBVHBinaryBuilder::getFrontier( s.binary.nodes, r, h.nWidth, f );
	uint32_t lo = p.nMinID;
	uint32_t hi = p.nMaxID;
	uint16_t ref{};
	if ( n ) {
		if ( h.nNodes == 16384 || h.nLinks + n > 16384 ) {
			return false;
		}
		ref = bvhNodeRef( h.nNodes++ );
		h.nLinks = uint16_t( h.nLinks + n );
	} else {
		const SIRBVHBinaryBuildNode& b = s.binary.nodes[r];
		ref = bvhLeafRef( h.nPrimitives, b.nCount );
		if ( ref == SIR_BVH_Q_INVALID ) {
			return false;
		}
		for ( uint32_t j = 0; j < b.nCount; ++j ) {
			const uint32_t id = bvhInputID( s.input, s.binary.ids[b.nFirst + j] );
			if ( h.nFlags & 4 ) {
				if ( h.nPrimitives + j == 0 ) {
					lo = id;
				}
				if ( uint64_t( lo ) + h.nPrimitives + j != id ) {
					return false;
				}
			} else {
				lo = sirMin( lo, id );
			}
			hi = sirMax( hi, id );
		}
		if ( ( h.nFlags & 2 ) && hi - lo > 65535u ) {
			return false;
		}
		h.nPrimitives = uint16_t( h.nPrimitives + b.nCount );
	}
	if ( !bvhPageLayout( h ) || h.nBytes > s.options.nPageBytes ) {
		return false;
	}
	p.header = h;
	p.nMinID = lo;
	p.nMaxID = hi;
	s.pRecords[r].iPage = iPage;
	s.pRecords[r].iRef = ref;
	return true;
}

SIRBVHStatus SIRBVHPageBuilder::placeSubtree( SIRPlanState& s, uint32_t r, uint32_t parent, bool root ) noexcept
{
	uint32_t page = parent;
	if ( root || !tryPlace( s, r, page, false ) ) {
		page = s.nPages++;
		SIRBVHPagePlanRecord& p = s.pPages[page];
		p.iRoot = r;
		p.header.nWidth = s.options.nWidth;
		p.header.nPrecision = s.options.nPrecision;
		p.header.nFlags = uint8_t( ( s.options.bCategoryMasks ? 1 : 0 ) | ( s.options.nIndexMode == 1 ? 2 : s.options.nIndexMode == 2 ? 4 : 0 ) );
		p.header.nVersion = 1;
		p.header.nRootMask = s.pRecords[r].nMask;
		if ( !initBVHGrid( s.binary.nodes[r].box, p.header ) ) {
			return SIRBVHStatus::GridOverflow;
		}
		if ( !tryPlace( s, r, page, true ) ) {
			return SIRBVHStatus::InsufficientStorage;
		}
		p.header.iRoot = s.pRecords[r].iRef;
	}
	uint32_t f[8]{};
	const uint32_t n = SIRBVHBinaryBuilder::getFrontier( s.binary.nodes, r, s.options.nWidth, f );
	for ( uint32_t i = 0; i < n; ++i ) {
		const SIRBVHStatus e = placeSubtree( s, f[i], page, false );
		if ( e != SIRBVHStatus::Success ) {
			return e;
		}
	}
	return SIRBVHStatus::Success;
}

SIRBVHPageBuilder::SIRBVHPageBuilder( const SIRBVHBuildPlan& rPlan ) noexcept
	: m_Plan( rPlan )
{
}

SIRBVHStatus SIRBVHPageBuilder::plan( const SIRBVHInput& in, const SIRBVHPackOptions& o, SIRMathScratch scratch, SIRBVHBuildPlan& out ) noexcept
{
	m_Plan = {};
	out = {};
	SIRBVHPackRequirements req{};
	SIRBVHStatus e = getBVHPackScratch( in.bounds.nCount, o, req );
	if ( e != SIRBVHStatus::Success ) {
		return e;
	}
	if ( !validBVHInput( in ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( !scratch.pData || scratch.nBytes < req.nScratchBytes || uintptr_t( scratch.pData ) % req.nScratchAlignment ) {
		return SIRBVHStatus::InsufficientScratch;
	}
	SIRPlanState& s = *::new ( scratch.pData ) SIRPlanState{};
	s.input = in;
	s.options = o;
	const uint32_t n = in.bounds.nCount;
	if ( n ) {
		const uint32_t nRecords = n * 2 - 1;
		uint32_t *pIDs = reinterpret_cast<uint32_t *>( &s + 1 );
		uint32_t *pTemp = pIDs + n;
		SIRBVHBinaryBuildNode *pNodes = reinterpret_cast<SIRBVHBinaryBuildNode *>( pTemp + n );
		s.pRecords = reinterpret_cast<SIRBVHPageRecord *>( pNodes + nRecords );
		s.pPages = reinterpret_cast<SIRBVHPagePlanRecord *>( s.pRecords + nRecords );
		for ( uint32_t i = 0; i < n; ++i ) {
			if ( !sirIsValid( in.bounds.pData[i] ) ) {
				return SIRBVHStatus::InvalidInput;
			}
			::new ( pIDs + i ) uint32_t( i );
			::new ( pTemp + i ) uint32_t( 0 );
		}
		for ( uint32_t i = 0; i < nRecords; ++i ) {
			::new ( pNodes + i ) SIRBVHBinaryBuildNode{};
			::new ( s.pRecords + i ) SIRBVHPageRecord{};
			::new ( s.pPages + i ) SIRBVHPagePlanRecord{};
		}
		s.binary = { in.bounds.pData, pIDs, pTemp, pNodes, 0, o.build };
		uint32_t root{};
		SIRBVHBinaryBuilder builder( s.binary );
		if ( !builder.build( 0, n, 0, root ) ) {
			return SIRBVHStatus::DepthLimit;
		}
		buildMasks( s );
		e = placeSubtree( s, root, 0, true );
		if ( e != SIRBVHStatus::Success ) {
			return e;
		}
		uint64_t nBytes = 0;
		for ( uint32_t i = 0; i < s.nPages; ++i ) {
			SIRBVHPagePlanRecord& p = s.pPages[i];
			p.iOffset = uint32_t( nBytes );
			p.header.iPrimitiveBase = ( p.header.nFlags & 6 ) && p.header.nPrimitives ? p.nMinID : 0;
			nBytes += p.header.nBytes;
			if ( nBytes > UINT32_MAX ) {
				return SIRBVHStatus::Overflow;
			}
		}
		s.nBytes = uint32_t( nBytes );
	}
	req.nBytes = s.nBytes;
	req.nPages = s.nPages;
	m_Plan = { { &s, req.nScratchBytes }, req };
	out = m_Plan;
	return SIRBVHStatus::Success;
}

SIRBVHStatus SIRBVHPageBuilder::emitNode( const SIRPlanState& s, uint32_t r, uint8_t *bytes, uint32_t *pLinks ) noexcept
{
	const SIRBVHPageRecord& record = s.pRecords[r];
	const SIRBVHPagePlanRecord& p = s.pPages[record.iPage];
	const SIRBVHPageHeader& h = p.header;
	uint8_t *page = bytes + p.iOffset;
	const uint32_t w = h.nWidth;
	const uint32_t n = h.nPrecision / 8;
	const SIRBVHBinaryBuildNode& b = s.binary.nodes[r];
	if ( bvhRefType( record.iRef ) == 2 ) {
		const uint32_t first = bvhLeafStart( record.iRef );
		for ( uint32_t j = 0; j < b.nCount; ++j ) {
			const uint32_t idx = s.binary.ids[b.nFirst + j];
			const uint32_t id = bvhInputID( s.input, idx );
			if ( !( h.nFlags & 4 ) ) {
				const uint32_t nID = ( h.nFlags & 2 ) ? 2 : 4;
				writeBVHWord( page + h.iPrimitiveIndices + nID * ( first + j ), nID, id - h.iPrimitiveBase );
			}
			if ( h.nFlags & 1 ) {
				page[h.iMasks + h.nNodes * w + first + j] = bvhInputMask( s.input, idx );
			}
		}
		return SIRBVHStatus::Success;
	}
	uint32_t f[8]{};
	const uint32_t count = SIRBVHBinaryBuilder::getFrontier( s.binary.nodes, r, w, f );
	const uint32_t iNode = bvhRefIndex( record.iRef );
	uint8_t *node = page + h.iNodes + iNode * bvhNodeBytes( h.nWidth, h.nPrecision );
	for ( uint32_t j = 0; j < w; ++j ) {
		uint16_t child = SIR_BVH_Q_INVALID;
		if ( j < count ) {
			const SIRBVHPageRecord& c = s.pRecords[f[j]];
			child = c.iRef;
			if ( c.iPage != record.iPage ) {
				uint32_t& link = *pLinks;
				if ( link >= h.nLinks ) {
					return SIRBVHStatus::InvalidTree;
				}
				child = bvhExternalRef( link );
				writeBVHWord( page + h.iLinks + 4 * link++, 4, c.iPage );
			}
			const SIRAABB& box = s.binary.nodes[f[j]].box;
			for ( uint32_t a = 0; a < 3; ++a ) {
				uint32_t lo{};
				uint32_t hi{};
				if ( quantizeLower( box.min[a], h.szOrigin[a], h.szScale[a], h.nPrecision, lo ) != SIRPackStatus::Ok ||
					 quantizeUpper( box.max[a], h.szOrigin[a], h.szScale[a], h.nPrecision, hi ) != SIRPackStatus::Ok ) {
					return SIRBVHStatus::GridOverflow;
				}
				writeBVHWord( node + ( ( 2 * a ) * w + j ) * n, n, lo );
				writeBVHWord( node + ( ( 2 * a + 1 ) * w + j ) * n, n, hi );
			}
			if ( h.nFlags & 1 ) {
				page[h.iMasks + iNode * w + j] = c.nMask;
			}
		}
		writeBVHWord( node + 6 * w * n + 2 * j, 2, child );
	}
	return SIRBVHStatus::Success;
}

SIRBVHStatus SIRBVHPageBuilder::emit( const SIRBVHInput& in, SIRBVHPagedStorage& out ) const noexcept
{
	out.iRootPage = UINT32_MAX;
	out.nUsedPages = out.nUsedBytes = 0;
	if ( !m_Plan.plan.pData || m_Plan.plan.nBytes < sizeof( SIRBVHPageBuilder::SIRPlanState ) ) {
		return SIRBVHStatus::InvalidInput;
	}
	const SIRPlanState& s = *static_cast<const SIRPlanState *>( m_Plan.plan.pData );
	const bool bSameBounds = in.bounds.pData == s.input.bounds.pData && in.bounds.nCount == s.input.bounds.nCount;
	const bool bSameIDs = in.ids.pData == s.input.ids.pData && in.ids.nCount == s.input.ids.nCount;
	const bool bSameMasks = in.masks.pData == s.input.masks.pData && in.masks.nCount == s.input.masks.nCount;
	if ( !bSameBounds || !bSameIDs || !bSameMasks ) {
		return SIRBVHStatus::InvalidInput;
	}
	if ( !sirBVHRangeValid( out.bytes, s.nBytes ) || !sirBVHRangeValid( out.pages, s.nPages ) || uintptr_t( out.bytes.pData ) % 64 ) {
		return SIRBVHStatus::InsufficientStorage;
	}
	if ( !s.nPages ) {
		return SIRBVHStatus::Success;
	}
	// Use the unused binary partition workspace for temporary link cursors only
	// when it has room. Instead, emit link indices in deterministic node order
	// by using the output directory's size field as a staging cursor.
	std::memset( out.bytes.pData, 0, s.nBytes );
	for ( uint32_t i = 0; i < s.nPages; ++i ) {
		writeBVHPageHeader( out.bytes.pData + s.pPages[i].iOffset, s.pPages[i].header );
		out.pages.pData[i] = { out.bytes.pData + s.pPages[i].iOffset, 0 };
	}
	// Per-page cursors are stored in the zeroed link array's staging directory;
	// node emitter accepts a cursor reference rather than allocating a new array.
	for ( uint32_t r = 0; r < s.binary.used; ++r ) {
		const SIRBVHPageRecord& record = s.pRecords[r];
		if ( record.iPage == UINT32_MAX ) {
			continue;
		}
		uint32_t cursor = out.pages.pData[record.iPage].nBytes;
		// emit helper uses a cursor for this page (not a whole array).
		const SIRBVHStatus e = emitNode( s, r, out.bytes.pData, &cursor );
		if ( e != SIRBVHStatus::Success ) {
			return e;
		}
		out.pages.pData[record.iPage].nBytes = cursor;
	}
	for ( uint32_t i = 0; i < s.nPages; ++i ) {
		if ( out.pages.pData[i].nBytes != s.pPages[i].header.nLinks ) {
			return SIRBVHStatus::InvalidTree;
		}
		out.pages.pData[i].nBytes = s.pPages[i].header.nBytes;
	}
	out.iRootPage = 0;
	out.nUsedBytes = s.nBytes;
	out.nUsedPages = s.nPages;
	return SIRBVHStatus::Success;
}

SIRBVHPagedView getBVHPagedView( const SIRBVHPagedStorage& s ) noexcept
{
	if ( !sirBVHRangeValid( s.pages, s.nUsedPages ) ) {
		// A root with no directory entries is rejected as an invalid tree.
		return { { nullptr, 0 }, 0 };
	}
	return { { s.pages.pData, s.nUsedPages }, s.iRootPage };
}

SIRBVHStatus planBVHPages( const SIRBVHInput& in, const SIRBVHPackOptions& o, SIRMathScratch scratch, SIRBVHBuildPlan& out ) noexcept
{
	SIRBVHPageBuilder builder;
	return builder.plan( in, o, scratch, out );
}

SIRBVHStatus emitBVHPages( const SIRBVHBuildPlan& plan, const SIRBVHInput& in, SIRBVHPagedStorage& out ) noexcept
{
	const SIRBVHPageBuilder builder( plan );
	return builder.emit( in, out );
}
