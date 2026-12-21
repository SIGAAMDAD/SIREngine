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

#ifndef __SIR_CSRGRAPH_H__
#define __SIR_CSRGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRCSROperations.h>

class SIRGraphBuilder;

// Immutable topology between exclusive builds. Neighbor spans borrow this owner.
// Offset may be 64-bit, but the current vector backend limits counts to UINT32_MAX.
template <typename Offset = uint32_t>
class SIRCSRGraph
{
	static_assert( std::is_same<Offset, uint32_t>::value || std::is_same<Offset, uint64_t>::value, "CSR offset width" );

public:
	explicit SIRCSRGraph( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_RowOffsets( pAllocator ),
		  m_EdgeDestinations( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRCSRGraph, CAN_FALLIBLE_COPY>::Type;

	SIRCSRGraph( CopyArgument rOther )
		: SIRCSRGraph( rOther.m_RowOffsets.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRCSRGraph( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRCSRGraph( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRCSRGraph& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRCSRGraph *pDestination, const SIRCSRGraph& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRCSRGraph( rSource.m_RowOffsets.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRCSRGraph();
		return false;
	}

	bool try_copy_from( const SIRCSRGraph& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRCSRGraph replacement( m_RowOffsets.get_allocator() );
		if ( !replacement.m_RowOffsets.try_copy_from( rOther.m_RowOffsets ) ) {
			return false;
		}
		if ( !replacement.m_EdgeDestinations.try_copy_from( rOther.m_EdgeDestinations ) ) {
			return false;
		}
		replacement.m_bSorted = rOther.m_bSorted;
		*this = std::move( replacement );
		return true;
	}
	SIRCSRGraph( SIRCSRGraph&& rOther ) noexcept
		: SIRCSRGraph( rOther.m_RowOffsets.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRCSRGraph& operator=( SIRCSRGraph&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_RowOffsets = std::move( rOther.m_RowOffsets );
			m_EdgeDestinations = std::move( rOther.m_EdgeDestinations );
			m_bSorted = std::exchange( rOther.m_bSorted, true );
		}
		return *this;
	}

	~SIRCSRGraph( void ) noexcept = default;


	bool empty( void ) const noexcept
	{
		return vertex_count() == 0;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_RowOffsets.empty() ? 0 : m_RowOffsets.size() - 1;
	}

	Offset edge_count( void ) const noexcept
	{
		return ( Offset )m_EdgeDestinations.size();
	}

	constexpr bool is_sorted( void ) const noexcept
	{
		return m_bSorted;
	}

	SIRSpan<const Offset> row_offsets( void ) const noexcept
	{
		return SIRSpan<const Offset>( m_RowOffsets.data(), m_RowOffsets.size() );
	}

	SIRSpan<const uint32_t> edge_destinations( void ) const noexcept
	{
		return SIRSpan<const uint32_t>( m_EdgeDestinations.data(), m_EdgeDestinations.size() );
	}

	SIRSpan<const uint32_t> neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRSpan<const uint32_t>() );
		const Offset iBegin = m_RowOffsets.data()[iVertex];
		const Offset nCount = m_RowOffsets.data()[iVertex + 1] - iBegin;
		const uint32_t *pData = m_EdgeDestinations.data();
		return SIRSpan<const uint32_t>( pData == nullptr ? nullptr : pData + iBegin, nCount );
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		const SIRSpan<const uint32_t> rRow = neighbors( iSource );
		return SIRCSROperations::contains( rRow.data(), ( uint32_t )rRow.size(), iDestination, m_bSorted );
	}

	// Independent immutable queries; caller chooses prefetch distance for locality.
	// Query has uint32_t iSource and iDestination. All source IDs must be valid.
	template <typename Query>
	size_t count_edges_prefetched( SIRSpan<const Query> rQueries, uint32_t nAhead = 8 ) const noexcept
	{
		size_t nFound = 0;
		for ( size_t i = 0; i < rQueries.size(); ++i ) {
#if defined( __clang__ ) || defined( __GNUC__ )
			if ( nAhead != 0 && nAhead < rQueries.size() - i ) {
				const uint32_t iNext = rQueries[i + nAhead].iSource;
				SIR_CONTAINER_REQUIRE( iNext < vertex_count(), 0 );
				__builtin_prefetch( m_RowOffsets.data() + iNext, 0, 1 );
				if ( m_RowOffsets[iNext] < m_RowOffsets[iNext + 1] ) {
					__builtin_prefetch( m_EdgeDestinations.data() + m_RowOffsets[iNext], 0, 1 );
				}
			}
#endif
			nFound += contains_edge( rQueries[i].iSource, rQueries[i].iDestination );
		}
		return nFound;
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRGraphNeighborCursor() );
		return { ( uint32_t )m_RowOffsets[iVertex], ( uint32_t )m_RowOffsets[iVertex + 1], 0, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		if ( rCursor.iPosition == rCursor.iLimit ) {
			return false;
		}
		iNeighbor = m_EdgeDestinations.data()[rCursor.iPosition++];
		return true;
	}

	template <typename Visitor>
	void for_each_neighbor( uint32_t iVertex, Visitor& rVisitor ) const noexcept
	{
		for ( uint32_t iNeighbor : neighbors( iVertex ) ) {
			rVisitor( iNeighbor );
		}
	}

	const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_RowOffsets.get_allocator();
	}

	// Exclusive only. Allocator descriptors follow their allocations.
	void swap( SIRCSRGraph& rOther ) noexcept
	{
		m_RowOffsets.swap( rOther.m_RowOffsets );
		m_EdgeDestinations.swap( rOther.m_EdgeDestinations );
		std::swap( m_bSorted, rOther.m_bSorted );
	}

	friend void swap( SIRCSRGraph& rLeft, SIRCSRGraph& rRight ) noexcept
	{
		rLeft.swap( rRight );
	}

private:
	friend class SIRGraphBuilder;
	SIRVector<Offset> m_RowOffsets;
	SIRVector<uint32_t> m_EdgeDestinations;
	bool m_bSorted = true;
};

#endif // __SIR_CSRGRAPH_H__
