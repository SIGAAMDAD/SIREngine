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

#ifndef __SIR_GRAPHALGORITHMS_H__
#define __SIR_GRAPHALGORITHMS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Graphs/SIRGraphBuilder.h>

class SIRPackedCSRGraph;

// Single-user reusable scratch. Allocate once for the largest graph, then
// perform traversal, component analysis and shortest paths without allocation.
// Graphs remain immutable throughout an algorithm. Output spans must not alias
// graph storage, each other (where applicable), or algorithm scratch.
class SIRGraphAlgorithms
{
public:
	explicit SIRGraphAlgorithms( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Frames( pAllocator ),
		  m_Work( pAllocator ),
		  m_Aux( pAllocator ),
		  m_Marks( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRGraphAlgorithms, CAN_FALLIBLE_COPY>::Type;

	SIRGraphAlgorithms( CopyArgument rOther )
		: SIRGraphAlgorithms( rOther.m_Frames.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRGraphAlgorithms( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRGraphAlgorithms( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRGraphAlgorithms& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRGraphAlgorithms *pDestination, const SIRGraphAlgorithms& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRGraphAlgorithms( rSource.m_Frames.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRGraphAlgorithms();
		return false;
	}

	bool try_copy_from( const SIRGraphAlgorithms& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRGraphAlgorithms replacement( m_Frames.get_allocator() );
		if ( !replacement.m_Frames.try_copy_from( rOther.m_Frames ) ) {
			return false;
		}
		if ( !replacement.m_Work.try_copy_from( rOther.m_Work ) ) {
			return false;
		}
		if ( !replacement.m_Aux.try_copy_from( rOther.m_Aux ) ) {
			return false;
		}
		if ( !replacement.m_Marks.try_copy_from( rOther.m_Marks ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRGraphAlgorithms( SIRGraphAlgorithms&& rOther ) noexcept
		: SIRGraphAlgorithms( rOther.m_Frames.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRGraphAlgorithms& operator=( SIRGraphAlgorithms&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Frames = std::move( rOther.m_Frames );
			m_Work = std::move( rOther.m_Work );
			m_Aux = std::move( rOther.m_Aux );
			m_Marks = std::move( rOther.m_Marks );
		}
		return *this;
	}

	~SIRGraphAlgorithms( void ) noexcept = default;

	enum class ScratchProfile : uint8_t
	{
		FULL,
		BREADTH_FIRST,
		DEPTH_FIRST,
		WORKLIST
	};

	bool initialize( uint32_t nVertices, ScratchProfile eProfile = ScratchProfile::FULL ) noexcept
	{
		if ( eProfile > ScratchProfile::WORKLIST ) {
			return false;
		}
		SIRGraphAlgorithms replacement( m_Work.get_allocator() );
		bool eResult = true;
		if ( eProfile == ScratchProfile::FULL || eProfile == ScratchProfile::DEPTH_FIRST ) {
			eResult = SIRCSROperations::resize( replacement.m_Frames, nVertices );
		}
		if ( eResult && ( eProfile == ScratchProfile::FULL || eProfile == ScratchProfile::WORKLIST ) ) {
			eResult = SIRCSROperations::resize( replacement.m_Work, nVertices );
			if ( eResult ) {
				eResult = SIRCSROperations::resize( replacement.m_Aux, nVertices );
			}
		}
		if ( eResult ) {
			eResult = SIRCSROperations::resize( replacement.m_Marks, nVertices );
		}
		if ( !eResult ) {
			return eResult;
		}
		m_Frames.swap( replacement.m_Frames );
		m_Work.swap( replacement.m_Work );
		m_Aux.swap( replacement.m_Aux );
		m_Marks.swap( replacement.m_Marks );
		return true;
	}

	template <typename Graph>
	bool try_breadth_first( const Graph& rGraph, uint32_t iStart, SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		const bool eResult = check_output( nVertices, rOrder );
		if ( !eResult ) {
			return eResult;
		}
		if ( iStart >= nVertices ) {
			return false;
		}
		clear_marks( nVertices );
		breadth_first( rGraph, iStart, rOrder.data(), nWritten );
		return true;
	}

	// Multi-source BFS. rStarts may alias the prefix of rOrder.
	template <typename Graph>
	bool try_breadth_first( const Graph& rGraph, SIRSpan<const uint32_t> rStarts,
		SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( !check_output( nVertices, rOrder ) || !SIRCSROperations::valid_span( rStarts.data(), rStarts.size() ) ) {
			return false;
		}
		for ( uint32_t iStart : rStarts ) {
			if ( iStart >= nVertices ) {
				return false;
			}
		}
		clear_marks( nVertices );
		for ( uint32_t iStart : rStarts ) {
			if ( !m_Marks[iStart] ) {
				m_Marks[iStart] = 1;
				rOrder[nWritten++] = iStart;
			}
		}
		breadth_first_queue( rGraph, 0, rOrder.data(), nWritten );
		return true;
	}

	// Reverse must be the transpose of the same immutable topology. The
	// result preserves BFS levels but not the ordinary within-level order.
	template <typename Offset, typename ReverseOffset>
	bool try_breadth_first_direction_optimized( const SIRCSRGraph<Offset>& rGraph,
		const SIRCSRGraph<ReverseOffset>& rReverse,
		uint32_t iStart,
		SIRSpan<uint32_t> rOrder,
		uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rOrder );
		if ( !eResult ) {
			return eResult;
		}
		if ( iStart >= nVertices || rReverse.vertex_count() != nVertices ) {
			return false;
		}
		clear_marks( nVertices );
		// A sparse graph cannot amortize the cost of bottom-up scans.
		if ( uint64_t( rGraph.edge_count() ) < uint64_t( nVertices ) * 16 ) {
			breadth_first( rGraph, iStart, rOrder.data(), nWritten );
			return true;
		}
		m_Marks[iStart] = 1;
		rOrder[nWritten++] = iStart;
		uint32_t iBegin = 0;
		const uint32_t nWords = ( uint32_t )( ( uint64_t( nVertices ) + 31 ) / 32 );
		const uint32_t nMinFrontier = std::max( uint32_t( 64 ), nVertices / 16 );
		while ( iBegin < nWritten && nWritten < nVertices ) {
			const uint32_t iEnd = nWritten;
			const uint32_t nFrontier = iEnd - iBegin;
			const uint32_t nRemaining = nVertices - nWritten;
			if ( nFrontier >= nMinFrontier && nFrontier > nRemaining / 8 ) {
				memset( m_Aux.data(), 0, size_t( nWords ) * sizeof( uint32_t ) );
				for ( uint32_t i = iBegin; i < iEnd; ++i ) {
					const uint32_t iVertex = rOrder[i];
					m_Aux[iVertex / 32] |= uint32_t( 1 ) << ( iVertex & 31 );
				}
				for ( uint32_t i = 0; i < nVertices; ++i ) {
					if ( m_Marks[i] != 0 ) {
						continue;
					}
					for ( uint32_t iNeighbor : rReverse.neighbors( i ) ) {
						if ( m_Aux[iNeighbor / 32] & ( uint32_t( 1 ) << ( iNeighbor & 31 ) ) ) {
							m_Marks[i] = 1;
							rOrder[nWritten++] = i;
							break;
						}
					}
				}
			} else {
				for ( uint32_t i = iBegin; i < iEnd; ++i ) {
					for ( uint32_t iNeighbor : rGraph.neighbors( rOrder[i] ) ) {
						if ( m_Marks[iNeighbor] == 0 ) {
							m_Marks[iNeighbor] = 1;
							rOrder[nWritten++] = iNeighbor;
						}
					}
				}
			}
			iBegin = iEnd;
		}
		return true;
	}

	template <typename Graph>
	bool try_depth_first( const Graph& rGraph, uint32_t iStart, SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Frames.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rOrder );
		if ( !eResult ) {
			return eResult;
		}
		if ( iStart >= nVertices ) {
			return false;
		}
		clear_marks( nVertices );
		depth_first<false>( rGraph, iStart, rOrder.data(), nWritten );
		return true;
	}

	// Compact CSR traversal uses WORKLIST scratch (9 bytes per vertex).
	template <typename Offset>
	bool try_depth_first_compact( const SIRCSRGraph<Offset>& rGraph, uint32_t iStart, SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Work.size() || nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rOrder );
		if ( !eResult ) {
			return eResult;
		}
		if ( iStart >= nVertices ) {
			return false;
		}
		clear_marks( nVertices );
		const SIRSpan<const Offset> rOffsets = rGraph.row_offsets();
		const SIRSpan<const uint32_t> rEdges = rGraph.edge_destinations();
		uint32_t nDepth = 1;
		m_Work[0] = iStart;
		m_Aux[0] = ( uint32_t )rOffsets[iStart];
		m_Marks[iStart] = 1;
		rOrder[nWritten++] = iStart;
		while ( nDepth != 0 ) {
			const uint32_t iVertex = m_Work[nDepth - 1];
			uint32_t& iEdge = m_Aux[nDepth - 1];
			if ( iEdge == rOffsets[iVertex + 1] ) {
				--nDepth;
				continue;
			}
			const uint32_t iNext = rEdges[iEdge++];
			if ( m_Marks[iNext] == 0 ) {
				m_Marks[iNext] = 1;
				rOrder[nWritten++] = iNext;
				m_Work[nDepth] = iNext;
				m_Aux[nDepth++] = ( uint32_t )rOffsets[iNext];
			}
		}
		return true;
	}

	// On a cycle, the output contains the acyclic prefix and the call returns false.
	template <typename Graph>
	bool try_topological_sort( const Graph& rGraph, SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		return try_topological_sort_internal( rGraph, rOrder, nWritten ) && nWritten == rGraph.vertex_count();
	}

	template <typename Graph>
	bool try_has_cycle( const Graph& rGraph, bool& bCycle ) noexcept
	{
		bCycle = false;
		uint32_t nWritten = 0;
		if ( !try_topological_sort_internal( rGraph, SIRSpan<uint32_t>( m_Work.data(), m_Work.size() ), nWritten ) ) {
			return false;
		}
		bCycle = nWritten != rGraph.vertex_count();
		return true;
	}

	// Cooked indegrees are immutable metadata of exactly this graph.
	template <typename Graph>
	bool try_topological_sort_cooked( const Graph& rGraph, SIRSpan<const uint32_t> rIndegrees, SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( rIndegrees.size() != nVertices || nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rOrder );
		if ( !eResult ) {
			return eResult;
		}
		if ( nVertices == 0 ) {
			return true;
		}
		memcpy( m_Aux.data(), rIndegrees.data(), size_t( nVertices ) * sizeof( uint32_t ) );
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			if ( m_Aux[i] == 0 ) {
				rOrder[nWritten++] = i;
			}
		}
		for ( uint32_t i = 0; i < nWritten; ++i ) {
			SIRGraphNeighborCursor cursor = rGraph.begin_neighbors( rOrder[i] );
			uint32_t iNeighbor;
			while ( rGraph.next_neighbor( cursor, iNeighbor ) ) {
				if ( m_Aux[iNeighbor] == 0 ) {
					return false;
				}
				if ( --m_Aux[iNeighbor] == 0 ) {
					rOrder[nWritten++] = iNeighbor;
				}
			}
		}
		return nWritten == nVertices ? true : false;
	}

	// Iterative Tarjan: caller output doubles as discovery indices until a
	// component is finalized. Work=lowlink, Aux=active stack, Marks=state.
	template <typename Graph>
	bool try_strongly_connected_components_tarjan( const Graph& rGraph, SIRSpan<uint32_t> rComponents, uint32_t& nComponents ) noexcept
	{
		nComponents = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Frames.size() || nVertices > m_Work.size() || nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rComponents );
		if ( !eResult ) {
			return eResult;
		}
		clear_marks( nVertices );
		uint32_t nDiscovery = 0, nActive = 0;
		for ( uint32_t iRoot = 0; iRoot < nVertices; ++iRoot ) {
			if ( m_Marks[iRoot] != 0 ) {
				continue;
			}
			uint32_t nDepth = 1;
			m_Frames[0] = { iRoot, rGraph.begin_neighbors( iRoot ) };
			m_Marks[iRoot] = 1;
			m_Work[iRoot] = rComponents[iRoot] = nDiscovery++;
			m_Aux[nActive++] = iRoot;
			while ( nDepth != 0 ) {
				Frame& rFrame = m_Frames[nDepth - 1];
				const uint32_t iVertex = rFrame.iVertex;
				uint32_t iNeighbor;
				if ( rGraph.next_neighbor( rFrame.cursor, iNeighbor ) ) {
					if ( m_Marks[iNeighbor] == 0 ) {
						m_Marks[iNeighbor] = 1;
						m_Work[iNeighbor] = rComponents[iNeighbor] = nDiscovery++;
						m_Aux[nActive++] = iNeighbor;
						m_Frames[nDepth++] = { iNeighbor, rGraph.begin_neighbors( iNeighbor ) };
					} else if ( m_Marks[iNeighbor] == 1 ) {
						m_Work[iVertex] = std::min( m_Work[iVertex], rComponents[iNeighbor] );
					}
					continue;
				}
				if ( m_Work[iVertex] == rComponents[iVertex] ) {
					uint32_t iMember;
					do {
						iMember = m_Aux[--nActive];
						m_Marks[iMember] = 2;
						rComponents[iMember] = nComponents;
					} while ( iMember != iVertex );
					++nComponents;
				}
				--nDepth;
				if ( nDepth != 0 ) {
					const uint32_t iParent = m_Frames[nDepth - 1].iVertex;
					m_Work[iParent] = std::min( m_Work[iParent], m_Work[iVertex] );
				}
			}
		}
		return true;
	}

	// Caller supplies the transpose of the same graph, with unchanged dense IDs.
	// Kosaraju: finishing order in G, reachability in G^T in reverse finish order.
	template <typename Graph, typename ReverseGraph>
	bool try_strongly_connected_components( const Graph& rGraph, const ReverseGraph& rReverse, SIRSpan<uint32_t> rComponents, uint32_t& nComponents ) noexcept
	{
		nComponents = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Frames.size() || nVertices > m_Work.size() || nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rComponents );
		if ( !eResult ) {
			return eResult;
		}
		if ( rReverse.vertex_count() != nVertices ) {
			return false;
		}
		clear_marks( nVertices );
		uint32_t nWritten = 0;
		for ( uint32_t iVertex = 0; iVertex < nVertices; ++iVertex ) {
			if ( m_Marks[iVertex] == 0 ) {
				depth_first<true>( rGraph, iVertex, m_Work.data(), nWritten );
			}
		}
		clear_marks( nVertices );
		for ( uint32_t i = nWritten; i != 0; --i ) {
			const uint32_t iVertex = m_Work[i - 1];
			if ( m_Marks[iVertex] == 0 ) {
				label_reachable( rReverse, iVertex, rComponents.data(), nComponents++ );
			}
		}
		return true;
	}

	// Undirected connectivity: the input must contain both directions.
	template <typename Graph>
	bool try_connected_components( const Graph& rGraph, SIRSpan<uint32_t> rComponents, uint32_t& nComponents ) noexcept
	{
		nComponents = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rComponents );
		if ( !eResult ) {
			return eResult;
		}
		clear_marks( nVertices );
		for ( uint32_t iVertex = 0; iVertex < nVertices; ++iVertex ) {
			if ( m_Marks[iVertex] == 0 ) {
				label_reachable( rGraph, iVertex, rComponents.data(), nComponents++ );
			}
		}
		return true;
	}

	// Output maps old vertex ID to new ID in a BFS forest order.
	template <typename Graph>
	bool try_breadth_first_permutation( const Graph& rGraph, SIRSpan<uint32_t> rNewIdByOld ) noexcept
	{
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Work.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rNewIdByOld );
		if ( !eResult ) {
			return eResult;
		}
		breadth_first_forest( rGraph );
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			rNewIdByOld[m_Work[i]] = i;
		}
		return true;
	}

	// Lightweight bounded-size partitioning in BFS order. No minimum-cut claim.
	struct PartitionOutput
	{
		SIRSpan<uint32_t> rPartitionByVertex{};
		uint32_t nPartitions = 0;
	};

	template <typename Graph>
	bool try_partition_breadth_first( const Graph& rGraph, uint32_t nMaxVertices, PartitionOutput& rOutput ) noexcept
	{
		rOutput.nPartitions = 0;
		if ( nMaxVertices == 0 ) {
			return false;
		}
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Work.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rOutput.rPartitionByVertex );
		if ( !eResult ) {
			return eResult;
		}
		breadth_first_forest( rGraph );
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			rOutput.rPartitionByVertex[m_Work[i]] = i / nMaxVertices;
		}
		rOutput.nPartitions = nVertices / nMaxVertices + ( nVertices % nMaxVertices != 0 );
		return true;
	}

	// One greedy refinement pass for symmetric graphs, preserving capacity.
	// Existing partition IDs remain stable; move only to a strictly better neighbor partition.
	template <typename Graph>
	bool try_refine_partitions( const Graph& rGraph, uint32_t nMaxVertices, PartitionOutput& rOutput, SIRSpan<uint32_t> rSizes ) noexcept
	{
		const uint32_t nVertices = rGraph.vertex_count(), nPartitions = rOutput.nPartitions;
		if ( rSizes.size() < nPartitions || nPartitions > m_Work.size() || nPartitions > m_Aux.size() || rOutput.rPartitionByVertex.size() < nVertices ||
			 nMaxVertices == 0 ) {
			return false;
		}
		if ( nPartitions == 0 ) {
			return nVertices == 0 ? true : false;
		}
		memset( rSizes.data(), 0, size_t( nPartitions ) * sizeof( uint32_t ) );
		memset( m_Work.data(), 0, size_t( nPartitions ) * sizeof( uint32_t ) );
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			const uint32_t p = rOutput.rPartitionByVertex[i];
			if ( p >= nPartitions || rSizes[p] >= nMaxVertices ) {
				return false;
			}
			++rSizes[p];
		}
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			const uint32_t iOld = rOutput.rPartitionByVertex[i];
			uint32_t nTouched = 0;
			SIRGraphNeighborCursor cursor = rGraph.begin_neighbors( i );
			uint32_t v;
			while ( rGraph.next_neighbor( cursor, v ) ) {
				if ( v == i ) {
					continue;
				}
				const uint32_t p = rOutput.rPartitionByVertex[v];
				if ( m_Work[p]++ == 0 ) {
					m_Aux[nTouched++] = p;
				}
			}
			uint32_t iBest = iOld, nBest = m_Work[iOld];
			for ( uint32_t j = 0; j < nTouched; ++j ) {
				const uint32_t p = m_Aux[j];
				if ( rSizes[p] < nMaxVertices && m_Work[p] > nBest ) {
					iBest = p;
					nBest = m_Work[p];
				}
				m_Work[p] = 0;
			}
			if ( iBest != iOld ) {
				--rSizes[iOld];
				++rSizes[iBest];
				rOutput.rPartitionByVertex[i] = iBest;
			}
		}
		return true;
	}

	// Cold conversion: allocates builder scratch and new topology. Keeps all
	// edges, including duplicates and loops. Failure leaves output unchanged.
	template <typename Graph, typename Offset>
	bool try_transpose( const Graph& rGraph, SIRGraphBuilder& rBuilder, SIRCSRGraph<Offset>& rOutput ) noexcept
	{
		return build_converted( rGraph, SIRSpan<const uint32_t>(), rBuilder, rOutput );
	}

	template <typename Graph, typename Offset>
	bool try_build_reordered( const Graph& rGraph, SIRSpan<const uint32_t> rNewIdByOld, SIRGraphBuilder& rBuilder, SIRCSRGraph<Offset>& rOutput ) noexcept
	{
		const uint32_t nVertices = rGraph.vertex_count();
		if ( rNewIdByOld.size() != nVertices || nVertices > m_Marks.size() || !SIRCSROperations::valid_span( rNewIdByOld.data(), nVertices ) ) {
			return false;
		}
		clear_marks( nVertices );
		for ( uint32_t iVertex : rNewIdByOld ) {
			if ( iVertex >= nVertices || m_Marks[iVertex] != 0 ) {
				return false;
			}
			m_Marks[iVertex] = 1;
		}
		return build_converted( rGraph, rNewIdByOld, rBuilder, rOutput );
	}

	// Edge properties are a parallel CSR plane; edge ordinal is preserved even
	// for parallel edges. Negative or nonfinite input weights are rejected.
	// SIZE_OVERFLOW reports a reachable relaxation outside finite double range.
	struct DijkstraIO
	{
		SIRSpan<const double> rWeights{};
		SIRSpan<double> rDistances{};
	};

	template <typename Offset, uint32_t HeapArity = 2>
	bool try_dijkstra( const SIRCSRGraph<Offset>& rGraph, uint32_t iStart, DijkstraIO io ) noexcept
	{
		static_assert( HeapArity == 2 || HeapArity == 4 || HeapArity == 8, "Supported indexed heap arities" );
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Work.size() || nVertices > m_Aux.size() ) {
			return false;
		}
		if ( iStart >= nVertices || io.rWeights.size() != rGraph.edge_count() ) {
			return false;
		}
		if ( !SIRCSROperations::valid_span( io.rWeights.data(), io.rWeights.size() ) ) {
			return false;
		}
		const bool eResult = check_output( nVertices, io.rDistances );
		if ( !eResult ) {
			return eResult;
		}
		for ( double fWeight : io.rWeights ) {
			if ( fWeight < 0 || !std::isfinite( fWeight ) ) {
				return false;
			}
		}
		const double fInfinity = std::numeric_limits<double>::infinity();
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			io.rDistances[i] = fInfinity;
			m_Aux[i] = UINT32_MAX;
		}
		clear_marks( nVertices );
		io.rDistances[iStart] = 0;
		uint32_t nHeap = 0;
		push_or_decrease<HeapArity>( iStart, nHeap, io.rDistances.data() );
		bool bOverflow = false;
		const SIRSpan<const Offset> rOffsets = rGraph.row_offsets();
		const SIRSpan<const uint32_t> rEdges = rGraph.edge_destinations();
		while ( nHeap != 0 ) {
			const uint32_t iVertex = pop_minimum<HeapArity>( nHeap, io.rDistances.data() );
			m_Marks[iVertex] = 1;
			for ( Offset iEdge = rOffsets[iVertex]; iEdge < rOffsets[iVertex + 1]; ++iEdge ) {
				const uint32_t iNeighbor = rEdges[iEdge];
				if ( m_Marks[iNeighbor] != 0 ) {
					continue;
				}
				const double fCandidate = io.rDistances[iVertex] + io.rWeights[iEdge];
				if ( !std::isfinite( fCandidate ) ) {
					bOverflow = true;
					continue;
				}
				if ( fCandidate < io.rDistances[iNeighbor] ) {
					io.rDistances[iNeighbor] = fCandidate;
					push_or_decrease<HeapArity>( iNeighbor, nHeap, io.rDistances.data() );
				}
			}
		}
		return bOverflow ? false : true;
	}

	struct IntegerDijkstraIO
	{
		SIRSpan<const uint32_t> rWeights{};
		SIRSpan<uint64_t> rDistances{};
	};

	// Bucket count is a power of two strictly greater than every edge weight.
	// The caller provides the bucket heads; scratch is otherwise reused.
	template <typename Offset>
	bool try_dijkstra_bounded( const SIRCSRGraph<Offset>& rGraph, uint32_t iStart, IntegerDijkstraIO io, SIRSpan<uint32_t> rBuckets ) noexcept
	{
		if ( rBuckets.empty() || rBuckets.size() > UINT32_MAX || ( rBuckets.size() & ( rBuckets.size() - 1 ) ) != 0 ) {
			return false;
		}
		if ( io.rWeights.size() != rGraph.edge_count() || !SIRCSROperations::valid_span( io.rWeights.data(), io.rWeights.size() ) ) {
			return false;
		}
		for ( uint32_t nWeight : io.rWeights ) {
			if ( nWeight >= rBuckets.size() ) {
				return false;
			}
		}
		return integer_paths<false>( rGraph, iStart, io, rBuckets );
	}

	struct BoundedDijkstraIO
	{
		IntegerDijkstraIO paths;
		SIRSpan<uint32_t> rBuckets{};
		uint32_t nMaxWeight;
	};

	template <typename Offset>
	bool try_dijkstra_bounded_verified( const SIRCSRGraph<Offset>& rGraph, uint32_t iStart, BoundedDijkstraIO io ) noexcept
	{
		if ( io.rBuckets.empty() || io.rBuckets.size() > UINT32_MAX || ( io.rBuckets.size() & ( io.rBuckets.size() - 1 ) ) != 0 ) {
			return false;
		}
		if ( io.nMaxWeight >= io.rBuckets.size() ) {
			return false;
		}
#if SIR_CONTAINER_VALIDATE
		if ( !SIRCSROperations::valid_span( io.paths.rWeights.data(), io.paths.rWeights.size() ) ) {
			return false;
		}
		for ( uint32_t nWeight : io.paths.rWeights ) {
			if ( nWeight > io.nMaxWeight ) {
				return false;
			}
		}
		return integer_paths<false>( rGraph, iStart, io.paths, io.rBuckets );
#else
		return integer_paths<false>( rGraph, iStart, io.paths, io.rBuckets );
#endif
	}

	template <typename Offset>
	bool try_dijkstra_radix( const SIRCSRGraph<Offset>& rGraph, uint32_t iStart, IntegerDijkstraIO io ) noexcept
	{
		uint32_t szBuckets[65];
		return integer_paths<true>( rGraph, iStart, io, SIRSpan<uint32_t>( szBuckets, 65 ) );
	}

