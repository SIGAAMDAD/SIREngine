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

#ifndef __SIR_ADJACENCYGRAPH_H__
#define __SIR_ADJACENCYGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMD.h>
#include <Core/Algorithms/SIRAlgorithms.h>


#include <Core/Containers/Detail/SIRCSROperations.h>

// Unordered simple graph. Fixed-size edge blocks are recycled on removal.
// Visitors must not mutate this graph or retain references to internal storage.
class SIRAdjacencyGraph
{
public:
	explicit SIRAdjacencyGraph( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Heads( pAllocator ),
		  m_Blocks( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRAdjacencyGraph, CAN_FALLIBLE_COPY>::Type;

	SIRAdjacencyGraph( CopyArgument rOther )
		: SIRAdjacencyGraph( rOther.m_Heads.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRAdjacencyGraph( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRAdjacencyGraph( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRAdjacencyGraph& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRAdjacencyGraph *pDestination, const SIRAdjacencyGraph& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRAdjacencyGraph( rSource.m_Heads.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRAdjacencyGraph();
		return false;
	}

	bool try_copy_from( const SIRAdjacencyGraph& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRAdjacencyGraph replacement( m_Heads.get_allocator() );
		if ( !replacement.m_Heads.try_copy_from( rOther.m_Heads ) ) {
			return false;
		}
		if ( !replacement.m_Blocks.try_copy_from( rOther.m_Blocks ) ) {
			return false;
		}
		replacement.m_iFree = rOther.m_iFree;
		replacement.m_nBudget = rOther.m_nBudget;
		replacement.m_nEdges = rOther.m_nEdges;
		*this = std::move( replacement );
		return true;
	}
	SIRAdjacencyGraph( SIRAdjacencyGraph&& rOther ) noexcept
		: SIRAdjacencyGraph( rOther.m_Heads.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRAdjacencyGraph& operator=( SIRAdjacencyGraph&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Heads = std::move( rOther.m_Heads );
			m_Blocks = std::move( rOther.m_Blocks );
			m_iFree = std::exchange( rOther.m_iFree, INVALID );
			m_nBudget = std::exchange( rOther.m_nBudget, 0u );
			m_nEdges = std::exchange( rOther.m_nEdges, 0u );
		}
		return *this;
	}

	~SIRAdjacencyGraph( void ) noexcept = default;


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

	bool empty( void ) const noexcept
	{
		return vertex_count() == 0;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_Heads.size();
	}

	constexpr uint32_t edge_count( void ) const noexcept
	{
		return m_nEdges;
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		for ( uint32_t iBlock = m_Heads[iSource]; iBlock != INVALID; iBlock = m_Blocks[iBlock].iNext ) {
			const Block& rBlock = m_Blocks[iBlock];
			if ( SIRCSROperations::contains( rBlock.szEdges, rBlock.nSize, iDestination, false ) ) {
				return true;
			}
		}
		return false;
	}

	bool try_insert_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( iSource < vertex_count() && iDestination < vertex_count(), false );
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
			const uint32_t i = SIRCSROperations::find_small( rBlock.szEdges, rBlock.nSize, iDestination );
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

#endif // __SIR_ADJACENCYGRAPH_H__
