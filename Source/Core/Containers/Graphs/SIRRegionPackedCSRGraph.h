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

#ifndef __SIR_REGIONPACKEDCSRGRAPH_H__
#define __SIR_REGIONPACKEDCSRGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Graphs/SIRCSRGraph.h>
#include <Core/Containers/Detail/SIRPackedOps.h>

// Block-local destination bases and widths, word-aligned region starts.
// Each block contains a fixed number of source rows, with exact edge ordering.
class SIRRegionPackedCSRGraph
{
public:
	explicit SIRRegionPackedCSRGraph( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Rows( pAllocator ),
		  m_Regions( pAllocator ),
		  m_Words( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRRegionPackedCSRGraph, CAN_FALLIBLE_COPY>::Type;

	SIRRegionPackedCSRGraph( CopyArgument rOther )
		: SIRRegionPackedCSRGraph( rOther.m_Rows.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRRegionPackedCSRGraph( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRRegionPackedCSRGraph( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRRegionPackedCSRGraph& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRRegionPackedCSRGraph *pDestination, const SIRRegionPackedCSRGraph& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRRegionPackedCSRGraph( rSource.m_Rows.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRRegionPackedCSRGraph();
		return false;
	}

	bool try_copy_from( const SIRRegionPackedCSRGraph& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRRegionPackedCSRGraph replacement( m_Rows.get_allocator() );
		if ( !replacement.m_Rows.try_copy_from( rOther.m_Rows ) ) {
			return false;
		}
		if ( !replacement.m_Regions.try_copy_from( rOther.m_Regions ) ) {
			return false;
		}
		if ( !replacement.m_Words.try_copy_from( rOther.m_Words ) ) {
			return false;
		}
		replacement.m_nShift = rOther.m_nShift;
		replacement.m_bSorted = rOther.m_bSorted;
		*this = std::move( replacement );
		return true;
	}
	SIRRegionPackedCSRGraph( SIRRegionPackedCSRGraph&& rOther ) noexcept
		: SIRRegionPackedCSRGraph( rOther.m_Rows.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRRegionPackedCSRGraph& operator=( SIRRegionPackedCSRGraph&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Rows = std::move( rOther.m_Rows );
			m_Regions = std::move( rOther.m_Regions );
			m_Words = std::move( rOther.m_Words );
			m_nShift = std::exchange( rOther.m_nShift, 0u );
			m_bSorted = std::exchange( rOther.m_bSorted, false );
		}
		return *this;
	}

	~SIRRegionPackedCSRGraph( void ) noexcept = default;


	template <typename Offset>
	bool try_build( const SIRCSRGraph<Offset>& rGraph, uint32_t nRowsPerRegion, bool bNativeWidth = false ) noexcept
	{
		if ( nRowsPerRegion == 0 || ( nRowsPerRegion & ( nRowsPerRegion - 1 ) ) != 0 ) {
			return false;
		}
		SIRRegionPackedCSRGraph replacement( m_Rows.get_allocator() );
		const uint32_t nVertices = rGraph.vertex_count();
		const uint32_t nRegions = ( uint32_t )( ( uint64_t( nVertices ) + nRowsPerRegion - 1 ) / nRowsPerRegion );
		bool eResult = replacement.m_Rows.resize( nVertices + 1 );
		if ( eResult ) {
			eResult = replacement.m_Regions.resize( nRegions );
		}
		if ( !eResult ) {
			return eResult;
		}
		const SIRSpan<const Offset> rOffsets = rGraph.row_offsets();
		const SIRSpan<const uint32_t> rEdges = rGraph.edge_destinations();
		for ( uint32_t i = 0; i < rOffsets.size(); ++i ) {
			replacement.m_Rows[i] = ( uint32_t )rOffsets[i];
		}
		uint64_t nWords = 0;
		for ( uint32_t i = 0; i < nRegions; ++i ) {
			const uint32_t iFirst = i * nRowsPerRegion, iLast = ( uint32_t )std::min( uint64_t( nVertices ), uint64_t( iFirst ) + nRowsPerRegion );
			const uint32_t iBegin = replacement.m_Rows[iFirst], iEnd = replacement.m_Rows[iLast];
			uint32_t nMin = UINT32_MAX, nMax = 0;
			for ( uint32_t j = iBegin; j < iEnd; ++j ) {
				nMin = std::min( nMin, rEdges[j] );
				nMax = std::max( nMax, rEdges[j] );
			}
			if ( iBegin == iEnd ) {
				nMin = 0;
			}
			uint32_t nBits = 1;
			while ( nBits < 32 && ( uint64_t( 1 ) << nBits ) <= uint64_t( nMax ) - nMin ) {
				++nBits;
			}
			if ( bNativeWidth ) {
				nBits = nBits <= 8 ? 8 : nBits <= 16 ? 16 : 32;
			}
			if ( nWords > UINT32_MAX ) {
				return false;
			}
			replacement.m_Regions[i] = { iBegin, ( uint32_t )nWords, nMin, nBits, SIRPackedOps::mask( nBits ) };
			nWords += ( uint64_t( iEnd - iBegin ) * nBits + 63 ) / 64;
		}
		if ( nWords >= UINT32_MAX ) {
			return false;
		}
		eResult = replacement.m_Words.resize( ( uint32_t )nWords + 1 );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nRegions; ++i ) {
			const Region& rRegion = replacement.m_Regions[i];
			const uint32_t iEnd = i + 1 < nRegions ? replacement.m_Regions[i + 1].iFirst : ( uint32_t )rEdges.size();
			if ( iEnd != rRegion.iFirst ) {
				SIRCSROperations::pack_destinations( SIRSpan<const uint32_t>( rEdges.data() + rRegion.iFirst, iEnd - rRegion.iFirst ),
					rRegion.iBase,
					rRegion.nBits,
					replacement.m_Words.data() + rRegion.iWord );
			}
		}
		m_Rows.swap( replacement.m_Rows );
		m_Regions.swap( replacement.m_Regions );
		m_Words.swap( replacement.m_Words );
		m_nShift = 0;
		for ( uint32_t n = nRowsPerRegion; n > 1; n >>= 1 ) {
			++m_nShift;
		}
		m_bSorted = rGraph.is_sorted();
		return true;
	}

	bool empty( void ) const noexcept
	{
		return vertex_count() == 0;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_Rows.empty() ? 0 : m_Rows.size() - 1;
	}

	uint32_t edge_count( void ) const noexcept
	{
		return m_Rows.empty() ? 0 : m_Rows.back();
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRGraphNeighborCursor() );
		return { m_Rows[iVertex], m_Rows[iVertex + 1], iVertex >> m_nShift, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		if ( rCursor.iPosition == rCursor.iLimit ) {
			return false;
		}
		iNeighbor = read( m_Regions[rCursor.iBase], rCursor.iPosition++ );
		return true;
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		SIRGraphNeighborCursor cursor = begin_neighbors( iSource );
		const Region& rRegion = m_Regions[cursor.iBase];
		if ( iDestination < rRegion.iBase || uint64_t( iDestination - rRegion.iBase ) > rRegion.nMask ) {
			return false;
		}
		if ( m_bSorted && uint64_t( cursor.iLimit - cursor.iPosition ) * rRegion.nBits > 64 ) {
			uint32_t iFirst = cursor.iPosition;
			uint32_t iLast = cursor.iLimit;
			while ( iFirst < iLast ) {
				const uint32_t iMiddle = iFirst + ( iLast - iFirst ) / 2;
				if ( read( rRegion, iMiddle ) < iDestination ) {
					iFirst = iMiddle + 1;
				} else {
					iLast = iMiddle;
				}
			}
			return iFirst < cursor.iLimit && read( rRegion, iFirst ) == iDestination;
		}
		return SIRCSROperations::contains_packed(
			{ m_Words.data() + rRegion.iWord, uint64_t( cursor.iPosition - rRegion.iFirst ) * rRegion.nBits, cursor.iLimit - cursor.iPosition, rRegion.nBits },
			iDestination - rRegion.iBase );
	}

private:
	struct Region
	{
		uint32_t iFirst = 0, iWord = 0, iBase = 0, nBits = 1;
		uint64_t nMask = 1;
	};

	uint32_t read( const Region& rRegion, uint32_t iEdge ) const noexcept
	{
		return rRegion.iBase + static_cast<uint32_t>( SIRPackedOps::extract(
								   SIRPackedOps::NativeWords{ m_Words.data() + rRegion.iWord }, iEdge - rRegion.iFirst, rRegion.nBits, rRegion.nMask ) );
	}

	SIRVector<uint32_t> m_Rows;
	SIRVector<Region> m_Regions;
	SIRVector<uint64_t> m_Words;
	uint32_t m_nShift = 0;
	bool m_bSorted = false;
};

#endif // __SIR_REGIONPACKEDCSRGRAPH_H__
