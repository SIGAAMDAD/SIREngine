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

#ifndef __SIR_REGION_CSR_GRAPH_H__
#define __SIR_REGION_CSR_GRAPH_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Graphs/SIRMutableCSRGraph.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>

// Row regions have independent fixed edge budgets and compaction pools.
// Cross-region destinations are global IDs. Unused budget cannot migrate.
template <bool Coalescing = true>
class SIRRegionCSRGraph
{
public:
	using Region = SIRMutableCSRGraphStorage<Coalescing>;

	explicit SIRRegionCSRGraph( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Regions( pAllocator )
	{
	}

	bool initialize( uint32_t nVertices, uint32_t nRowsPerRegion, SIRSpan<const uint32_t> rBudgets ) noexcept
	{
		if ( nVertices == 0 || nRowsPerRegion == 0 || ( nRowsPerRegion & ( nRowsPerRegion - 1 ) ) != 0 ) {
			return false;
		}
		const uint32_t nRegions = ( uint32_t )( ( uint64_t( nVertices ) + nRowsPerRegion - 1 ) / nRowsPerRegion );
		if ( rBudgets.size() != nRegions ) {
			return false;
		}
		bool eResult = m_Regions.initialize( nRegions, m_Regions.get_allocator() );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nRegions; ++i ) {
			eResult = m_Regions[i].initialize( std::min( nRowsPerRegion, nVertices - i * nRowsPerRegion ), rBudgets[i], nVertices );
			if ( !eResult ) {
				m_Regions.clear();
				return eResult;
			}
		}
		m_nVertices = nVertices;
		m_nRows = nRowsPerRegion;
		m_nShift = 0;
		for ( uint32_t n = nRowsPerRegion; n > 1; n >>= 1 ) {
			++m_nShift;
		}
		return true;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_nVertices;
	}

	uint64_t edge_count( void ) const noexcept
	{
		uint64_t nEdges = 0;
		for ( uint32_t i = 0; i < m_Regions.size(); ++i ) {
			nEdges += m_Regions[i].edge_count();
		}
		return nEdges;
	}

	bool try_insert_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < m_nVertices, false );
		return m_Regions[iSource >> m_nShift].try_insert_edge( iSource & ( m_nRows - 1 ), iDestination );
	}

	bool erase_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < m_nVertices, false );
		return m_Regions[iSource >> m_nShift].erase_edge( iSource & ( m_nRows - 1 ), iDestination );
	}

	SIRSpan<const uint32_t> neighbors( uint32_t iSource ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < m_nVertices, SIRSpan<const uint32_t>() );
		return m_Regions[iSource >> m_nShift].neighbors( iSource & ( m_nRows - 1 ) );
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		const SIRSpan<const uint32_t> rRow = neighbors( iSource );
		return SIRCSROperations::contains( rRow.data(), ( uint32_t )rRow.size(), iDestination, true );
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iSource ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < m_nVertices, SIRGraphNeighborCursor() );
		const uint32_t iRegion = iSource >> m_nShift;
		SIRGraphNeighborCursor cursor = m_Regions[iRegion].begin_neighbors( iSource & ( m_nRows - 1 ) );
		cursor.iBase = iRegion;
		return cursor;
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		return m_Regions[rCursor.iBase].next_neighbor( rCursor, iNeighbor );
	}

	bool try_compact_region( uint32_t iRegion ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iRegion < m_Regions.size(), false );
		return m_Regions[iRegion].try_compact();
	}

private:
	SIRConcurrentStorage<Region> m_Regions;
	uint32_t m_nRows = 0;
	uint32_t m_nShift = 0;
	uint32_t m_nVertices = 0;
};

#endif // __SIR_REGION_CSR_GRAPH_H__
