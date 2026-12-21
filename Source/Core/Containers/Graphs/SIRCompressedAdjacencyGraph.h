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

#ifndef __SIR_COMPRESSEDADJACENCYGRAPH_H__
#define __SIR_COMPRESSEDADJACENCYGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Graphs/SIRCSRGraph.h>
#include <Core/Base/SIRBitOps.h>

// Cooked graphs with <= 65536 vertices. Sparse rows preserve exact order;
// sorted unique rows may use indexed nonempty 64-bit words. No empty-word scans.
class SIRCompressedAdjacencyGraph
{
public:
	explicit SIRCompressedAdjacencyGraph( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Rows( pAllocator ),
		  m_Indices( pAllocator ),
		  m_Blocks( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRCompressedAdjacencyGraph, CAN_FALLIBLE_COPY>::Type;

	SIRCompressedAdjacencyGraph( CopyArgument rOther )
		: SIRCompressedAdjacencyGraph( rOther.m_Rows.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRCompressedAdjacencyGraph( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRCompressedAdjacencyGraph( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRCompressedAdjacencyGraph& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRCompressedAdjacencyGraph *pDestination, const SIRCompressedAdjacencyGraph& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRCompressedAdjacencyGraph( rSource.m_Rows.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRCompressedAdjacencyGraph();
		return false;
	}

	bool try_copy_from( const SIRCompressedAdjacencyGraph& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRCompressedAdjacencyGraph replacement( m_Rows.get_allocator() );
		if ( !replacement.m_Rows.try_copy_from( rOther.m_Rows ) ) {
			return false;
		}
		if ( !replacement.m_Indices.try_copy_from( rOther.m_Indices ) ) {
			return false;
		}
		if ( !replacement.m_Blocks.try_copy_from( rOther.m_Blocks ) ) {
			return false;
		}
		replacement.m_nEdges = rOther.m_nEdges;
		replacement.m_bSorted = rOther.m_bSorted;
		*this = std::move( replacement );
		return true;
	}
	SIRCompressedAdjacencyGraph( SIRCompressedAdjacencyGraph&& rOther ) noexcept
		: SIRCompressedAdjacencyGraph( rOther.m_Rows.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRCompressedAdjacencyGraph& operator=( SIRCompressedAdjacencyGraph&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Rows = std::move( rOther.m_Rows );
			m_Indices = std::move( rOther.m_Indices );
			m_Blocks = std::move( rOther.m_Blocks );
			m_nEdges = std::exchange( rOther.m_nEdges, uint64_t( 0 ) );
			m_bSorted = std::exchange( rOther.m_bSorted, false );
		}
		return *this;
	}

	~SIRCompressedAdjacencyGraph( void ) noexcept = default;


	template <typename Offset>
	bool try_build( const SIRCSRGraph<Offset>& rGraph ) noexcept
	{
		if ( rGraph.vertex_count() > 65536 ) {
			return false;
		}
		SIRCompressedAdjacencyGraph replacement( m_Rows.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_Rows, rGraph.vertex_count() );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < rGraph.vertex_count(); ++i ) {
			const SIRSpan<const uint32_t> rRow = rGraph.neighbors( i );
			uint32_t nBlocks = 0, iPreviousWord = UINT32_MAX;
			bool bUnique = rGraph.is_sorted();
			for ( uint32_t j = 0; j < rRow.size() && bUnique; ++j ) {
				if ( j != 0 && rRow[j] == rRow[j - 1] ) {
					bUnique = false;
					break;
				}
				const uint32_t iWord = rRow[j] / 64;
				if ( iWord != iPreviousWord ) {
					++nBlocks;
					iPreviousWord = iWord;
				}
			}
			Row& rInfo = replacement.m_Rows[i];
			if ( bUnique && uint64_t( nBlocks ) * sizeof( Block ) < uint64_t( rRow.size() ) * sizeof( uint16_t ) ) {
				rInfo = { replacement.m_Blocks.size(), nBlocks, true };
				uint32_t iWord = UINT32_MAX;
				for ( uint32_t v : rRow ) {
					if ( v / 64 != iWord ) {
						iWord = v / 64;
						eResult = replacement.m_Blocks.push_back( Block{ 0, ( uint16_t )iWord } );
						if ( !eResult ) {
							return eResult;
						}
					}
					replacement.m_Blocks.back().nBits |= uint64_t( 1 ) << ( v & 63 );
				}
			} else {
				rInfo = { replacement.m_Indices.size(), ( uint32_t )rRow.size(), false };
				for ( uint32_t v : rRow ) {
					eResult = replacement.m_Indices.push_back( ( uint16_t )v );
					if ( !eResult ) {
						return eResult;
					}
				}
			}
		}
		m_Rows.swap( replacement.m_Rows );
		m_Indices.swap( replacement.m_Indices );
		m_Blocks.swap( replacement.m_Blocks );
		m_nEdges = rGraph.edge_count();
		m_bSorted = rGraph.is_sorted();
		return true;
	}

	bool empty( void ) const noexcept
	{
		return vertex_count() == 0;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_Rows.size();
	}

	constexpr uint64_t edge_count( void ) const noexcept
	{
		return m_nEdges;
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		if ( iDestination >= vertex_count() ) {
			return false;
		}
		const Row& rRow = m_Rows[iSource];
		uint32_t i = rRow.iOffset, j = i + rRow.nCount;
		if ( rRow.bBlocks ) {
			const uint32_t iWord = iDestination / 64;
			while ( i < j ) {
				const uint32_t m = i + ( j - i ) / 2;
				if ( m_Blocks[m].iWord < iWord ) {
					i = m + 1;
				} else {
					j = m;
				}
			}
			return i < rRow.iOffset + rRow.nCount && m_Blocks[i].iWord == iWord && ( m_Blocks[i].nBits & ( uint64_t( 1 ) << ( iDestination & 63 ) ) ) != 0;
		}
		if ( m_bSorted ) {
			while ( i < j ) {
				const uint32_t m = i + ( j - i ) / 2;
				if ( m_Indices[m] < iDestination ) {
					i = m + 1;
				} else {
					j = m;
				}
			}
			return i < rRow.iOffset + rRow.nCount && m_Indices[i] == iDestination;
		}
		for ( ; i < j; ++i ) {
			if ( m_Indices[i] == iDestination ) {
				return true;
			}
		}
		return false;
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRGraphNeighborCursor() );
		const Row& rRow = m_Rows[iVertex];
		return { rRow.iOffset, rRow.iOffset + rRow.nCount, rRow.bBlocks ? 0u : UINT32_MAX, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		if ( rCursor.iBase == UINT32_MAX ) {
			if ( rCursor.iPosition == rCursor.iLimit ) {
				return false;
			}
			iNeighbor = m_Indices[rCursor.iPosition++];
			return true;
		}
		if ( rCursor.nBits == 0 ) {
			if ( rCursor.iPosition == rCursor.iLimit ) {
				return false;
			}
			rCursor.nBits = m_Blocks[rCursor.iPosition++].nBits;
		}
		iNeighbor = uint32_t( m_Blocks[rCursor.iPosition - 1].iWord ) * 64 + SIRBitOps::firstBit( rCursor.nBits );
		rCursor.nBits &= rCursor.nBits - 1;
		return true;
	}

	template <typename Visitor>
	void for_each_neighbor( uint32_t iVertex, Visitor& rVisitor ) const noexcept
	{
		const Row& rRow = m_Rows[iVertex];
		if ( !rRow.bBlocks ) {
			for ( uint32_t i = 0; i < rRow.nCount; ++i ) {
				rVisitor( m_Indices[rRow.iOffset + i] );
			}
			return;
		}
		for ( uint32_t i = 0; i < rRow.nCount; ++i ) {
			const Block& rBlock = m_Blocks[rRow.iOffset + i];
			uint64_t nBits = rBlock.nBits;
			while ( nBits != 0 ) {
				rVisitor( uint32_t( rBlock.iWord ) * 64 + SIRBitOps::firstBit( nBits ) );
				nBits &= nBits - 1;
			}
		}
	}

private:
	struct Row
	{
		uint32_t iOffset = 0, nCount = 0;
		bool bBlocks = false;
	};

	struct Block
	{
		uint64_t nBits = 0;
		uint16_t iWord = 0;
	};

	SIRVector<Row> m_Rows;
	SIRVector<uint16_t> m_Indices;
	SIRVector<Block> m_Blocks;
	uint64_t m_nEdges = 0;
	bool m_bSorted = false;
};

#endif // __SIR_COMPRESSEDADJACENCYGRAPH_H__
