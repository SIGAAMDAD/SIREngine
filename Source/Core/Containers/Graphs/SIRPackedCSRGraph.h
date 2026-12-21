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

#ifndef __SIR_PACKEDCSRGRAPH_H__
#define __SIR_PACKEDCSRGRAPH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Graphs/SIRCSRGraph.h>
#include <Core/Containers/Graphs/SIRMutableCSRGraph.h>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/Containers/Detail/SIRPackedOps.h>

// Cooked immutable topology; bit-packed dense destination IDs, random access O(1).
class SIRPackedCSRGraph
{
public:
	explicit SIRPackedCSRGraph( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_RowOffsets( pAllocator ),
		  m_Words( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPackedCSRGraph, CAN_FALLIBLE_COPY>::Type;

	SIRPackedCSRGraph( CopyArgument rOther )
		: SIRPackedCSRGraph( rOther.m_RowOffsets.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedCSRGraph( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPackedCSRGraph( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedCSRGraph& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPackedCSRGraph *pDestination, const SIRPackedCSRGraph& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPackedCSRGraph( rSource.m_RowOffsets.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPackedCSRGraph();
		return false;
	}

	bool try_copy_from( const SIRPackedCSRGraph& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPackedCSRGraph replacement( m_RowOffsets.get_allocator() );
		if ( !replacement.m_RowOffsets.try_copy_from( rOther.m_RowOffsets ) ) {
			return false;
		}
		if ( !replacement.m_Words.try_copy_from( rOther.m_Words ) ) {
			return false;
		}
		replacement.m_nBits = rOther.m_nBits;
		replacement.m_nMask = rOther.m_nMask;
		replacement.m_bSorted = rOther.m_bSorted;
		*this = std::move( replacement );
		return true;
	}

	SIRPackedCSRGraph( SIRPackedCSRGraph&& rOther ) noexcept
		: SIRPackedCSRGraph( rOther.m_RowOffsets.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRPackedCSRGraph& operator=( SIRPackedCSRGraph&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_RowOffsets = std::move( rOther.m_RowOffsets );
			m_Words = std::move( rOther.m_Words );
			m_nBits = std::exchange( rOther.m_nBits, 1u );
			m_nMask = std::exchange( rOther.m_nMask, uint64_t( 1 ) );
			m_bSorted = std::exchange( rOther.m_bSorted, true );
		}
		return *this;
	}

	~SIRPackedCSRGraph( void ) noexcept = default;

	template <typename Offset>
	bool try_build( const SIRCSRGraph<Offset>& rSource, bool bPreferNativeWidth = false, bool bDirectPacking = false ) noexcept
	{
		const uint32_t nVertices = rSource.vertex_count();
		uint32_t nBits = 1;
		while ( nBits < 32 && ( uint64_t( 1 ) << nBits ) < nVertices ) {
			++nBits;
		}
		if ( bPreferNativeWidth ) {
			nBits = nBits <= 8 ? 8 : ( nBits <= 16 ? 16 : 32 );
		}
		const uint64_t nWordCount = ( uint64_t( rSource.edge_count() ) * nBits + 63 ) / 64;
		if ( nWordCount >= UINT32_MAX ) {
			return false;
		}
		SIRPackedCSRGraph replacement( m_Words.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_RowOffsets, nVertices + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRCSROperations::resize( replacement.m_Words, ( uint32_t )nWordCount + 1 );
		if ( !eResult ) {
			return eResult;
		}
		replacement.m_nBits = nBits;
		replacement.m_bSorted = rSource.is_sorted();
		const SIRSpan<const Offset> rOffsets = rSource.row_offsets();
		for ( uint32_t i = 0; i < rOffsets.size(); ++i ) {
			replacement.m_RowOffsets[i] = ( uint32_t )rOffsets[i];
		}
		const SIRSpan<const uint32_t> rEdges = rSource.edge_destinations();
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		if ( bDirectPacking && ( nBits == 8 || nBits == 16 || nBits == 32 ) ) {
			uint8_t *pOutput = reinterpret_cast<uint8_t *>( replacement.m_Words.data() );
			const uint32_t nEdges = static_cast<uint32_t>( rEdges.size() );
			const uint32_t nPacked = nEdges == 0 ? 0 : SIRSIMD::getPackingKernels().packAligned( rEdges.data(), pOutput, nEdges, nBits );
			for ( uint32_t i = nPacked; i < nEdges; ++i ) {
				const uint32_t nValue = rEdges[i];
				memcpy( pOutput + size_t( i ) * ( nBits / 8 ), &nValue, nBits / 8 );
			}
		} else
#endif
		{
			SIRCSROperations::pack_destinations( rEdges, 0, nBits, replacement.m_Words.data() );
		}
		m_RowOffsets.swap( replacement.m_RowOffsets );
		m_Words.swap( replacement.m_Words );
		m_nBits = nBits;
		m_nMask = SIRPackedOps::mask( nBits );
		m_bSorted = replacement.m_bSorted;
		return true;
	}

	// Reserve the complete topology budget before the first publication.
	bool reserveTopology( uint32_t nVertices, uint32_t nEdges ) noexcept
	{
		if ( nVertices == UINT32_MAX ) {
			return false;
		}
		uint32_t nBits = 1;
		while ( nBits < 32 && ( uint64_t( 1 ) << nBits ) < nVertices ) {
			++nBits;
		}
		const uint64_t nWords = ( uint64_t( nEdges ) * nBits + 63 ) / 64 + 1;
		return nWords <= UINT32_MAX && m_RowOffsets.reserve( nVertices + 1 ) && m_Words.reserve( uint32_t( nWords ) );
	}

	// Input rows are sorted, unique, and use dense destination IDs. This
	// overload is for quiescent publication; readers must have joined.
	bool try_build_rows( const SIRMutableCSRGraph& rSource ) noexcept
	{
		const uint32_t nVertices = rSource.vertex_count();
		const uint32_t nEdges = rSource.edge_count();
		if ( rSource.destination_limit() > nVertices || !reserveTopology( nVertices, nEdges ) ) {
			return false;
		}
		uint32_t nBits = 1;
		while ( nBits < 32 && ( uint64_t( 1 ) << nBits ) < nVertices ) {
			++nBits;
		}
		const uint32_t nWords = uint32_t( ( uint64_t( nEdges ) * nBits + 63 ) / 64 + 1 );
		if ( !m_RowOffsets.resize( nVertices + 1 ) || !m_Words.resize( nWords ) ) {
			return false;
		}
		memset( m_Words.data(), 0, size_t( nWords ) * sizeof( uint64_t ) );
		uint32_t iEdge = 0;
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			m_RowOffsets[i] = iEdge;
			for ( uint32_t iDestination : rSource.neighbors( i ) ) {
				const uint64_t iBit = uint64_t( iEdge++ ) * nBits;
				const uint32_t iShift = uint32_t( iBit & 63 );
				m_Words[iBit >> 6] |= uint64_t( iDestination ) << iShift;
				if ( iShift + nBits > 64 ) {
					m_Words[( iBit >> 6 ) + 1] |= uint64_t( iDestination ) >> ( 64 - iShift );
				}
			}
		}
		m_RowOffsets[nVertices] = iEdge;
		m_nBits = nBits;
		m_nMask = SIRPackedOps::mask( nBits );
		m_bSorted = true;
		return true;
	}

	bool empty( void ) const noexcept
	{
		return vertex_count() == 0;
	}

	uint32_t vertex_count( void ) const noexcept
	{
		return m_RowOffsets.empty() ? 0 : m_RowOffsets.size() - 1;
	}

	uint32_t edge_count( void ) const noexcept
	{
		return m_RowOffsets.empty() ? 0 : m_RowOffsets.back();
	}

	constexpr uint32_t destination_bits( void ) const noexcept
	{
		return m_nBits;
	}

	bool decode_neighbors( uint32_t iVertex, SIRSpan<uint32_t> rScratch, uint32_t& nWritten ) const noexcept
	{
		nWritten = 0;
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), false );
		const uint32_t iBegin = m_RowOffsets[iVertex];
		const uint32_t nCount = m_RowOffsets[iVertex + 1] - iBegin;
		if ( rScratch.size() < nCount ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( SIRCSROperations::valid_span( rScratch.data(), nCount ), false );
		SIRSIMD::getPackingKernels().unpackBitRange32( { m_Words.data(), uint64_t( iBegin ) * m_nBits, nCount, m_nBits }, rScratch.data() );
		nWritten = nCount;
		return true;
	}

	bool contains_edge( uint32_t iSource, uint32_t iDestination ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iSource < vertex_count(), false );
		uint32_t iBegin = m_RowOffsets[iSource];
		uint32_t iEnd = m_RowOffsets[iSource + 1];
		if ( iDestination > m_nMask ) {
			return false;
		}
		if ( m_bSorted ) {
			while ( iEnd - iBegin > 64 ) {
				const uint32_t iMiddle = iBegin + ( iEnd - iBegin ) / 2;
				if ( read_edge( iMiddle ) < iDestination ) {
					iBegin = iMiddle + 1;
				} else {
					iEnd = iMiddle + 1;
				}
			}
		}
		return SIRCSROperations::contains_packed( { m_Words.data(), uint64_t( iBegin ) * m_nBits, iEnd - iBegin, m_nBits }, iDestination );
	}

	SIRGraphNeighborCursor begin_neighbors( uint32_t iVertex ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iVertex < vertex_count(), SIRGraphNeighborCursor() );
		return { m_RowOffsets[iVertex], m_RowOffsets[iVertex + 1], 0, 0 };
	}

	bool next_neighbor( SIRGraphNeighborCursor& rCursor, uint32_t& iNeighbor ) const noexcept
	{
		if ( rCursor.iPosition == rCursor.iLimit ) {
			return false;
		}
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		if ( rCursor.iBase < m_nBits ) {
			const uint64_t iBit = uint64_t( rCursor.iPosition ) * m_nBits;
			memcpy( &rCursor.nBits, reinterpret_cast<const uint8_t *>( m_Words.data() ) + ( iBit >> 3 ), sizeof( uint64_t ) );
			rCursor.nBits >>= iBit & 7;
			rCursor.iBase = 64 - ( uint32_t )( iBit & 7 );
		}
		iNeighbor = ( uint32_t )( rCursor.nBits & m_nMask );
		rCursor.nBits >>= m_nBits;
		rCursor.iBase -= m_nBits;
#else
		iNeighbor = read_edge( rCursor.iPosition );
#endif
		++rCursor.iPosition;
		return true;
	}

	template <typename Visitor>
	void for_each_neighbor( uint32_t iVertex, Visitor& rVisitor ) const
	{
		SIR_ASSERT( ( iVertex < vertex_count() ) && "SIRPackedCSRGraph::for_each_neighbor: iVertex < vertex_count()" );
		const uint32_t iBegin = m_RowOffsets[iVertex];
		const uint32_t nCount = m_RowOffsets[iVertex + 1] - iBegin;
		SIRSIMDKernelTable& rKernels = SIRSIMD::getPackingKernels();
		constexpr uint32_t CHUNK_SIZE = 32;
		uint32_t szValues[CHUNK_SIZE];
		for ( uint32_t iBase = 0; iBase < nCount; ) {
			const uint32_t nChunk = std::min( CHUNK_SIZE, nCount - iBase );
			rKernels.unpackBitRange32( { m_Words.data(), uint64_t( iBegin + iBase ) * m_nBits, nChunk, m_nBits }, szValues );
			for ( uint32_t i = 0; i < nChunk; ++i ) {
				rVisitor( szValues[i] );
			}
			iBase += nChunk;
		}
	}

private:
	SIR_FORCEINLINE uint32_t read_at_bit( uint64_t iBit ) const noexcept
	{
#if defined( _WIN32 ) || ( defined( __BYTE_ORDER__ ) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ )
		// An extra zero word at the end permits an unaligned 64-bit load
		// at any live byte offset. At most 39 significant bits are needed.
		uint64_t nValue;
		memcpy( &nValue, reinterpret_cast<const uint8_t *>( m_Words.data() ) + ( iBit >> 3 ), sizeof( nValue ) );
		return ( uint32_t )( ( nValue >> ( iBit & 7 ) ) & m_nMask );
#else
		const uint64_t *pWords = m_Words.data() + ( iBit >> 6 );
		const uint32_t nShift = ( uint32_t )( iBit & 63 );
		uint64_t nValue = pWords[0] >> nShift;
		if ( m_nBits > 64 - nShift ) {
			nValue |= pWords[1] << ( 64 - nShift );
		}
		return ( uint32_t )( nValue & m_nMask );
#endif
	}

	uint32_t read_edge( uint32_t iEdge ) const noexcept
	{
		return read_at_bit( uint64_t( iEdge ) * m_nBits );
	}

	SIRVector<uint32_t> m_RowOffsets;
	SIRVector<uint64_t> m_Words;
	uint32_t m_nBits = 1;
	uint64_t m_nMask = 1;
	bool m_bSorted = true;
};

#endif // __SIR_PACKEDCSRGRAPH_H__
