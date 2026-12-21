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

#ifndef __SIR_GRAPHBUILDER_H__
#define __SIR_GRAPHBUILDER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Graphs/SIRCSRGraph.h>

// Construction is exclusive. External input is validated in every configuration.
class SIRGraphBuilder
{
public:
	struct EdgeInput
	{
		uint32_t iSource;
		uint32_t iDestination;
	};
	enum class DuplicatePolicy : uint8_t
	{
		REJECT,
		REMOVE,
		KEEP
	};
	enum class SelfLoopPolicy : uint8_t
	{
		REJECT,
		REMOVE,
		KEEP
	};

	struct BuildOptions
	{
		bool bUndirected = false;
		bool bSortRows = true;
		DuplicatePolicy eDuplicates = DuplicatePolicy::REMOVE;
		SelfLoopPolicy eSelfLoops = SelfLoopPolicy::KEEP;
	};

	explicit SIRGraphBuilder( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Cursors( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRGraphBuilder, CAN_FALLIBLE_COPY>::Type;

	SIRGraphBuilder( CopyArgument rOther )
		: SIRGraphBuilder( rOther.m_Cursors.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRGraphBuilder( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRGraphBuilder( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRGraphBuilder& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRGraphBuilder *pDestination, const SIRGraphBuilder& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRGraphBuilder( rSource.m_Cursors.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRGraphBuilder();
		return false;
	}

	bool try_copy_from( const SIRGraphBuilder& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRGraphBuilder replacement( m_Cursors.get_allocator() );
		if ( !replacement.m_Cursors.try_copy_from( rOther.m_Cursors ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRGraphBuilder( SIRGraphBuilder&& rOther ) noexcept
		: SIRGraphBuilder( rOther.m_Cursors.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRGraphBuilder& operator=( SIRGraphBuilder&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_Cursors = std::move( rOther.m_Cursors );
		}
		return *this;
	}

	~SIRGraphBuilder( void ) noexcept = default;


	template <typename Offset>
	bool try_build( SIRSpan<const EdgeInput> rEdges, uint32_t nVertices, BuildOptions options, SIRCSRGraph<Offset>& rOutput ) noexcept
	{
		if ( nVertices == UINT32_MAX || rEdges.size() > UINT32_MAX ) {
			return false;
		}
		if ( !valid_options( options ) || !SIRCSROperations::valid_span( rEdges.data(), rEdges.size() ) ) {
			return false;
		}
		SIRCSRGraph<Offset> replacement( rOutput.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_RowOffsets, nVertices + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRCSROperations::resize( m_Cursors, nVertices );
		if ( !eResult ) {
			return eResult;
		}
		uint64_t nEdges = 0;
		for ( const EdgeInput& rEdge : rEdges ) {
			if ( rEdge.iSource >= nVertices || rEdge.iDestination >= nVertices ) {
				return false;
			}
			const bool bSelf = rEdge.iSource == rEdge.iDestination;
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REJECT ) {
				return false;
			}
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REMOVE ) {
				continue;
			}
			nEdges += options.bUndirected && !bSelf ? 2 : 1;
			if ( nEdges > UINT32_MAX ) {
				return false;
			}
			++replacement.m_RowOffsets[rEdge.iSource + 1];
			if ( options.bUndirected && !bSelf ) {
				++replacement.m_RowOffsets[rEdge.iDestination + 1];
			}
		}
		for ( uint32_t iVertex = 0; iVertex < nVertices; ++iVertex ) {
			replacement.m_RowOffsets[iVertex + 1] += replacement.m_RowOffsets[iVertex];
			m_Cursors[iVertex] = ( uint32_t )replacement.m_RowOffsets[iVertex];
		}
		eResult = SIRCSROperations::resize( replacement.m_EdgeDestinations, ( uint32_t )nEdges );
		if ( !eResult ) {
			return eResult;
		}
		for ( const EdgeInput& rEdge : rEdges ) {
			const bool bSelf = rEdge.iSource == rEdge.iDestination;
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REMOVE ) {
				continue;
			}
			replacement.m_EdgeDestinations[m_Cursors[rEdge.iSource]++] = rEdge.iDestination;
			if ( options.bUndirected && !bSelf ) {
				replacement.m_EdgeDestinations[m_Cursors[rEdge.iDestination]++] = rEdge.iSource;
			}
		}
		eResult = finalize_rows( replacement, options );
		if ( eResult ) {
			rOutput.swap( replacement );
		}
		return eResult;
	}

	// Cooked CSR input. Verified mode is a caller-established immutable contract;
	// debug checks the entire topology. No sorting or per-vertex scatter.
	template <typename Offset>
	bool try_build_presorted( SIRSpan<const Offset> rOffsets, SIRSpan<const uint32_t> rEdges, SIRCSRGraph<Offset>& rOutput ) noexcept
	{
		if ( rOffsets.empty() || rOffsets.size() > UINT32_MAX || rEdges.size() > UINT32_MAX ) {
			return false;
		}
		if ( rOffsets[0] != 0 || rOffsets[rOffsets.size() - 1] != rEdges.size() ) {
			return false;
		}
#if SIR_CONTAINER_VALIDATE
		for ( size_t i = 1; i < rOffsets.size(); ++i ) {
			if ( rOffsets[i] < rOffsets[i - 1] || rOffsets[i] > rEdges.size() ) {
				return false;
			}
			for ( Offset j = rOffsets[i - 1]; j < rOffsets[i]; ++j ) {
				if ( rEdges[j] >= rOffsets.size() - 1 || ( j != rOffsets[i - 1] && rEdges[j] < rEdges[j - 1] ) ) {
					return false;
				}
			}
		}
#endif
		SIRCSRGraph<Offset> replacement( rOutput.get_allocator() );
		bool eResult = replacement.m_RowOffsets.assign( rOffsets.data(), ( uint32_t )rOffsets.size() );
		if ( eResult ) {
			eResult = replacement.m_EdgeDestinations.assign( rEdges.data(), ( uint32_t )rEdges.size() );
		}
		if ( eResult ) {
			replacement.m_bSorted = true;
			rOutput.swap( replacement );
		}
		return eResult;
	}

	struct ParallelInput
	{
		SIRSpan<const EdgeInput> rEdges{};
		uint32_t nVertices;
		uint32_t nWorkers;
		bool bSortRows;
	};

	// Directed KEEP construction. Executor synchronously runs [0,nTasks)
	// exactly once, joins before returning. Histogram and scatter own disjoint lanes.
	template <typename Offset, typename Executor>
	bool try_build_parallel( ParallelInput input, SIRCSRGraph<Offset>& rOutput, Executor& rExecutor ) noexcept
	{
		if ( input.nVertices == UINT32_MAX || input.nWorkers == 0 || input.rEdges.size() > UINT32_MAX ) {
			return false;
		}
		const uint64_t nCells = uint64_t( input.nVertices ) * input.nWorkers;
		if ( nCells > UINT32_MAX ) {
			return false;
		}
		SIRVector<uint32_t> counts( m_Cursors.get_allocator() );
		SIRVector<uint8_t> failures( m_Cursors.get_allocator() );
		bool eResult = SIRCSROperations::resize( counts, ( uint32_t )nCells );
		if ( eResult ) {
			eResult = SIRCSROperations::resize( failures, input.nWorkers );
		}
		if ( !eResult ) {
			return eResult;
		}
		if ( nCells != 0 ) {
			memset( counts.data(), 0, size_t( nCells ) * sizeof( uint32_t ) );
		}

		struct CountTask
		{
			ParallelInput input;
			uint32_t *pCounts;
			uint8_t *pFailures;

			void operator()( uint32_t iBegin, uint32_t iEnd ) const noexcept
			{
				for ( uint32_t w = iBegin; w < iEnd; ++w ) {
					pFailures[w] = 0;
					const uint64_t iFirst = uint64_t( input.rEdges.size() ) * w / input.nWorkers,
								   iLast = uint64_t( input.rEdges.size() ) * ( w + 1 ) / input.nWorkers;
					for ( uint64_t j = iFirst; j < iLast; ++j ) {
						const EdgeInput& e = input.rEdges[j];
						if ( e.iSource >= input.nVertices || e.iDestination >= input.nVertices ) {
							pFailures[w] = 1;
							break;
						}
						++pCounts[size_t( w ) * input.nVertices + e.iSource];
					}
				}
			}
		} countTask{ input, counts.data(), failures.data() };

		rExecutor( input.nWorkers, countTask );
		for ( uint8_t b : failures ) {
			if ( b != 0 ) {
				return false;
			}
		}
		SIRCSRGraph<Offset> replacement( rOutput.get_allocator() );
		eResult = SIRCSROperations::resize( replacement.m_RowOffsets, input.nVertices + 1 );
		if ( eResult ) {
			eResult = SIRCSROperations::resize( replacement.m_EdgeDestinations, ( uint32_t )input.rEdges.size() );
		}
		if ( !eResult ) {
			return eResult;
		}
		uint32_t nPrefix = 0;
		for ( uint32_t v = 0; v < input.nVertices; ++v ) {
			replacement.m_RowOffsets[v] = nPrefix;
			for ( uint32_t w = 0; w < input.nWorkers; ++w ) {
				uint32_t& n = counts[size_t( w ) * input.nVertices + v];
				const uint32_t nNext = nPrefix + n;
				n = nPrefix;
				nPrefix = nNext;
			}
		}
		replacement.m_RowOffsets[input.nVertices] = nPrefix;

		struct ScatterTask
		{
			ParallelInput input;
			uint32_t *pCounts;
			uint32_t *pEdges;

			void operator()( uint32_t iBegin, uint32_t iEnd ) const noexcept
			{
				for ( uint32_t w = iBegin; w < iEnd; ++w ) {
					const uint64_t iFirst = uint64_t( input.rEdges.size() ) * w / input.nWorkers,
								   iLast = uint64_t( input.rEdges.size() ) * ( w + 1 ) / input.nWorkers;
					for ( uint64_t j = iFirst; j < iLast; ++j ) {
						const EdgeInput& e = input.rEdges[j];
						pEdges[pCounts[size_t( w ) * input.nVertices + e.iSource]++] = e.iDestination;
					}
				}
			}
		} scatterTask{ input, counts.data(), replacement.m_EdgeDestinations.data() };

		rExecutor( input.nWorkers, scatterTask );
		if ( input.bSortRows ) {
			struct SortTask
			{
				const Offset *pOffsets;
				uint32_t *pEdges;

				void operator()( uint32_t iBegin, uint32_t iEnd ) const noexcept
				{
					for ( uint32_t i = iBegin; i < iEnd; ++i ) {
						if ( pOffsets[i + 1] - pOffsets[i] > 1 ) {
							SIRGraphBuilder::sort_row( pEdges + pOffsets[i], ( uint32_t )( pOffsets[i + 1] - pOffsets[i] ) );
						}
					}
				}
			} sortTask{ replacement.m_RowOffsets.data(), replacement.m_EdgeDestinations.data() };

			rExecutor( input.nVertices, sortTask );
		}
		replacement.m_bSorted = input.bSortRows;
		rOutput.swap( replacement );
		return true;
	}

	// Optional typed parallel edge plane. Weighted duplicate removal needs an
	// explicit reduction policy, so this overload accepts REJECT or KEEP only.
	// Both the graph and the property array are replaced only on success.
	template <typename Weight>
	struct WeightedEdgeInput
	{
		uint32_t iSource;
		uint32_t iDestination;
		Weight value;
	};

	template <typename Weight, typename Offset = uint32_t>
	struct WeightedOutput
	{
		SIRCSRGraph<Offset>& rGraph;
		SIRVector<Weight>& rWeights;
	};

	template <typename Weight, typename Offset>
	bool try_build_weighted( SIRSpan<const WeightedEdgeInput<Weight>> rEdges,
		uint32_t nVertices,
		BuildOptions options,
		WeightedOutput<Weight, Offset> output ) noexcept
	{
		static_assert(
			std::is_trivially_copyable<Weight>::value && std::is_nothrow_copy_constructible<Weight>::value && std::is_nothrow_move_assignable<Weight>::value,
			"Cooked property values must be trivial and nonthrowing" );
		if ( nVertices == UINT32_MAX || rEdges.size() > UINT32_MAX ) {
			return false;
		}
		if ( !valid_options( options ) || options.eDuplicates == DuplicatePolicy::REMOVE || !SIRCSROperations::valid_span( rEdges.data(), rEdges.size() ) ) {
			return false;
		}
		SIRCSRGraph<Offset> replacement( output.rGraph.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_RowOffsets, nVertices + 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRCSROperations::resize( m_Cursors, nVertices );
		if ( !eResult ) {
			return eResult;
		}
		uint64_t nEdges = 0;
		for ( const WeightedEdgeInput<Weight>& rEdge : rEdges ) {
			if ( rEdge.iSource >= nVertices || rEdge.iDestination >= nVertices ) {
				return false;
			}
			const bool bSelf = rEdge.iSource == rEdge.iDestination;
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REJECT ) {
				return false;
			}
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REMOVE ) {
				continue;
			}
			nEdges += options.bUndirected && !bSelf ? 2 : 1;
			if ( nEdges > UINT32_MAX ) {
				return false;
			}
			++replacement.m_RowOffsets[rEdge.iSource + 1];
			if ( options.bUndirected && !bSelf ) {
				++replacement.m_RowOffsets[rEdge.iDestination + 1];
			}
		}
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			replacement.m_RowOffsets[i + 1] += replacement.m_RowOffsets[i];
			m_Cursors[i] = ( uint32_t )replacement.m_RowOffsets[i];
		}
		if constexpr ( std::is_nothrow_default_constructible<Weight>::value && std::is_nothrow_copy_assignable<Weight>::value ) {
			if ( !options.bSortRows && options.eDuplicates == DuplicatePolicy::KEEP ) {
				return scatter_weighted( rEdges, replacement, options, output );
			}
		}
		SIRVector<uint64_t> ordinals( m_Cursors.get_allocator() );
		eResult = SIRCSROperations::resize( ordinals, ( uint32_t )nEdges );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < rEdges.size(); ++i ) {
			const WeightedEdgeInput<Weight>& rEdge = rEdges[i];
			const bool bSelf = rEdge.iSource == rEdge.iDestination;
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REMOVE ) {
				continue;
			}
			ordinals[m_Cursors[rEdge.iSource]++] = ( uint64_t( rEdge.iDestination ) << 32 ) | i;
			if ( options.bUndirected && !bSelf ) {
				ordinals[m_Cursors[rEdge.iDestination]++] = ( uint64_t( rEdge.iSource ) << 32 ) | i;
			}
		}
		return publish_weighted( rEdges, ordinals, replacement, options, output );
	}

private:
	friend class SIRGraphAlgorithms;

	// Internal graph conversion: dense IDs and a validated permutation are
	// supplied by the graph owner. Empty permutation requests transposition.
	template <typename Graph, typename Offset>
	bool try_build_converted( const Graph& rSource, SIRSpan<const uint32_t> rNewIdByOld, SIRCSRGraph<Offset>& rOutput ) noexcept
	{
		const uint32_t nVertices = rSource.vertex_count();
		const uint64_t nEdges = rSource.edge_count();
		if ( nVertices == UINT32_MAX || nEdges > UINT32_MAX ) {
			return false;
		}
		SIRCSRGraph<Offset> replacement( rOutput.get_allocator() );
		bool eResult = SIRCSROperations::resize( replacement.m_RowOffsets, nVertices + 1 );
		if ( eResult ) {
			eResult = SIRCSROperations::resize( m_Cursors, nVertices );
		}
		if ( eResult ) {
			eResult = SIRCSROperations::resize( replacement.m_EdgeDestinations, ( uint32_t )nEdges );
		}
		if ( !eResult ) {
			return eResult;
		}
		const bool bTranspose = rNewIdByOld.empty();
		if constexpr ( std::is_same<Graph, SIRCSRGraph<uint32_t>>::value || std::is_same<Graph, SIRCSRGraph<uint64_t>>::value ) {
			if ( !bTranspose ) {
				for ( uint32_t i = 0; i < nVertices; ++i ) {
					replacement.m_RowOffsets[rNewIdByOld[i] + 1] = ( Offset )rSource.neighbors( i ).size();
				}
			} else {
				for ( uint32_t iNeighbor : rSource.edge_destinations() ) {
					++replacement.m_RowOffsets[iNeighbor + 1];
				}
			}
		} else {
			for ( uint32_t i = 0; i < nVertices; ++i ) {
				SIRGraphNeighborCursor cursor = rSource.begin_neighbors( i );
				uint32_t iNeighbor;
				while ( rSource.next_neighbor( cursor, iNeighbor ) ) {
					const uint32_t iRow = bTranspose ? iNeighbor : rNewIdByOld[i];
					++replacement.m_RowOffsets[iRow + 1];
				}
			}
		}
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			replacement.m_RowOffsets[i + 1] += replacement.m_RowOffsets[i];
			m_Cursors[i] = ( uint32_t )replacement.m_RowOffsets[i];
		}
		for ( uint32_t i = 0; i < nVertices; ++i ) {
			SIRGraphNeighborCursor cursor = rSource.begin_neighbors( i );
			uint32_t iNeighbor;
			while ( rSource.next_neighbor( cursor, iNeighbor ) ) {
				const uint32_t iRow = bTranspose ? iNeighbor : rNewIdByOld[i];
				replacement.m_EdgeDestinations[m_Cursors[iRow]++] = bTranspose ? i : rNewIdByOld[iNeighbor];
			}
		}
		// Source IDs are visited in increasing order, so transposed rows
		// are already sorted; reordered rows still require local sorting.
		if ( !bTranspose ) {
			for ( uint32_t i = 0; i < nVertices; ++i ) {
				const Offset iBegin = replacement.m_RowOffsets[i];
				const Offset iEnd = replacement.m_RowOffsets[i + 1];
				if ( iEnd - iBegin > 1 ) {
					sort_row( replacement.m_EdgeDestinations.data() + iBegin, ( uint32_t )( iEnd - iBegin ) );
				}
			}
		}
		replacement.m_bSorted = true;
		rOutput.swap( replacement );
		return true;
	}

	template <typename Weight, typename Offset>
	bool scatter_weighted( SIRSpan<const WeightedEdgeInput<Weight>> rEdges,
		SIRCSRGraph<Offset>& rGraph,
		BuildOptions options,
		WeightedOutput<Weight, Offset> output ) noexcept
	{
		SIRVector<Weight> weights( output.rWeights.get_allocator() );
		const uint32_t nEdges = ( uint32_t )rGraph.m_RowOffsets.back();
		bool eResult = SIRCSROperations::resize( rGraph.m_EdgeDestinations, nEdges );
		if ( eResult ) {
			eResult = SIRCSROperations::resize( weights, nEdges );
		}
		if ( !eResult ) {
			return eResult;
		}
		for ( const WeightedEdgeInput<Weight>& rEdge : rEdges ) {
			const bool bSelf = rEdge.iSource == rEdge.iDestination;
			if ( bSelf && options.eSelfLoops == SelfLoopPolicy::REMOVE ) {
				continue;
			}
			const uint32_t iForward = m_Cursors[rEdge.iSource]++;
			rGraph.m_EdgeDestinations[iForward] = rEdge.iDestination;
			weights[iForward] = rEdge.value;
			if ( options.bUndirected && !bSelf ) {
				const uint32_t iReverse = m_Cursors[rEdge.iDestination]++;
				rGraph.m_EdgeDestinations[iReverse] = rEdge.iSource;
				weights[iReverse] = rEdge.value;
			}
		}
		rGraph.m_bSorted = false;
		output.rGraph.swap( rGraph );
		output.rWeights.swap( weights );
		return true;
	}

	template <typename T>
	static void sort_row( T *pValues, uint32_t nCount ) noexcept
	{
		if ( nCount > 16 ) {
			std::sort( pValues, pValues + nCount );
			return;
		}
		for ( uint32_t i = 1; i < nCount; ++i ) {
			const T value = pValues[i];
			uint32_t j = i;
			while ( j != 0 && pValues[j - 1] > value ) {
				pValues[j] = pValues[j - 1];
				--j;
			}
			pValues[j] = value;
		}
	}

	static constexpr bool valid_options( BuildOptions options ) noexcept
	{
		return options.eDuplicates <= DuplicatePolicy::KEEP && options.eSelfLoops <= SelfLoopPolicy::KEEP;
	}

	template <typename Weight, typename Offset>
	bool publish_weighted( SIRSpan<const WeightedEdgeInput<Weight>> rEdges,
		SIRVector<uint64_t>& rOrdinals,
		SIRCSRGraph<Offset>& rGraph,
		BuildOptions options,
		WeightedOutput<Weight, Offset> output ) noexcept
	{
		SIRVector<Weight> weights( output.rWeights.get_allocator() );
		bool eResult = rGraph.m_EdgeDestinations.reserve( rOrdinals.size() );
		if ( eResult ) {
			eResult = weights.reserve( rOrdinals.size() );
		}
		if ( !eResult ) {
			return eResult;
		}
		if ( options.eDuplicates == DuplicatePolicy::REJECT && !m_Cursors.empty() ) {
			memset( m_Cursors.data(), 0, size_t( m_Cursors.size() ) * sizeof( uint32_t ) );
		}
		for ( uint32_t i = 0; i < rGraph.vertex_count(); ++i ) {
			const uint32_t iBegin = ( uint32_t )rGraph.m_RowOffsets[i];
			const uint32_t iEnd = ( uint32_t )rGraph.m_RowOffsets[i + 1];
			if ( options.bSortRows && iEnd - iBegin > 1 ) {
				sort_row( rOrdinals.data() + iBegin, iEnd - iBegin );
			}
			for ( uint32_t j = iBegin; j < iEnd; ++j ) {
				const uint64_t nEntry = rOrdinals[j];
				const uint32_t iOrdinal = ( uint32_t )nEntry;
				const uint32_t iDestination = ( uint32_t )( nEntry >> 32 );
				if ( options.eDuplicates == DuplicatePolicy::REJECT ) {
					if ( m_Cursors[iDestination] == i + 1 ) {
						return false;
					}
					m_Cursors[iDestination] = i + 1;
				}
				rGraph.m_EdgeDestinations.emplace_back_reserved( iDestination );
				weights.emplace_back_reserved( rEdges[iOrdinal].value );
			}
		}
		rGraph.m_bSorted = options.bSortRows;
		output.rGraph.swap( rGraph );
		output.rWeights.swap( weights );
		return true;
	}

	template <typename Offset>
	bool finalize_rows( SIRCSRGraph<Offset>& rGraph, BuildOptions options ) noexcept
	{
		if ( !options.bSortRows && options.eDuplicates != DuplicatePolicy::KEEP && !m_Cursors.empty() ) {
			memset( m_Cursors.data(), 0, size_t( m_Cursors.size() ) * sizeof( uint32_t ) );
		}
		uint32_t nWrite = 0;
		uint32_t *pEdges = rGraph.m_EdgeDestinations.data();
		for ( uint32_t iVertex = 0; iVertex < rGraph.vertex_count(); ++iVertex ) {
			const uint32_t iBegin = ( uint32_t )rGraph.m_RowOffsets[iVertex];
			const uint32_t iEnd = ( uint32_t )rGraph.m_RowOffsets[iVertex + 1];
			if ( options.bSortRows && iEnd - iBegin > 1 ) {
				sort_row( pEdges + iBegin, iEnd - iBegin );
			}
			const uint32_t iOutput = nWrite;
			rGraph.m_RowOffsets[iVertex] = nWrite;
			for ( uint32_t iEdge = iBegin; iEdge < iEnd; ++iEdge ) {
				const uint32_t iDestination = pEdges[iEdge];
				bool bDuplicate = false;
				if ( options.eDuplicates != DuplicatePolicy::KEEP ) {
					if ( options.bSortRows ) {
						bDuplicate = nWrite != iOutput && pEdges[nWrite - 1] == iDestination;
					} else {
						bDuplicate = m_Cursors[iDestination] == iVertex + 1;
						m_Cursors[iDestination] = iVertex + 1;
					}
				}
				if ( bDuplicate ) {
					if ( options.eDuplicates == DuplicatePolicy::REJECT ) {
						return false;
					}
					continue;
				}
				pEdges[nWrite++] = iDestination;
			}
		}
		rGraph.m_RowOffsets[rGraph.vertex_count()] = nWrite;
		rGraph.m_bSorted = options.bSortRows;
		return rGraph.m_EdgeDestinations.resize( nWrite );
	}

	SIRVector<uint32_t> m_Cursors;
};

#endif // __SIR_GRAPHBUILDER_H__
