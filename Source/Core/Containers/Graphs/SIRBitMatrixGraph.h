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

#ifndef __SIR_BIT_MATRIX_GRAPH_H__
#define __SIR_BIT_MATRIX_GRAPH_H__

#include <Core/SIRPCH.h>
#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRCSROperations.h>
#include <Core/Containers/Detail/SIRBitWords.h>

// Word-aligned rows; boolean topology and constant-time membership.
class SIRBitMatrixGraph
{
public:
	explicit SIRBitMatrixGraph( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Words( pAllocator ),
		  m_Summary( pAllocator )
	{
	}

	SIRBitMatrixGraph( const SIRBitMatrixGraph& ) = delete;
	SIRBitMatrixGraph& operator=( const SIRBitMatrixGraph& ) = delete;

	bool initialize( uint32_t nVertices, bool bSummary = true ) noexcept
	{
		const uint32_t nStride = ( uint32_t )( ( uint64_t( nVertices ) + 63 ) / 64 );
		const uint64_t nWords = uint64_t( nStride ) * nVertices;
		if ( nWords > UINT32_MAX ) {
			return false;
		}
		SIRVector<uint64_t> replacement( m_Words.get_allocator() );
		const bool eResult = SIRCSROperations::resize( replacement, ( uint32_t )nWords );
		if ( !eResult ) {
			return eResult;
		}
		const uint32_t nSummaryStride = bSummary && nStride >= 32 ? ( nStride + 63 ) / 64 : 0;
		SIRVector<uint64_t> summary( m_Words.get_allocator() );
		const bool eSummary = SIRCSROperations::resize( summary, nSummaryStride * nVertices );
		if ( !eSummary ) {
			return eSummary;
		}
		m_Words.swap( replacement );
		m_Summary.swap( summary );
		m_nSummaryStride = nSummaryStride;
		m_nVertices = nVertices;
		m_nStride = nStride;
		m_nEdges = 0;
		return true;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_nVertices;
	}

	uint64_t edge_count( void ) const noexcept
	{
		return m_nEdges;
	}

	bool try_set_edge( uint32_t iSource, uint32_t iDestination, bool bValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < m_nVertices && iDestination < m_nVertices, false );
		uint64_t& nWord = m_Words[iSource * m_nStride + iDestination / 64];
		const uint64_t nMask = uint64_t( 1 ) << ( iDestination & 63 );
		const bool bOld = ( nWord & nMask ) != 0;
		if ( bOld != bValue ) {
			const bool bWasEmpty = nWord == 0;
			nWord ^= nMask;
			if ( m_nSummaryStride != 0 && bWasEmpty != ( nWord == 0 ) ) {
				const uint32_t iWord = iDestination / 64;
				m_Summary[iSource * m_nSummaryStride + iWord / 64] ^= uint64_t( 1 ) << ( iWord & 63 );
			}
			if ( bValue ) {
				++m_nEdges;
			} else {
				--m_nEdges;
			}
		}
		return true;
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < m_nVertices && iDestination < m_nVertices, false );
		return ( m_Words.data()[iSource * m_nStride + iDestination / 64] & ( uint64_t( 1 ) << ( iDestination & 63 ) ) ) != 0;
	}

	SIRSpan<const uint64_t> row_words( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < m_nVertices, SIRSpan<const uint64_t>() );
		return SIRSpan<const uint64_t>( m_Words.data() + iVertex * m_nStride, m_nStride );
	}

	uint64_t count_common_neighbors( uint32_t iLeft, uint32_t iRight ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iLeft < m_nVertices && iRight < m_nVertices, uint64_t( 0 ) );
		return SIRBitWords::count_intersection( row_words( iLeft ).data(), row_words( iRight ).data(), m_nStride );
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), ( SIRGraphNeighborCursor{ m_nStride, 0, 0, 0 } ) );
		const uint32_t iBase = iVertex * m_nStride;
		return { 0, iVertex * m_nSummaryStride, iBase, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		while ( rCursor.nBits == 0 ) {
			if ( rCursor.iPosition == m_nStride ) {
				return false;
			}
			if ( m_nSummaryStride != 0 ) {
				const uint32_t iRelative = rCursor.iPosition;
				const uint32_t iSummaryBase = rCursor.iLimit;
				uint32_t iWord = iRelative / 64;
				uint64_t nSummary = m_Summary.data()[iSummaryBase + iWord] & ( UINT64_MAX << ( iRelative & 63 ) );
				while ( nSummary == 0 ) {
					if ( ++iWord == m_nSummaryStride ) {
						rCursor.iPosition = m_nStride;
						return false;
					}
					nSummary = m_Summary.data()[iSummaryBase + iWord];
				}
				rCursor.iPosition = iWord * 64 + SIRBitOps::firstBit( nSummary );
			}
			rCursor.nBits = m_Words.data()[rCursor.iBase + rCursor.iPosition++];
		}
		const uint32_t iBit = SIRBitOps::firstBit( rCursor.nBits );
		iNeighbor = ( rCursor.iPosition - 1 ) * 64 + iBit;
		rCursor.nBits &= rCursor.nBits - 1;
		return true;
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

	template <typename Visitor>
	void for_each_neighbor_summarized( uint32_t iVertex, Visitor& rVisitor ) const noexcept
	{
		SIR_ASSERT( iVertex < m_nVertices );
		if ( m_nSummaryStride == 0 ) {
			for_each_neighbor( iVertex, rVisitor );
			return;
		}
		const uint64_t *pSummary = m_Summary.data() + size_t( iVertex ) * m_nSummaryStride;
		const uint64_t *pWords = m_Words.data() + size_t( iVertex ) * m_nStride;
		for ( uint32_t i = 0; i < m_nSummaryStride; ++i ) {
			uint64_t nSummary = pSummary[i];
			while ( nSummary != 0 ) {
				const uint32_t iWord = i * 64 + SIRBitOps::firstBit( nSummary );
				nSummary &= nSummary - 1;
				uint64_t nBits = pWords[iWord];
				while ( nBits != 0 ) {
					rVisitor( iWord * 64 + SIRBitOps::firstBit( nBits ) );
					nBits &= nBits - 1;
				}
			}
		}
	}

private:
	SIRVector<uint64_t> m_Words;
	SIRVector<uint64_t> m_Summary;
	uint32_t m_nSummaryStride = 0;
	uint32_t m_nVertices = 0;
	uint32_t m_nStride = 0;
	uint64_t m_nEdges = 0;
};

#endif // __SIR_BIT_MATRIX_GRAPH_H__
