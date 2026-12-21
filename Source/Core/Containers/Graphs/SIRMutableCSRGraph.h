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

#ifndef __SIR_MUTABLECSRGRAPH_H__
#define __SIR_MUTABLECSRGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>


#include <Core/Containers/Detail/SIRCSROperations.h>
#include <Core/Base/SIRBitOps.h>

// Sorted unique rows within two fixed-size pools. Edits may invalidate any
// borrowed row span; no allocation after initialization.
template <bool Coalescing>
class SIRMutableCSRGraphStorage
{
public:
	explicit SIRMutableCSRGraphStorage( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Rows( pAllocator ),
		  m_Edges( pAllocator ),
		  m_Scratch( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRMutableCSRGraphStorage, CAN_FALLIBLE_COPY>::Type;

	SIRMutableCSRGraphStorage( CopyArgument rOther )
		: SIRMutableCSRGraphStorage( rOther.m_Rows.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRMutableCSRGraphStorage( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRMutableCSRGraphStorage( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRMutableCSRGraphStorage& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRMutableCSRGraphStorage *pDestination, const SIRMutableCSRGraphStorage& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRMutableCSRGraphStorage( rSource.m_Rows.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRMutableCSRGraphStorage();
		return false;
	}

	bool try_copy_from( const SIRMutableCSRGraphStorage& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRMutableCSRGraphStorage replacement( m_Rows.get_allocator() );
		if ( !replacement.m_Rows.try_copy_from( rOther.m_Rows ) ) {
			return false;
		}
		if ( !replacement.m_Edges.try_copy_from( rOther.m_Edges ) ) {
			return false;
		}
		if ( !replacement.m_Scratch.try_copy_from( rOther.m_Scratch ) ) {
			return false;
		}
		replacement.m_nUsed = rOther.m_nUsed;
		replacement.m_nEdges = rOther.m_nEdges;
		replacement.m_nBudget = rOther.m_nBudget;
		replacement.m_nDestinationLimit = rOther.m_nDestinationLimit;
		replacement.m_nLargeMask = rOther.m_nLargeMask;
		replacement.m_nSmallMask = rOther.m_nSmallMask;
		replacement.m_iShrinkCandidate = rOther.m_iShrinkCandidate;
		memcpy( replacement.m_szFree, rOther.m_szFree, sizeof( m_szFree ) );
		memcpy( replacement.m_szLargeFree, rOther.m_szLargeFree, sizeof( m_szLargeFree ) );
		*this = std::move( replacement );
		return true;
	}
	SIRMutableCSRGraphStorage( SIRMutableCSRGraphStorage&& rOther ) noexcept
		: SIRMutableCSRGraphStorage( rOther.m_Rows.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRMutableCSRGraphStorage& operator=( SIRMutableCSRGraphStorage&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Rows = std::move( rOther.m_Rows );
			m_Edges = std::move( rOther.m_Edges );
			m_Scratch = std::move( rOther.m_Scratch );
			m_nUsed = std::exchange( rOther.m_nUsed, 0u );
			m_nEdges = std::exchange( rOther.m_nEdges, 0u );
			m_nBudget = std::exchange( rOther.m_nBudget, 0u );
			m_nDestinationLimit = std::exchange( rOther.m_nDestinationLimit, 0u );
			m_nLargeMask = std::exchange( rOther.m_nLargeMask, 0u );
			m_nSmallMask = std::exchange( rOther.m_nSmallMask, uint64_t( 0 ) );
			m_iShrinkCandidate = std::exchange( rOther.m_iShrinkCandidate, UINT32_MAX );
			memcpy( m_szFree, rOther.m_szFree, sizeof( m_szFree ) );
			memset( rOther.m_szFree, 0, sizeof( rOther.m_szFree ) );
			memcpy( m_szLargeFree, rOther.m_szLargeFree, sizeof( m_szLargeFree ) );
			memset( rOther.m_szLargeFree, 0, sizeof( rOther.m_szLargeFree ) );
		}
		return *this;
	}

	~SIRMutableCSRGraphStorage( void ) noexcept = default;


	bool initialize( uint32_t nVertices, uint32_t nEdgeBudget, uint32_t nDestinationLimit = 0 ) noexcept
	{
		// One additional physical slot per row keeps a logical full graph
		// editable without repeatedly compacting all rows for a single edge.
		const uint64_t nPhysical = uint64_t( nEdgeBudget ) + nVertices;
		if ( nPhysical > UINT32_MAX ) {
			return false;
		}
		SIRMutableCSRGraphStorage replacement( m_Rows.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_Rows, nVertices );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRCSROperations::resize( replacement.m_Edges, ( uint32_t )nPhysical );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRCSROperations::resize( replacement.m_Scratch, ( uint32_t )nPhysical );
		if ( !eResult ) {
			return eResult;
		}
		m_Rows.swap( replacement.m_Rows );
		m_Edges.swap( replacement.m_Edges );
		m_Scratch.swap( replacement.m_Scratch );
		m_nUsed = 0;
		m_nEdges = 0;
		m_nBudget = nEdgeBudget;
		m_nDestinationLimit = nDestinationLimit == 0 ? nVertices : nDestinationLimit;
		m_iShrinkCandidate = UINT32_MAX;
		reset_free();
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

	constexpr uint32_t destination_limit( void ) const noexcept { return m_nDestinationLimit; }

	constexpr uint32_t edge_count( void ) const noexcept
	{
		return m_nEdges;
	}

	SIRSpan<const uint32_t> neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRSpan<const uint32_t>() );
		const Row& rRow = m_Rows[iVertex];
		return SIRSpan<const uint32_t>( rRow.nSize == 0 ? nullptr : m_Edges.data() + rRow.iOffset, rRow.nSize );
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		const SIRSpan<const uint32_t> rRow = neighbors( iSource );
		return SIRCSROperations::contains( rRow.data(), ( uint32_t )rRow.size(), iDestination, true );
	}

	bool try_insert_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( iSource < vertex_count() && iDestination < m_nDestinationLimit, false );
		Row& rRow = m_Rows[iSource];
		const uint32_t *pRow = rRow.nSize == 0 ? nullptr : m_Edges.data() + rRow.iOffset;
		const uint32_t iInsert = SIRCSROperations::lower_bound( pRow, rRow.nSize, iDestination );
		if ( iInsert < rRow.nSize && pRow[iInsert] == iDestination ) {
			return false;
		}
		if ( m_nEdges == m_nBudget ) {
			return false;
		}
		if ( SIR_UNLIKELY( m_iShrinkCandidate != UINT32_MAX ) ) {
			const uint32_t iCandidate = m_iShrinkCandidate;
			m_iShrinkCandidate = UINT32_MAX;
			if ( iCandidate != iSource ) {
				shrink_large_row( iCandidate );
			}
		}
		if ( rRow.nSize == rRow.nCapacity ) {
			grow_row( iSource );
		}
		uint32_t *pData = m_Edges.data() + rRow.iOffset;
		if ( iInsert < rRow.nSize ) {
			memmove( pData + iInsert + 1, pData + iInsert, size_t( rRow.nSize - iInsert ) * sizeof( uint32_t ) );
		}
		pData[iInsert] = iDestination;
		++rRow.nSize;
		++m_nEdges;
		return true;
	}

	bool erase_edge( uint32_t iSource, uint32_t iDestination ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		Row& rRow = m_Rows[iSource];
		if ( rRow.nSize == 0 ) {
			return false;
		}
		uint32_t *pRow = m_Edges.data() + rRow.iOffset;
		const uint32_t i = SIRCSROperations::lower_bound( pRow, rRow.nSize, iDestination );
		if ( i == rRow.nSize || pRow[i] != iDestination ) {
			return false;
		}
		--rRow.nSize;
		if ( i < rRow.nSize ) {
			memmove( pRow + i, pRow + i + 1, size_t( rRow.nSize - i ) * sizeof( uint32_t ) );
		}
		--m_nEdges;
		if ( rRow.nCapacity >= 128 && rRow.nSize <= rRow.nCapacity / 2 ) {
			m_iShrinkCandidate = iSource;
		}
		return true;
	}

	// Replace an existing edge without changing row capacity or the live budget.
	bool try_replace_edge( uint32_t iSource, uint32_t iOld, uint32_t iNew ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( iSource < vertex_count() && iNew < m_nDestinationLimit, false );
		Row& rRow = m_Rows[iSource];
		if ( rRow.nSize == 0 ) {
			return false;
		}
		uint32_t *pRow = m_Edges.data() + rRow.iOffset;
		const uint32_t iOldPos = SIRCSROperations::lower_bound( pRow, rRow.nSize, iOld );
		if ( iOldPos == rRow.nSize || pRow[iOldPos] != iOld ) {
			return false;
		}
		if ( iOld == iNew ) {
			return true;
		}
		uint32_t iNewPos = SIRCSROperations::lower_bound( pRow, rRow.nSize, iNew );
		if ( iNewPos < rRow.nSize && pRow[iNewPos] == iNew ) {
			return false;
		}
		if ( iOldPos < iNewPos ) {
			--iNewPos;
			memmove( pRow + iOldPos, pRow + iOldPos + 1, size_t( iNewPos - iOldPos ) * sizeof( uint32_t ) );
		} else {
			memmove( pRow + iNewPos + 1, pRow + iNewPos, size_t( iOldPos - iNewPos ) * sizeof( uint32_t ) );
		}
		pRow[iNewPos] = iNew;
		return true;
	}

	// Sorted, unique replacement of a complete row, within existing capacity.
	// Input must not overlap graph storage. Failure preserves the original row.
	bool try_assign_row_reserved( uint32_t iSource, SIRSpan<const uint32_t> rEdges ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( iSource < vertex_count(), false );
		Row& rRow = m_Rows[iSource];
		if ( rEdges.size() > rRow.nCapacity || rEdges.size() > uint64_t( m_nBudget - m_nEdges ) + rRow.nSize ) {
			return false;
		}
#if SIR_CONTAINER_VALIDATE
		for ( size_t i = 0; i < rEdges.size(); ++i ) {
			if ( rEdges[i] >= m_nDestinationLimit || ( i != 0 && rEdges[i - 1] >= rEdges[i] ) ) {
				return false;
			}
		}
#endif
		if ( !rEdges.empty() ) {
			memcpy( m_Edges.data() + rRow.iOffset, rEdges.data(), rEdges.size_bytes() );
		}
		m_nEdges = m_nEdges - rRow.nSize + ( uint32_t )rEdges.size();
		rRow.nSize = ( uint32_t )rEdges.size();
		return true;
	}

	bool try_compact( void ) noexcept
	{
		compact_except( UINT32_MAX );
		return true;
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRGraphNeighborCursor() );
		const Row& rRow = m_Rows[iVertex];
		return { rRow.iOffset, rRow.iOffset + rRow.nSize, 0, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		if ( rCursor.iPosition == rCursor.iLimit ) {
			return false;
		}
		iNeighbor = m_Edges.data()[rCursor.iPosition++];
		return true;
	}

	template <typename Visitor>
	void for_each_neighbor( uint32_t iVertex, Visitor& rVisitor ) const noexcept
	{
		for ( uint32_t iNeighbor : neighbors( iVertex ) ) {
			rVisitor( iNeighbor );
		}
	}

private:
	struct Row
	{
		uint32_t iOffset = 0;
		uint32_t nSize = 0;
		uint32_t nCapacity = 0;
	};

	void compact_except( uint32_t iLast ) noexcept
	{
		const bool bLargeGrowth = iLast != UINT32_MAX && m_Rows[iLast].nSize >= 64;
		uint32_t nWrite = 0;
		for ( uint32_t i = 0; i < m_Rows.size(); ++i ) {
			if ( i != iLast ) {
				copy_row( m_Rows[i], nWrite, !bLargeGrowth || m_Rows[i].nSize < 64 );
			}
		}
		if ( iLast != UINT32_MAX ) {
			copy_row( m_Rows[iLast], nWrite, true );
		}
		m_Edges.swap( m_Scratch );
		m_nUsed = nWrite;
		reset_free();
	}

	void copy_row( Row& rRow, uint32_t& nWrite, bool bSlack ) noexcept
	{
		if ( rRow.nSize != 0 ) {
			memcpy( m_Scratch.data() + nWrite, m_Edges.data() + rRow.iOffset, size_t( rRow.nSize ) * sizeof( uint32_t ) );
		}
		rRow.iOffset = nWrite;
		rRow.nCapacity = rRow.nSize + uint32_t( bSlack );
		nWrite += rRow.nCapacity;
	}

	static constexpr uint32_t FREE_CLASSES = 65;
	static constexpr uint32_t LARGE_CLASSES = 32;

	void reset_free( void ) noexcept
	{
		for ( uint32_t& iHead : m_szFree ) {
			iHead = UINT32_MAX;
		}
		for ( uint32_t& iHead : m_szLargeFree ) {
			iHead = UINT32_MAX;
		}
		m_nLargeMask = 0;
		if constexpr ( Coalescing ) {
			m_nSmallMask = 0;
			if ( !m_Scratch.empty() ) {
				memset( m_Scratch.data(), 0, size_t( m_Scratch.size() ) * sizeof( uint32_t ) );
			}
		}
	}

	static uint32_t large_class( uint32_t nSize ) noexcept
	{
#if defined( __clang__ ) || defined( __GNUC__ )
		return 31 - ( uint32_t )__builtin_clz( nSize );
#else
		uint32_t nClass = 0;
		while ( nSize >>= 1 ) {
			++nClass;
		}
		return nClass;
#endif
	}

	void clear_tags( uint32_t iOffset, uint32_t nCapacity ) noexcept
	{
		m_Scratch[iOffset] = 0;
		m_Scratch[iOffset + nCapacity - 1] = 0;
	}

	void unlink_span( uint32_t iOffset, uint32_t nCapacity )
	{
		const uint32_t iClass = nCapacity < FREE_CLASSES ? nCapacity : large_class( nCapacity );
		uint32_t *pHead = nCapacity < FREE_CLASSES ? &m_szFree[iClass] : &m_szLargeFree[iClass];
		const uint32_t iNext = m_Edges[iOffset];
		if ( nCapacity > 1 ) {
			const uint32_t iPrevious = m_Edges[iOffset + 1];
			if ( iPrevious == UINT32_MAX ) {
				*pHead = iNext;
			} else {
				m_Edges[iPrevious] = iNext;
			}
			if ( iNext != UINT32_MAX ) {
				m_Edges[iNext + 1] = iPrevious;
			}
		} else {
			uint32_t *pLink = pHead;
			while ( *pLink != iOffset ) {
				SIR_ASSERT( ( *pLink != UINT32_MAX ) && "SIRMutableCSRGraph::unlink_span: *pLink != UINT32_MAX" );
				pLink = m_Edges.data() + *pLink;
			}
			*pLink = iNext;
		}
		if ( *pHead == UINT32_MAX ) {
			if ( nCapacity >= FREE_CLASSES ) {
				m_nLargeMask &= ~( uint32_t( 1 ) << iClass );
			} else {
				m_nSmallMask &= ~( uint64_t( 1 ) << ( iClass - 1 ) );
			}
		}
		clear_tags( iOffset, nCapacity );
	}

	void release_span( uint32_t iOffset, uint32_t nCapacity ) noexcept
	{
		if constexpr ( !Coalescing ) {
			if ( nCapacity == 0 ) {
				return;
			}
			if ( nCapacity < FREE_CLASSES ) {
				m_Edges[iOffset] = m_szFree[nCapacity];
				m_szFree[nCapacity] = iOffset;
				return;
			}
			const uint32_t iClass = large_class( nCapacity );
			// Free spans store their own size and link; no separate allocation.
			m_Edges[iOffset] = m_szLargeFree[iClass];
			m_Edges[iOffset + 1] = nCapacity;
			m_szLargeFree[iClass] = iOffset;
			m_nLargeMask |= uint32_t( 1 ) << iClass;
		} else {
			if ( nCapacity == 0 ) {
				return;
			}
			if ( iOffset != 0 ) {
				const uint32_t nLeft = m_Scratch[iOffset - 1];
				if ( nLeft != 0 ) {
					unlink_span( iOffset - nLeft, nLeft );
					iOffset -= nLeft;
					nCapacity += nLeft;
				}
			}
			if ( iOffset + nCapacity < m_nUsed ) {
				const uint32_t nRight = m_Scratch[iOffset + nCapacity];
				if ( nRight != 0 ) {
					unlink_span( iOffset + nCapacity, nRight );
					nCapacity += nRight;
				}
			}
			if ( iOffset + nCapacity == m_nUsed ) {
				m_nUsed = iOffset;
				return;
			}
			m_Scratch[iOffset] = nCapacity;
			m_Scratch[iOffset + nCapacity - 1] = nCapacity;
			if ( nCapacity < FREE_CLASSES ) {
				const uint32_t iHead = m_szFree[nCapacity];
				m_Edges[iOffset] = iHead;
				if ( nCapacity > 1 ) {
					m_Edges[iOffset + 1] = UINT32_MAX;
					if ( iHead != UINT32_MAX ) {
						m_Edges[iHead + 1] = iOffset;
					}
				}
				m_szFree[nCapacity] = iOffset;
				m_nSmallMask |= uint64_t( 1 ) << ( nCapacity - 1 );
				return;
			}
			const uint32_t iClass = large_class( nCapacity );
			const uint32_t iHead = m_szLargeFree[iClass];
			m_Edges[iOffset] = iHead;
			m_Edges[iOffset + 1] = UINT32_MAX;
			if ( iHead != UINT32_MAX ) {
				m_Edges[iHead + 1] = iOffset;
			}
			m_szLargeFree[iClass] = iOffset;
			m_nLargeMask |= uint32_t( 1 ) << iClass;
		}
	}

	uint32_t take_large_span( uint32_t nDesired ) noexcept
	{
		if constexpr ( !Coalescing ) {
			const uint32_t iFirst = large_class( std::max( nDesired, FREE_CLASSES ) );
			uint32_t nCandidates = m_nLargeMask & ( UINT32_MAX << iFirst );
			while ( nCandidates != 0 ) {
				const uint32_t iClass = SIRBitOps::firstBit( nCandidates );
				nCandidates &= nCandidates - 1;
				uint32_t *pLink = &m_szLargeFree[iClass];
				while ( *pLink != UINT32_MAX ) {
					const uint32_t iFree = *pLink;
					const uint32_t nFree = m_Edges[iFree + 1];
					if ( nFree >= nDesired ) {
						*pLink = m_Edges[iFree];
						if ( m_szLargeFree[iClass] == UINT32_MAX ) {
							m_nLargeMask &= ~( uint32_t( 1 ) << iClass );
						}
						release_span( iFree + nDesired, nFree - nDesired );
						return iFree;
					}
					pLink = m_Edges.data() + iFree;
				}
			}
			return UINT32_MAX;
		} else {
			const uint32_t iFirst = large_class( std::max( nDesired, FREE_CLASSES ) );
			uint32_t nCandidates = m_nLargeMask & ( UINT32_MAX << iFirst );
			while ( nCandidates != 0 ) {
				const uint32_t iClass = SIRBitOps::firstBit( nCandidates );
				nCandidates &= nCandidates - 1;
				uint32_t iFree = m_szLargeFree[iClass];
				while ( iFree != UINT32_MAX ) {
					const uint32_t nFree = m_Scratch[iFree];
					if ( nFree >= nDesired ) {
						unlink_span( iFree, nFree );
						release_span( iFree + nDesired, nFree - nDesired );
						return iFree;
					}
					iFree = m_Edges[iFree];
				}
			}
			return UINT32_MAX;
		}
	}

	uint32_t take_small_span( uint32_t nDesired ) noexcept
	{
		const uint64_t nCandidates = m_nSmallMask & ( UINT64_MAX << ( nDesired - 1 ) );
		if ( nCandidates == 0 ) {
			return UINT32_MAX;
		}
		const uint32_t nFree = SIRBitOps::firstBit( nCandidates ) + 1;
		const uint32_t iFree = m_szFree[nFree];
		unlink_span( iFree, nFree );
		release_span( iFree + nDesired, nFree - nDesired );
		return iFree;
	}

	uint32_t take_span( uint32_t nDesired ) noexcept
	{
		if constexpr ( !Coalescing ) {
			if ( nDesired < FREE_CLASSES && m_szFree[nDesired] != UINT32_MAX ) {
				const uint32_t iFree = m_szFree[nDesired];
				m_szFree[nDesired] = m_Edges[iFree];
				return iFree;
			}
			return m_nLargeMask != 0 ? take_large_span( nDesired ) : UINT32_MAX;
		} else {
			if ( nDesired < FREE_CLASSES ) {
				const uint32_t iFree = take_small_span( nDesired );
				if ( iFree != UINT32_MAX ) {
					return iFree;
				}
			}
			return m_nLargeMask != 0 ? take_large_span( nDesired ) : UINT32_MAX;
		}
	}

	void shrink_large_row( uint32_t iVertex ) noexcept
	{
		Row& rRow = m_Rows[iVertex];
		if ( rRow.nCapacity < 128 || rRow.nSize > rRow.nCapacity / 2 ) {
			return;
		}
		const uint32_t nDesired = rRow.nCapacity / 2;
		if ( rRow.iOffset + rRow.nCapacity == m_nUsed ) {
			const uint32_t nShrink = rRow.nCapacity - nDesired;
			rRow.nCapacity = nDesired;
			m_nUsed -= nShrink;
			return;
		}
		const uint32_t iNew = take_span( nDesired );
		if ( iNew == UINT32_MAX ) {
			return;
		}
		if ( rRow.nSize != 0 ) {
			memcpy( m_Edges.data() + iNew, m_Edges.data() + rRow.iOffset, size_t( rRow.nSize ) * sizeof( uint32_t ) );
		}
		release_span( rRow.iOffset, rRow.nCapacity );
		rRow.iOffset = iNew;
		rRow.nCapacity = nDesired;
	}

	void grow_row( uint32_t iVertex ) noexcept
	{
		if constexpr ( !Coalescing ) {
			Row& rRow = m_Rows[iVertex];
			const uint64_t nGrowth =
				rRow.nCapacity >= 64 ? uint64_t( 1 ) << ( large_class( rRow.nCapacity ) + 1 ) : std::max( uint64_t( 2 ), uint64_t( rRow.nCapacity ) * 2 );
			const uint32_t nDesired = ( uint32_t )std::min( uint64_t( m_Edges.size() ), nGrowth );
			if ( rRow.nCapacity != 0 && rRow.iOffset + rRow.nCapacity == m_nUsed && m_nUsed < m_Edges.size() ) {
				const uint32_t nExtra = std::min( nDesired - rRow.nCapacity, m_Edges.size() - m_nUsed );
				rRow.nCapacity += nExtra;
				m_nUsed += nExtra;
				return;
			}
			uint32_t iNew = UINT32_MAX;
			if ( nDesired < FREE_CLASSES && m_szFree[nDesired] != UINT32_MAX ) {
				iNew = m_szFree[nDesired];
				m_szFree[nDesired] = m_Edges[iNew];
			} else if ( nDesired <= m_Edges.size() - m_nUsed ) {
				iNew = m_nUsed;
				m_nUsed += nDesired;
			}
			if ( iNew == UINT32_MAX && m_nLargeMask != 0 ) {
				iNew = take_large_span( nDesired );
			}
			if ( iNew != UINT32_MAX ) {
				if ( rRow.nSize != 0 ) {
					memcpy( m_Edges.data() + iNew, m_Edges.data() + rRow.iOffset, size_t( rRow.nSize ) * sizeof( uint32_t ) );
				}
				release_span( rRow.iOffset, rRow.nCapacity );
				rRow.iOffset = iNew;
				rRow.nCapacity = nDesired;
				return;
			}
			// Compaction leaves a spare in the target. Large-row growth keeps
			// additional contiguous tail space by omitting slack from other large rows.
			compact_except( iVertex );
		} else {
			Row& rRow = m_Rows[iVertex];
			const uint64_t nGrowth =
				rRow.nCapacity >= 64 ? uint64_t( 1 ) << ( large_class( rRow.nCapacity ) + 1 ) : std::max( uint64_t( 2 ), uint64_t( rRow.nCapacity ) * 2 );
			const uint32_t nDesired = ( uint32_t )std::min( uint64_t( m_Edges.size() ), nGrowth );
			if ( rRow.nCapacity != 0 && rRow.iOffset + rRow.nCapacity == m_nUsed && m_nUsed < m_Edges.size() ) {
				const uint32_t nExtra = std::min( nDesired - rRow.nCapacity, m_Edges.size() - m_nUsed );
				rRow.nCapacity += nExtra;
				m_nUsed += nExtra;
				return;
			}
			if ( rRow.nCapacity >= 64 && rRow.iOffset + rRow.nCapacity < m_nUsed ) {
				const uint32_t iEnd = rRow.iOffset + rRow.nCapacity;
				const uint32_t nRight = m_Scratch[iEnd];
				if ( nRight != 0 ) {
					const uint32_t nExtra = std::min( nRight, nDesired - rRow.nCapacity );
					unlink_span( iEnd, nRight );
					rRow.nCapacity += nExtra;
					release_span( iEnd + nExtra, nRight - nExtra );
					return;
				}
			}
			uint32_t iNew = UINT32_MAX;
			if ( nDesired < FREE_CLASSES ) {
				iNew = take_small_span( nDesired );
			}
			if ( iNew == UINT32_MAX && nDesired <= m_Edges.size() - m_nUsed ) {
				iNew = m_nUsed;
				m_nUsed += nDesired;
			}
			if ( iNew == UINT32_MAX && m_nLargeMask != 0 ) {
				iNew = take_large_span( nDesired );
			}
			if ( iNew != UINT32_MAX ) {
				if ( rRow.nSize != 0 ) {
					memcpy( m_Edges.data() + iNew, m_Edges.data() + rRow.iOffset, size_t( rRow.nSize ) * sizeof( uint32_t ) );
				}
				release_span( rRow.iOffset, rRow.nCapacity );
				rRow.iOffset = iNew;
				rRow.nCapacity = nDesired;
				return;
			}
			// Compaction leaves a spare in the target. Large-row growth keeps
			// additional contiguous tail space by omitting slack from other large rows.
			compact_except( iVertex );
		}
	}

	SIRVector<Row> m_Rows;
	SIRVector<uint32_t> m_Edges;
	SIRVector<uint32_t> m_Scratch;
	uint32_t m_nUsed = 0;
	uint32_t m_nEdges = 0;
	uint32_t m_nBudget = 0;
	uint32_t m_nDestinationLimit = 0;
	uint32_t m_szFree[FREE_CLASSES]{};
	uint32_t m_szLargeFree[LARGE_CLASSES]{};
	uint32_t m_nLargeMask = 0;
	uint64_t m_nSmallMask = 0;
	uint32_t m_iShrinkCandidate = UINT32_MAX;
};

using SIRMutableCSRGraph = SIRMutableCSRGraphStorage<false>;
using SIRCoalescingCSRGraph = SIRMutableCSRGraphStorage<true>;

#endif // __SIR_MUTABLECSRGRAPH_H__
