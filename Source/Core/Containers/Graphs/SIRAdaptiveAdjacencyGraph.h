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

#ifndef __SIR_ADAPTIVEADJACENCYGRAPH_H__
#define __SIR_ADAPTIVEADJACENCYGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>
#include <Core/Base/SIRAssertCore.h>


#include <Core/Containers/Graphs/SIRCSRGraph.h>
#include <Core/Algorithms/SIRBitWords.h>

// Immutable mixed topology. Dense bitmap rows are chosen only for sorted
// unique adjacency, and only when the bitmap is no larger than the index row.
// Unsorted or duplicate rows retain their exact original sequence.
class SIRAdaptiveAdjacencyGraph
{
public:
	explicit SIRAdaptiveAdjacencyGraph( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Rows( pAllocator ),
		  m_Sparse( pAllocator ),
		  m_Dense( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRAdaptiveAdjacencyGraph, CAN_FALLIBLE_COPY>::Type;

	SIRAdaptiveAdjacencyGraph( CopyArgument rOther )
		: SIRAdaptiveAdjacencyGraph( rOther.m_Rows.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRAdaptiveAdjacencyGraph( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRAdaptiveAdjacencyGraph( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRAdaptiveAdjacencyGraph& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRAdaptiveAdjacencyGraph *pDestination, const SIRAdaptiveAdjacencyGraph& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRAdaptiveAdjacencyGraph( rSource.m_Rows.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRAdaptiveAdjacencyGraph();
		return false;
	}

	bool try_copy_from( const SIRAdaptiveAdjacencyGraph& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRAdaptiveAdjacencyGraph replacement( m_Rows.get_allocator() );
		if ( !replacement.m_Rows.try_copy_from( rOther.m_Rows ) ) {
			return false;
		}
		if ( !replacement.m_Sparse.try_copy_from( rOther.m_Sparse ) ) {
			return false;
		}
		if ( !replacement.m_Dense.try_copy_from( rOther.m_Dense ) ) {
			return false;
		}
		replacement.m_nEdges = rOther.m_nEdges;
		replacement.m_nStride = rOther.m_nStride;
		replacement.m_bSorted = rOther.m_bSorted;
		*this = std::move( replacement );
		return true;
	}
	SIRAdaptiveAdjacencyGraph( SIRAdaptiveAdjacencyGraph&& rOther ) noexcept
		: SIRAdaptiveAdjacencyGraph( rOther.m_Rows.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRAdaptiveAdjacencyGraph& operator=( SIRAdaptiveAdjacencyGraph&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Rows = std::move( rOther.m_Rows );
			m_Sparse = std::move( rOther.m_Sparse );
			m_Dense = std::move( rOther.m_Dense );
			m_nEdges = std::exchange( rOther.m_nEdges, uint64_t( 0 ) );
			m_nStride = std::exchange( rOther.m_nStride, 0u );
			m_bSorted = std::exchange( rOther.m_bSorted, false );
		}
		return *this;
	}

	~SIRAdaptiveAdjacencyGraph( void ) noexcept = default;


	template <typename Offset>
	bool try_build( const SIRCSRGraph<Offset>& rSource ) noexcept
	{
		SIRAdaptiveAdjacencyGraph replacement( m_Rows.get_allocator() );
		const uint32_t nVertices = rSource.vertex_count();
		const uint32_t nStride = ( uint32_t )( ( uint64_t( nVertices ) + 63 ) / 64 );
		bool eResult = SIRCSROperations::resize( replacement.m_Rows, nVertices );
		if ( !eResult ) {
			return eResult;
		}
		uint64_t nSparse = 0;
		uint64_t nDense = 0;
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			const SIRSpan<const uint32_t> rRow = rSource.neighbors( i );
			Row& rInfo = replacement.m_Rows[i];
			rInfo.nCount = ( uint32_t )rRow.size();
			rInfo.bDense = rSource.is_sorted() && rRow.size() > uint64_t( nStride ) * 2 && unique( rRow );
			if ( rInfo.bDense ) {
				rInfo.iOffset = ( uint32_t )nDense;
				nDense += nStride;
			} else {
				rInfo.iOffset = ( uint32_t )nSparse;
				nSparse += rRow.size();
			}
			if ( nSparse >= UINT32_MAX || nDense >= UINT32_MAX ) {
				return false;
			}
		}
		eResult = SIRCSROperations::resize( replacement.m_Sparse, ( uint32_t )nSparse );
		if ( eResult ) {
			eResult = SIRCSROperations::resize( replacement.m_Dense, ( uint32_t )nDense );
		}
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			const SIRSpan<const uint32_t> rRow = rSource.neighbors( i );
			const Row& rInfo = replacement.m_Rows[i];
			if ( rInfo.bDense ) {
				for ( uint32_t iEdge : rRow ) {
					replacement.m_Dense[rInfo.iOffset + iEdge / 64] |= uint64_t( 1 ) << ( iEdge & 63 );
				}
			} else if ( !rRow.empty() ) {
				memcpy( replacement.m_Sparse.data() + rInfo.iOffset, rRow.data(), rRow.size_bytes() );
			}
		}
		m_Rows.swap( replacement.m_Rows );
		m_Sparse.swap( replacement.m_Sparse );
		m_Dense.swap( replacement.m_Dense );
		m_nStride = nStride;
		m_nEdges = rSource.edge_count();
		m_bSorted = rSource.is_sorted();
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
		const Row& rInfo = m_Rows[iSource];
		if ( rInfo.bDense ) {
			return ( m_Dense[rInfo.iOffset + iDestination / 64] & ( uint64_t( 1 ) << ( iDestination & 63 ) ) ) != 0;
		}
		const uint32_t *pRow = rInfo.nCount == 0 ? nullptr : m_Sparse.data() + rInfo.iOffset;
		return SIRCSROperations::contains( pRow, rInfo.nCount, iDestination, m_bSorted );
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRGraphNeighborCursor() );
		const Row& rInfo = m_Rows[iVertex];
		if ( rInfo.bDense ) {
			return { 0, m_nStride, rInfo.iOffset, 0 };
		}
		return { rInfo.iOffset, rInfo.iOffset + rInfo.nCount, UINT32_MAX, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		if ( rCursor.iBase == UINT32_MAX ) {
			if ( rCursor.iPosition == rCursor.iLimit ) {
				return false;
			}
			iNeighbor = m_Sparse[rCursor.iPosition++];
			return true;
		}
		while ( rCursor.nBits == 0 ) {
			if ( rCursor.iPosition == rCursor.iLimit ) {
				return false;
			}
			rCursor.nBits = m_Dense[rCursor.iBase + rCursor.iPosition++];
		}
		iNeighbor = ( rCursor.iPosition - 1 ) * 64 + SIRBitOps::firstBit( rCursor.nBits );
		rCursor.nBits &= rCursor.nBits - 1;
		return true;
	}

	template <typename Visitor>
	void for_each_neighbor( uint32_t iVertex, Visitor& rVisitor ) const
	{
		SIR_ASSERT( ( iVertex < vertex_count() ) && "SIRAdaptiveAdjacencyGraph::for_each_neighbor: iVertex < vertex_count()" );
		const Row& rInfo = m_Rows[iVertex];
		if ( !rInfo.bDense ) {
			for ( uint32_t i = 0; i < rInfo.nCount; ++i ) {
				rVisitor( m_Sparse.data()[rInfo.iOffset + i] );
			}
			return;
		}
		for ( uint32_t i = 0; i < m_nStride; ++i ) {
			uint64_t nBits = m_Dense.data()[rInfo.iOffset + i];
			while ( nBits != 0 ) {
				rVisitor( i * 64 + SIRBitOps::firstBit( nBits ) );
				nBits &= nBits - 1;
			}
		}
	}

private:
	struct Row
	{
		uint32_t iOffset = 0;
		uint32_t nCount = 0;
		bool bDense = false;
	};

	static bool unique( SIRSpan<const uint32_t> rRow ) noexcept
	{
		for ( size_t i = 1; i < rRow.size(); ++i ) {
			if ( rRow[i - 1] == rRow[i] ) {
				return false;
			}
		}
		return true;
	}

	SIRVector<Row> m_Rows;
	SIRVector<uint32_t> m_Sparse;
	SIRVector<uint64_t> m_Dense;
	uint64_t m_nEdges = 0;
	uint32_t m_nStride = 0;
	bool m_bSorted = false;
};

#endif // __SIR_ADAPTIVEADJACENCYGRAPH_H__