private:
	template <typename Graph>
	bool try_topological_sort_internal( const Graph& rGraph, SIRSpan<uint32_t> rOrder, uint32_t& nWritten ) noexcept
	{
		nWritten = 0;
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Aux.size() ) {
			return false;
		}
		const bool eResult = check_output( nVertices, rOrder );
		if ( !eResult ) {
			return eResult;
		}
		if ( nVertices == 0 ) {
			return true;
		}
		memset( m_Aux.data(), 0, size_t( nVertices ) * sizeof( uint32_t ) );
		for ( uint32_t iVertex = 0; iVertex < nVertices; ++iVertex ) {
			SIRGraphNeighborCursor cursor = rGraph.begin_neighbors( iVertex );
			uint32_t iNeighbor = 0;
			while ( rGraph.next_neighbor( cursor, iNeighbor ) ) {
				if ( m_Aux[iNeighbor] == UINT32_MAX ) {
					return false;
				}
				++m_Aux[iNeighbor];
			}
		}
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			if ( m_Aux[i] == 0 ) {
				rOrder[nWritten++] = i;
			}
		}
		for ( uint32_t iRead = 0; iRead < nWritten; ++iRead ) {
			SIRGraphNeighborCursor cursor = rGraph.begin_neighbors( rOrder[iRead] );
			uint32_t iNeighbor = 0;
			while ( rGraph.next_neighbor( cursor, iNeighbor ) ) {
				if ( --m_Aux[iNeighbor] == 0 ) {
					rOrder[nWritten++] = iNeighbor;
				}
			}
		}
		return true;
	}

	static constexpr uint32_t NO_VERTEX = UINT32_MAX;
	static constexpr uint64_t INFINITE_DISTANCE = UINT64_MAX;

	static uint32_t radix_index( uint64_t nKey, uint64_t nLast ) noexcept
	{
		const uint64_t nDelta = nKey ^ nLast;
		if ( nDelta == 0 ) {
			return 0;
		}
#if defined( __clang__ ) || defined( __GNUC__ )
		return 64 - ( uint32_t )__builtin_clzll( nDelta );
#else
		uint64_t nValue = nDelta;
		uint32_t nBits = 0;
		while ( nValue != 0 ) {
			++nBits;
			nValue >>= 1;
		}
		return nBits;
#endif
	}

	template <bool Radix>
	static uint32_t bucket_index( uint64_t nKey, uint64_t nLast, uint32_t nMask ) noexcept
	{
		if constexpr ( Radix ) {
			return radix_index( nKey, nLast );
		}
		return ( uint32_t )nKey & nMask;
	}

	void link_bucket( uint32_t iVertex, uint32_t& iHead ) noexcept
	{
		m_Work[iVertex] = iHead;
		m_Aux[iVertex] = NO_VERTEX;
		if ( iHead != NO_VERTEX ) {
			m_Aux[iHead] = iVertex;
		}
		iHead = iVertex;
	}

	void unlink_bucket( uint32_t iVertex, uint32_t& iHead ) noexcept
	{
		const uint32_t iNext = m_Work[iVertex];
		const uint32_t iPrev = m_Aux[iVertex];
		if ( iPrev == NO_VERTEX ) {
			iHead = iNext;
		} else {
			m_Work[iPrev] = iNext;
		}
		if ( iNext != NO_VERTEX ) {
			m_Aux[iNext] = iPrev;
		}
	}

	void redistribute_radix( uint64_t& nLast, SIRSpan<uint32_t> rBuckets, SIRSpan<uint64_t> rDistances ) noexcept
	{
		uint32_t iBucket = 1;
		while ( rBuckets[iBucket] == NO_VERTEX ) {
			++iBucket;
		}
		uint64_t nMinimum = INFINITE_DISTANCE;
		for ( uint32_t i = rBuckets[iBucket]; i != NO_VERTEX; i = m_Work[i] ) {
			nMinimum = std::min( nMinimum, rDistances[i] );
		}
		nLast = nMinimum;
		uint32_t iVertex = rBuckets[iBucket];
		rBuckets[iBucket] = NO_VERTEX;
		while ( iVertex != NO_VERTEX ) {
			const uint32_t iNext = m_Work[iVertex];
			link_bucket( iVertex, rBuckets[radix_index( rDistances[iVertex], nLast )] );
			iVertex = iNext;
		}
	}

	template <bool Radix, typename Offset>
	bool integer_paths( const SIRCSRGraph<Offset>& rGraph, uint32_t iStart, IntegerDijkstraIO io, SIRSpan<uint32_t> rBuckets ) noexcept
	{
		const uint32_t nVertices = rGraph.vertex_count();
		if ( nVertices > m_Work.size() || nVertices > m_Aux.size() ) {
			return false;
		}
		if ( iStart >= nVertices || io.rWeights.size() != rGraph.edge_count() || !SIRCSROperations::valid_span( io.rWeights.data(), io.rWeights.size() ) ) {
			return false;
		}
		const bool eResult = check_output( nVertices, io.rDistances );
		if ( !eResult ) {
			return eResult;
		}
		SIR_CONTAINER_REQUIRE( rBuckets.data() != nullptr, false );
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			io.rDistances[i] = INFINITE_DISTANCE;
		}
		for ( uint32_t& iHead : rBuckets ) {
			iHead = NO_VERTEX;
		}
		clear_marks( nVertices );
		io.rDistances[iStart] = 0;
		link_bucket( iStart, rBuckets[0] );
		uint32_t nQueued = 1;
		uint64_t nLast = 0;
		const uint32_t nMask = ( uint32_t )rBuckets.size() - 1;
		const SIRSpan<const Offset> rOffsets = rGraph.row_offsets();
		const SIRSpan<const uint32_t> rEdges = rGraph.edge_destinations();
		while ( nQueued != 0 ) {
			uint32_t iBucket = bucket_index<Radix>( nLast, nLast, nMask );
			if constexpr ( Radix ) {
				if ( rBuckets[0] == NO_VERTEX ) {
					redistribute_radix( nLast, rBuckets, io.rDistances );
				}
			} else {
				while ( rBuckets[iBucket] == NO_VERTEX ) {
					++nLast;
					iBucket = ( uint32_t )nLast & nMask;
				}
			}
			const uint32_t iVertex = rBuckets[iBucket];
			unlink_bucket( iVertex, rBuckets[iBucket] );
			--nQueued;
			m_Marks[iVertex] = 1;
			for ( Offset iEdge = rOffsets[iVertex]; iEdge < rOffsets[iVertex + 1]; ++iEdge ) {
				const uint32_t iNeighbor = rEdges[iEdge];
				if ( m_Marks[iNeighbor] != 0 ) {
					continue;
				}
				const uint64_t nOld = io.rDistances[iNeighbor];
				const uint64_t nCandidate = nLast + io.rWeights[iEdge];
				if ( nCandidate >= nOld ) {
					continue;
				}
				if ( nOld != INFINITE_DISTANCE ) {
					unlink_bucket( iNeighbor, rBuckets[bucket_index<Radix>( nOld, nLast, nMask )] );
				} else {
					++nQueued;
				}
				io.rDistances[iNeighbor] = nCandidate;
				link_bucket( iNeighbor, rBuckets[bucket_index<Radix>( nCandidate, nLast, nMask )] );
			}
		}
		return true;
	}

	struct Frame
	{
		uint32_t iVertex;
		SIRGraphNeighborCursor cursor;
	};

	template <typename T>
	bool check_output( uint32_t nVertices, SIRSpan<T> rOutput ) const noexcept
	{
		if ( nVertices > m_Marks.size() || rOutput.size() < nVertices ) {
			return false;
		}
		if ( !SIRCSROperations::valid_span( rOutput.data(), nVertices ) ) {
			return false;
		}
		return true;
	}

	void clear_marks( uint32_t nVertices ) noexcept
	{
		if ( nVertices != 0 ) {
			memset( m_Marks.data(), 0, nVertices );
		}
	}

	template <typename Graph>
	void breadth_first( const Graph& rGraph, uint32_t iStart, uint32_t *pOrder, uint32_t& nWritten ) noexcept
	{
		const uint32_t iRead = nWritten;
		m_Marks[iStart] = 1;
		pOrder[nWritten++] = iStart;
		breadth_first_queue( rGraph, iRead, pOrder, nWritten );
	}

	template <typename Graph>
	void breadth_first_queue( const Graph& rGraph, uint32_t iRead, uint32_t *pOrder, uint32_t& nWritten ) noexcept
	{
		if constexpr ( std::is_same<Graph, SIRPackedCSRGraph>::value ) {
			struct Visitor
			{
				uint8_t *pMarks;
				uint32_t *pOrder;
				uint32_t& nWritten;

				void operator()( uint32_t iNeighbor ) noexcept
				{
					if ( pMarks[iNeighbor] == 0 ) {
						pMarks[iNeighbor] = 1;
						pOrder[nWritten++] = iNeighbor;
					}
				}
			};

			Visitor visitor{ m_Marks.data(), pOrder, nWritten };
			while ( iRead < nWritten ) {
				rGraph.for_each_neighbor( pOrder[iRead++], visitor );
			}
		} else {
			while ( iRead < nWritten ) {
				SIRGraphNeighborCursor cursor = rGraph.begin_neighbors( pOrder[iRead++] );
				uint32_t iNeighbor = 0;
				while ( rGraph.next_neighbor( cursor, iNeighbor ) ) {
					if ( m_Marks[iNeighbor] == 0 ) {
						m_Marks[iNeighbor] = 1;
						pOrder[nWritten++] = iNeighbor;
					}
				}
			}
		}
	}

	template <typename Graph>
	void breadth_first_forest( const Graph& rGraph ) noexcept
	{
		const uint32_t nVertices = rGraph.vertex_count();
		clear_marks( nVertices );
		uint32_t nWritten = 0;
		for ( uint32_t iVertex = 0; iVertex < nVertices; ++iVertex ) {
			if ( m_Marks[iVertex] == 0 ) {
				breadth_first( rGraph, iVertex, m_Work.data(), nWritten );
			}
		}
	}

	template <bool bPostorder, typename Graph>
	void depth_first( const Graph& rGraph, uint32_t iStart, uint32_t *pOrder, uint32_t& nWritten ) noexcept
	{
		uint32_t nDepth = 1;
		m_Marks[iStart] = 1;
		m_Frames[0] = { iStart, rGraph.begin_neighbors( iStart ) };
		if constexpr ( !bPostorder ) {
			pOrder[nWritten++] = iStart;
		}
		while ( nDepth != 0 ) {
			Frame& rFrame = m_Frames[nDepth - 1];
			uint32_t iNeighbor = 0;
			if ( rGraph.next_neighbor( rFrame.cursor, iNeighbor ) ) {
				if ( m_Marks[iNeighbor] == 0 ) {
					m_Marks[iNeighbor] = 1;
					m_Frames[nDepth++] = { iNeighbor, rGraph.begin_neighbors( iNeighbor ) };
					if constexpr ( !bPostorder ) {
						pOrder[nWritten++] = iNeighbor;
					}
				}
			} else {
				if constexpr ( bPostorder ) {
					pOrder[nWritten++] = rFrame.iVertex;
				}
				--nDepth;
			}
		}
	}

	template <typename Graph>
	void label_reachable( const Graph& rGraph, uint32_t iStart, uint32_t *pComponents, uint32_t iComponent ) noexcept
	{
		uint32_t nWork = 1;
		m_Aux[0] = iStart;
		m_Marks[iStart] = 1;
		while ( nWork != 0 ) {
			const uint32_t iVertex = m_Aux[--nWork];
			pComponents[iVertex] = iComponent;
			SIRGraphNeighborCursor cursor = rGraph.begin_neighbors( iVertex );
			uint32_t iNeighbor = 0;
			while ( rGraph.next_neighbor( cursor, iNeighbor ) ) {
				if ( m_Marks[iNeighbor] == 0 ) {
					m_Marks[iNeighbor] = 1;
					m_Aux[nWork++] = iNeighbor;
				}
			}
		}
	}

	template <typename Graph, typename Offset>
	bool build_converted( const Graph& rGraph, SIRSpan<const uint32_t> rNewIdByOld, SIRGraphBuilder& rBuilder, SIRCSRGraph<Offset>& rOutput ) noexcept
	{
		return rBuilder.try_build_converted( rGraph, rNewIdByOld, rOutput );
	}

	// Indexed heap stores vertex IDs, never duplicates; capacity is V.
	template <uint32_t HeapArity>
	void push_or_decrease( uint32_t iVertex, uint32_t& nHeap, const double *pDistances ) noexcept
	{
		uint32_t iHole = m_Aux[iVertex];
		if ( iHole == UINT32_MAX ) {
			iHole = nHeap++;
		}
		while ( iHole != 0 ) {
			const uint32_t iParent = ( iHole - 1 ) / HeapArity;
			const uint32_t iParentVertex = m_Work[iParent];
			if ( pDistances[iParentVertex] <= pDistances[iVertex] ) {
				break;
			}
			m_Work[iHole] = iParentVertex;
			m_Aux[iParentVertex] = iHole;
			iHole = iParent;
		}
		m_Work[iHole] = iVertex;
		m_Aux[iVertex] = iHole;
	}

	template <uint32_t HeapArity>
	uint32_t pop_minimum( uint32_t& nHeap, const double *pDistances ) noexcept
	{
		const uint32_t iMinimum = m_Work[0];
		m_Aux[iMinimum] = UINT32_MAX;
		const uint32_t iReplacement = m_Work[--nHeap];
		if ( nHeap == 0 ) {
			return iMinimum;
		}
		uint32_t iHole = 0;
		while ( nHeap > 1 && iHole <= ( nHeap - 2 ) / HeapArity ) {
			const uint32_t iFirst = iHole * HeapArity + 1;
			const uint32_t nChildren = std::min( HeapArity, nHeap - iFirst );
			uint32_t iChild = iFirst;
			for ( uint32_t i = 1; i < nChildren; ++i ) {
				if ( pDistances[m_Work[iFirst + i]] < pDistances[m_Work[iChild]] ) {
					iChild = iFirst + i;
				}
			}
			const uint32_t iChildVertex = m_Work[iChild];
			if ( pDistances[iReplacement] <= pDistances[iChildVertex] ) {
				break;
			}
			m_Work[iHole] = iChildVertex;
			m_Aux[iChildVertex] = iHole;
			iHole = iChild;
		}
		m_Work[iHole] = iReplacement;
		m_Aux[iReplacement] = iHole;
		return iMinimum;
	}

	SIRVector<Frame> m_Frames;
	SIRVector<uint32_t> m_Work;
	SIRVector<uint32_t> m_Aux;
	SIRVector<uint8_t> m_Marks;
};

#endif // __SIR_GRAPHALGORITHMS_H__
