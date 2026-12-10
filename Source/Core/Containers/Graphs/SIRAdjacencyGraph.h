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

#ifndef __SIR_ADJACENCY_GRAPH_H__
#define __SIR_ADJACENCY_GRAPH_H__

#include <Core/SIRPCH.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Algorithms/SIRAlgorithms.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRCSROperations.h>

// Unordered simple graph. Fixed-size edge blocks are recycled on removal.
// Visitors must not mutate this graph or retain references to internal storage.
class SIRAdjacencyGraph
{
public:
	explicit SIRAdjacencyGraph( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Heads( pAllocator ),
		  m_Blocks( pAllocator )
	{
	}

	SIRAdjacencyGraph( const SIRAdjacencyGraph& ) = delete;
	SIRAdjacencyGraph& operator=( const SIRAdjacencyGraph& ) = delete;

	bool initialize( uint32_t nVertices, uint32_t nEdgeBudget ) noexcept
	{
		// At most one partially occupied block per nonempty row.
		const uint64_t nBlocks = std::min( uint64_t( nEdgeBudget ), uint64_t( nEdgeBudget ) / BLOCK_SIZE + std::min( nVertices, nEdgeBudget ) );
		SIRAdjacencyGraph replacement( m_Heads.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_Heads, nVertices );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRCSROperations::resize( replacement.m_Blocks, ( uint32_t )nBlocks );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t& iHead : replacement.m_Heads ) {
			iHead = INVALID;
		}
		for ( uint32_t i = 0; i < nBlocks; ++i ) {
			replacement.m_Blocks[i].iNext = i + 1 == nBlocks ? INVALID : i + 1;
		}
		m_Heads.swap( replacement.m_Heads );
		m_Blocks.swap( replacement.m_Blocks );
		m_iFree = nBlocks == 0 ? INVALID : 0;
		m_nBudget = nEdgeBudget;
		m_nEdges = 0;
		return true;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_Heads.size();
	}

	uint32_t edge_count( void ) const noexcept
	{
		return m_nEdges;
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		for ( uint32_t iBlock = m_Heads[iSource]; iBlock != INVALID; iBlock = m_Blocks[iBlock].iNext ) {
			const Block& rBlock = m_Blocks[iBlock];
			if ( SIRSIMD::getKernels().containsU32( rBlock.szEdges, rBlock.nSize, iDestination ) ) {
				return true;
			}
		}
		return false;
	}

	bool try_insert_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count() && iDestination < vertex_count(), false );
		if ( contains_edge( iSource, iDestination ) ) {
			return false;
		}
		if ( m_nEdges == m_nBudget ) {
			return false;
		}
		uint32_t iHead = m_Heads[iSource];
		if ( iHead == INVALID || m_Blocks[iHead].nSize == BLOCK_SIZE ) {
			if ( m_iFree == INVALID ) {
				return false;
			}
			const uint32_t iNew = m_iFree;
			m_iFree = m_Blocks[iNew].iNext;
			m_Blocks[iNew].iNext = iHead;
			m_Blocks[iNew].nSize = 0;
			m_Heads[iSource] = iNew;
			iHead = iNew;
		}
		Block& rBlock = m_Blocks[iHead];
		rBlock.szEdges[rBlock.nSize++] = iDestination;
		++m_nEdges;
		return true;
	}

	bool erase_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		const uint32_t iHead = m_Heads[iSource];
		for ( uint32_t iBlock = iHead; iBlock != INVALID; iBlock = m_Blocks[iBlock].iNext ) {
			Block& rBlock = m_Blocks[iBlock];
			const uint32_t i = SIRAlgorithms::findU32( rBlock.szEdges, rBlock.nSize, iDestination );
			if ( i != rBlock.nSize ) {
				Block& rHead = m_Blocks[iHead];
				rBlock.szEdges[i] = rHead.szEdges[rHead.nSize - 1];
				--rHead.nSize;
				--m_nEdges;
				if ( rHead.nSize == 0 ) {
					m_Heads[iSource] = rHead.iNext;
					rHead.iNext = m_iFree;
					m_iFree = iHead;
				}
				return true;
			}
		}
		return false;
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), ( SIRGraphNeighborCursor{ INVALID, 0, 0, 0 } ) );
		return { m_Heads[iVertex], 0, 0, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		while ( rCursor.iPosition != INVALID ) {
			const Block& rBlock = m_Blocks[rCursor.iPosition];
			if ( rCursor.iLimit < rBlock.nSize ) {
				iNeighbor = rBlock.szEdges[rCursor.iLimit++];
				return true;
			}
			rCursor.iPosition = rBlock.iNext;
			rCursor.iLimit = 0;
		}
		return false;
	}

	template <typename Visitor>
	void for_each_neighbor( uint32_t iVertex, Visitor& rVisitor ) const noexcept
	{
		SIRGraphNeighborCursor cursor = begin_neighbors( iVertex );
		uint32_t iNeighbor = 0;
		while ( next_neighbor( cursor, iNeighbor ) ) {
			rVisitor( iNeighbor );
		}
	}

private:
	static constexpr uint32_t BLOCK_SIZE = 8;
	static constexpr uint32_t INVALID = UINT32_MAX;

	struct Block
	{
		uint32_t iNext = INVALID;
		uint32_t nSize = 0;
		uint32_t szEdges[BLOCK_SIZE];
	};

	SIRVector<uint32_t> m_Heads;
	SIRVector<Block> m_Blocks;
	uint32_t m_iFree = INVALID;
	uint32_t m_nBudget = 0;
	uint32_t m_nEdges = 0;
};

#endif // __SIR_ADJACENCY_GRAPH_H__
