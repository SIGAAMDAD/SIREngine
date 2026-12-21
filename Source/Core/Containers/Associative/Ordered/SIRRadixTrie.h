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

#ifndef __SIR_RADIXTRIE_H__
#define __SIR_RADIXTRIE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <string.h>
#include <optional>
#include <type_traits>
#include <utility>
#include <Core/SIMD/SIRSIMD.h>
#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/Base/SIRBitOps.h>
#include <stdint.h>

// Path-compressed byte-key radix trie. Each edge stores a nonempty byte run;
// lookup traverses branching prefixes, not one allocation per input nibble.
template <typename T>
class SIRRadixTrie
{
public:
	// Compressed labels are immutable slices of the trie-owned byte plane.
	// Splitting a label changes only offsets/lengths, not the underlying bytes.
	struct Edge
	{
		uint32_t iLabel = 0;
		uint32_t nLength = 0;
		uint32_t iChild = UINT32_MAX;
		uint8_t nFirst = 0;
		uint8_t szPrefix[3]{};
	};

	struct Node
	{
	private:
		uint8_t *m_pLookup = nullptr;
		uint8_t m_szFirst[16]{};

	public:
		explicit Node( const SIRContainerAllocator *pAllocator ) noexcept
			: edges( pAllocator )
		{
		}

		~Node( void ) noexcept
		{
			release_lookup();
		}

		Node( const Node& ) = delete;
		Node& operator=( const Node& ) = delete;

		Node( Node&& other ) noexcept
			: m_pLookup( other.m_pLookup ),
			  edges( std::move( other.edges ) ),
			  value( std::move( other.value ) )
		{
			memcpy( m_szFirst, other.m_szFirst, sizeof( m_szFirst ) );
			other.m_pLookup = nullptr;
		}

		Node& operator=( Node&& other ) noexcept
		{
			if ( this != &other ) {
				release_lookup();
				edges = std::move( other.edges );
				value = std::move( other.value );
				m_pLookup = other.m_pLookup;
				memcpy( m_szFirst, other.m_szFirst, sizeof( m_szFirst ) );
				other.m_pLookup = nullptr;
			}
			return *this;
		}

		// Inline labels cover the first sixteen edges. Larger nodes use one
		// direct byte-to-slot table; no additional mid-tier allocation.
		bool try_build_lookup( void ) noexcept
		{
			const uint32_t nCount = edges.size();
			if ( m_pLookup != nullptr || nCount <= sizeof( m_szFirst ) ) {
				return true;
			}
			void *pMemory = nullptr;
			if ( SIRRawStorage::tryAllocate( edges.get_allocator(), LOOKUP_BYTES, alignof( uint8_t ), &pMemory ) != true ) {
				return false;
			}
			uint8_t *pNew = static_cast<uint8_t *>( pMemory );
			memset( pNew, 0, LOOKUP_BYTES );
			for ( uint32_t iEdge = 0; iEdge < nCount; ++iEdge ) {
				pNew[edges.data()[iEdge].nFirst] = static_cast<uint8_t>( iEdge + 1 );
			}
			m_pLookup = pNew;
			return true;
		}

		void record_edge( uint8_t nFirst, uint32_t iIndex ) noexcept
		{
			if ( iIndex < sizeof( m_szFirst ) ) {
				m_szFirst[iIndex] = nFirst;
				return;
			}
			if ( m_pLookup == nullptr ) {
				( void )try_build_lookup();
			} else {
				m_pLookup[nFirst] = static_cast<uint8_t>( iIndex + 1 );
			}
		}

		uint32_t find_edge( uint8_t nFirst ) const noexcept
		{
			if ( m_pLookup != nullptr ) {
				const uint32_t nEncoded = m_pLookup[nFirst];
				if ( nEncoded != 0 ) {
					return nEncoded - 1;
				}
				return edges.size() == LOOKUP_BYTES ? LOOKUP_BYTES - 1 : UINT32_MAX;
			}
			const uint32_t nCount = edges.size();
			if ( nCount == 1 ) {
				return m_szFirst[0] == nFirst ? 0 : UINT32_MAX;
			}
			if ( nCount <= sizeof( m_szFirst ) ) {
				const uint32_t nMask = SIRSIMDInline::matchMask( m_szFirst, sizeof( m_szFirst ), nFirst ) & ( ( 1u << nCount ) - 1u );
				return nMask != 0 ? SIRBitOps::firstBit32( nMask ) : UINT32_MAX;
			}
			for ( uint32_t iEdge = 0; iEdge < nCount; ++iEdge ) {
				if ( edges[iEdge].nFirst == nFirst ) {
					return iEdge;
				}
			}
			return UINT32_MAX;
		}

		SIRVector<Edge> edges;
		std::optional<T> value;

	private:
		static constexpr uint32_t LOOKUP_BYTES = 256;

		void release_lookup( void ) noexcept
		{
			if ( m_pLookup != nullptr ) {
				SIRRawStorage::deallocate( edges.get_allocator(), m_pLookup, LOOKUP_BYTES, alignof( uint8_t ) );
				m_pLookup = nullptr;
			}
		}
	};

	explicit SIRRadixTrie( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_edgePool( pAllocator ),
		  m_nodes( pAllocator ),
		  m_leafValues( pAllocator ),
		  m_labels( pAllocator )
	{
		static_assert( std::is_nothrow_move_constructible<T>::value, "Radix trie nodes require noexcept moves" );
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY && std::is_nothrow_move_constructible<T>::value;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRRadixTrie, CAN_FALLIBLE_COPY>::Type;

	SIRRadixTrie( CopyArgument rOther )
		: SIRRadixTrie( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRRadixTrie( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRRadixTrie( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRRadixTrie& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRRadixTrie *pDestination, const SIRRadixTrie& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRRadixTrie( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRRadixTrie();
		return false;
	}

	bool try_copy_from( const SIRRadixTrie& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Trie cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRRadixTrie replacement( m_pAllocator );
		if ( !replacement.m_labels.try_copy_from( rOther.m_labels ) || !replacement.m_nodes.reserve( rOther.m_nodes.size() ) || !replacement.m_leafValues.reserve( rOther.m_leafValues.size() ) ) {
			return false;
		}
		for ( const Node& rNode : rOther.m_nodes ) {
			if ( !replacement.m_nodes.emplace_back( &replacement.m_edgePool.m_allocator ) ) {
				return false;
			}
			Node& rNew = replacement.m_nodes.back();
			if ( !rNew.edges.try_copy_from( rNode.edges ) || !clone_optional( rNew.value, rNode.value ) ) {
				return false;
			}
			for ( uint32_t i = 0; i < rNew.edges.size(); ++i ) {
				rNew.record_edge( rNew.edges[i].nFirst, i );
			}
		}
		for ( const std::optional<T>& rValue : rOther.m_leafValues ) {
			if ( !replacement.m_leafValues.emplace_back() || !clone_optional( replacement.m_leafValues.back(), rValue ) ) {
				return false;
			}
		}
		replacement.m_nSize = rOther.m_nSize;
		*this = std::move( replacement );
		return true;
	}

	SIRRadixTrie( SIRRadixTrie&& rOther ) noexcept
		: SIRRadixTrie( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRRadixTrie& operator=( SIRRadixTrie&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			m_edgePool.transfer_from( rOther.m_edgePool );
			m_pAllocator = rOther.m_pAllocator;
			m_nodes = std::move( rOther.m_nodes );
			m_leafValues = std::move( rOther.m_leafValues );
			m_labels = std::move( rOther.m_labels );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			// Edge arrays refer to the embedded allocator, not to the old owner.
			for ( Node& rNode : m_nodes ) {
				rNode.edges.rebind_transferred_pool( &rOther.m_edgePool.m_allocator, &m_edgePool.m_allocator );
			}
		}
		return *this;
	}

	~SIRRadixTrie( void ) noexcept = default;

private:
	static bool clone_optional( std::optional<T>& rDestination, const std::optional<T>& rSource ) noexcept
	{
		if ( !rSource ) {
			return true;
		}
		alignas( T ) unsigned char szValue[sizeof( T )];
		T *pValue = reinterpret_cast<T *>( szValue );
		if ( !SIRLifetimeCopyTraits<T>::try_construct( pValue, *rSource ) ) {
			return false;
		}
		rDestination.emplace( std::move( *pValue ) );
		pValue->~T();
		return true;
	}

public:


	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	bool contains( const void *pKey, size_t nBytes ) const noexcept
	{
		return find( pKey, nBytes ) != nullptr;
	}

	uint32_t count( const void *pKey, size_t nBytes ) const noexcept
	{
		return contains( pKey, nBytes ) ? 1u : 0u;
	}

	T get_or( const void *pKey, size_t nBytes, const T& rFallback ) const
	{
		const T *pValue = find( pKey, nBytes );
		return pValue != nullptr ? *pValue : rFallback;
	}

	bool insert_or_assign( const void *pKey, size_t nBytes, const T& rValue )
	{
		T *pValue = find( pKey, nBytes );
		if ( pValue != nullptr ) {
			*pValue = rValue;
			return true;
		}
		return insert( pKey, nBytes, rValue );
	}

	bool insert( const void *pKey, size_t nBytes, const T& value )
	{
		SIR_CONTAINER_REQUIRE( !( pKey == nullptr && nBytes != 0 ), false );
		if ( nBytes > UINT32_MAX ) {
			return false;
		}
		if ( m_nodes.empty() ) {
			bool eResult = m_nodes.emplace_back( &m_edgePool.m_allocator );
			if ( !eResult ) {
				return eResult;
			}
		}
		const uint8_t *pData = static_cast<const uint8_t *>( pKey );
		uint32_t iNode = 0;
		size_t iOffset = 0;
		while ( iOffset < nBytes ) {
			uint32_t iEdge = m_nodes[iNode].find_edge( pData[iOffset] );
			if ( iEdge == UINT32_MAX ) {
				return add_edge( iNode, pData + iOffset, nBytes - iOffset, value );
			}
			const Edge& edge = m_nodes[iNode].edges[iEdge];
			if ( !matches_edge( edge, pData + iOffset, nBytes - iOffset ) ) {
				const size_t nMatch = matching( edge, pData + iOffset, nBytes - iOffset );
				return split_edge( iNode, iEdge, pData + iOffset + nMatch, nBytes - iOffset - nMatch, nMatch, value );
			}
			iOffset += edge.nLength;
			if ( is_leaf( edge.iChild ) && iOffset < nBytes ) {
				return extend_leaf( iNode, iEdge, pData + iOffset, nBytes - iOffset, value );
			}
			iNode = edge.iChild;
		}
		std::optional<T>& rValue = node_value( iNode );
		if ( rValue ) {
			return false;
		}
		rValue.emplace( value );
		++m_nSize;
		return true;
	}

	T *find( const void *pKey, size_t nBytes ) noexcept
	{
		std::optional<T> *pValue = find_value( pKey, nBytes );
		return pValue != nullptr && *pValue ? &**pValue : nullptr;
	}

	const T *find( const void *pKey, size_t nBytes ) const noexcept
	{
		const std::optional<T> *pValue = find_value( pKey, nBytes );
		return pValue != nullptr && *pValue ? &**pValue : nullptr;
	}

	bool erase( const void *pKey, size_t nBytes ) noexcept
	{
		std::optional<T> *pValue = find_value( pKey, nBytes );
		if ( pValue == nullptr || !*pValue ) {
			return false;
		}
		pValue->reset();
		--m_nSize;
		return true;
	}

	void clear( void ) noexcept
	{
		m_nodes.clear();
		m_leafValues.clear();
		m_labels.clear();
		m_nSize = 0;
	}

	// Enumerate reconstructed byte keys in deterministic DFS order.
	// The callback must not mutate the trie while enumeration is active.
	// Returning a non-OK result aborts enumeration without mutating the trie.
	template <typename Visitor>
	bool try_for_each_key( Visitor& rVisitor ) noexcept
	{
		static_assert( std::is_nothrow_invocable_r<bool, Visitor&, uint8_t *, uint32_t, T *>::value,
			"Trie visitor must be nonthrowing" );
		if ( m_nodes.empty() ) {
			return true;
		}

		struct Frame
		{
			uint32_t iNode;
			uint32_t iNextEdge;
			uint32_t nPrefix;
			bool bEmitted;
		};

		SIRVector<Frame> szFrames( m_pAllocator );
		SIRVector<uint8_t> szKey( m_pAllocator );
		bool eResult = szFrames.push_back( Frame{ 0, 0, 0, false } );
		if ( !eResult ) {
			return eResult;
		}

		while ( !szFrames.empty() ) {
			Frame& rFrame = szFrames.back();
			Node& rNode = m_nodes[rFrame.iNode];
			if ( !rFrame.bEmitted ) {
				rFrame.bEmitted = true;
				if ( rNode.value ) {
					eResult = rVisitor( szKey.data(), szKey.size(), &*rNode.value );
					if ( !eResult ) {
						return eResult;
					}
				}
			}

			if ( rFrame.iNextEdge >= rNode.edges.size() ) {
				const uint32_t nRetain = rFrame.nPrefix;
				eResult = szKey.erase_range( nRetain, szKey.size() - nRetain );
				if ( !eResult ) {
					return eResult;
				}
				szFrames.pop_back();
				continue;
			}

			const Edge rEdge = rNode.edges[rFrame.iNextEdge];
			++rFrame.iNextEdge;
			const uint32_t nPrefix = szKey.size();
			eResult = szKey.append_range( m_labels.data() + rEdge.iLabel, rEdge.nLength );
			if ( !eResult ) {
				return eResult;
			}
			if ( is_leaf( rEdge.iChild ) ) {
				std::optional<T>& rValue = node_value( rEdge.iChild );
				if ( rValue ) {
					eResult = rVisitor( szKey.data(), szKey.size(), &*rValue );
					if ( !eResult ) {
						return eResult;
					}
				}
				eResult = szKey.erase_range( nPrefix, szKey.size() - nPrefix );
			} else {
				eResult = szFrames.push_back( Frame{ rEdge.iChild, 0, nPrefix, false } );
			}
			if ( !eResult ) {
				return eResult;
			}
		}
		return true;
	}

private:
	// Terminal-only children need no edge vector or label-search metadata.
	// The high bit distinguishes a packed optional value from an internal node.
	// UINT32_MAX remains reserved as the failed-lookup sentinel.
	static constexpr uint32_t LEAF_TAG = UINT32_C( 0x80000000 );

	static constexpr bool is_leaf( uint32_t iNode ) noexcept
	{
		return ( iNode & LEAF_TAG ) != 0;
	}

	std::optional<T>& node_value( uint32_t iNode ) noexcept
	{
		return is_leaf( iNode ) ? m_leafValues[iNode & ~LEAF_TAG] : m_nodes[iNode].value;
	}

	bool reserve_leaf( void )
	{
		if ( m_leafValues.size() >= LEAF_TAG - 1 ) {
			return false;
		}
		const uint32_t nRequired = m_leafValues.size() + 1;
		if ( nRequired <= m_leafValues.capacity() ) {
			return true;
		}
		uint32_t nGrowth = 0;
		const bool eResult = SIRRawStorage::calculateGrowth( m_leafValues.capacity(), nRequired, &nGrowth );
		if ( !eResult ) {
			return eResult;
		}
		return m_leafValues.reserve( nGrowth < LEAF_TAG ? nGrowth : LEAF_TAG - 1 );
	}

	static Edge make_edge( uint32_t iLabel, uint32_t nLength, uint32_t iChild, const uint8_t *pLabel ) noexcept
	{
		Edge edge{ iLabel, nLength, iChild, pLabel[0] };
		const uint32_t nPrefix = nLength - 1 < sizeof( edge.szPrefix ) ? nLength - 1 : sizeof( edge.szPrefix );
		if ( nPrefix != 0 ) {
			memcpy( edge.szPrefix, pLabel + 1, nPrefix );
		}
		return edge;
	}

	bool matches_edge( const Edge& rEdge, const uint8_t *pData, size_t nBytes ) const noexcept
	{
		if ( nBytes < rEdge.nLength ) {
			return false;
		}
		switch ( rEdge.nLength ) {
		case 1:
			return true;
		case 2:
			return rEdge.szPrefix[0] == pData[1];
		case 3:
			return SIRMemoryOps::equalBytes( rEdge.szPrefix, pData + 1, 2 );
		case 4: {
			uint32_t nEdge;
			uint32_t nKey;
			memcpy( &nEdge, reinterpret_cast<const unsigned char *>( &rEdge ) + offsetof( Edge, nFirst ), sizeof( nEdge ) );
			memcpy( &nKey, pData, sizeof( nKey ) );
			return nEdge == nKey;
		}
		default:
			return SIRMemoryOps::equalBytes( m_labels.data() + rEdge.iLabel + 1, pData + 1, rEdge.nLength - 1 );
		}
	}

	size_t matching( const Edge& rEdge, const uint8_t *pData, size_t nBytes ) const noexcept
	{
		const size_t nLimit = nBytes < rEdge.nLength ? nBytes : rEdge.nLength;
		// The first byte was already compared while selecting this edge.
		if ( nLimit == 0 ) {
			return 0;
		}
		if ( nLimit <= 4 ) {
			size_t i = 1;
			while ( i < nLimit && rEdge.szPrefix[i - 1] == pData[i] ) {
				++i;
			}
			return i;
		}
		return 1 + SIRSIMD::getKernels().matchingBytes( m_labels.data() + rEdge.iLabel + 1, pData + 1, nLimit - 1 );
	}

	bool reserve_nodes( uint32_t nAdditional )
	{
		if ( nAdditional > LEAF_TAG - m_nodes.size() ) {
			return false;
		}
		const uint32_t nRequired = m_nodes.size() + nAdditional;
		if ( nRequired <= m_nodes.capacity() ) {
			return true;
		}
		uint32_t nGrowth = 0;
		bool eResult = SIRRawStorage::calculateGrowth( m_nodes.capacity(), nRequired, &nGrowth );
		if ( !eResult ) {
			return eResult;
		}
		return m_nodes.reserve( nGrowth <= LEAF_TAG ? nGrowth : LEAF_TAG );
	}

	SIR_FORCEINLINE std::optional<T> *find_value( const void *pKey, size_t nBytes ) noexcept
	{
		if ( m_nodes.empty() || ( pKey == nullptr && nBytes != 0 ) ) {
			return nullptr;
		}
		const uint8_t *pData = static_cast<const uint8_t *>( pKey );
		Node *pNodes = m_nodes.data();
		uint32_t iNode = 0;
		size_t iOffset = 0;
		while ( iOffset < nBytes ) {
			const Node& rNode = pNodes[iNode];
			const uint32_t iEdge = rNode.find_edge( pData[iOffset] );
			if ( iEdge == UINT32_MAX ) {
				return nullptr;
			}
			const Edge& rEdge = rNode.edges.data()[iEdge];
			if ( rEdge.nLength != 1 && !matches_edge( rEdge, pData + iOffset, nBytes - iOffset ) ) {
				return nullptr;
			}
			iOffset += rEdge.nLength;
			iNode = rEdge.iChild;
			if ( is_leaf( iNode ) ) {
				return iOffset == nBytes ? m_leafValues.data() + ( iNode & ~LEAF_TAG ) : nullptr;
			}
		}
		return &pNodes[iNode].value;
	}

	SIR_FORCEINLINE const std::optional<T> *find_value( const void *pKey, size_t nBytes ) const noexcept
	{
		if ( m_nodes.empty() || ( pKey == nullptr && nBytes != 0 ) ) {
			return nullptr;
		}
		const uint8_t *pData = static_cast<const uint8_t *>( pKey );
		const Node *pNodes = m_nodes.data();
		uint32_t iNode = 0;
		size_t iOffset = 0;
		while ( iOffset < nBytes ) {
			const Node& rNode = pNodes[iNode];
			const uint32_t iEdge = rNode.find_edge( pData[iOffset] );
			if ( iEdge == UINT32_MAX ) {
				return nullptr;
			}
			const Edge& rEdge = rNode.edges.data()[iEdge];
			if ( rEdge.nLength != 1 && !matches_edge( rEdge, pData + iOffset, nBytes - iOffset ) ) {
				return nullptr;
			}
			iOffset += rEdge.nLength;
			iNode = rEdge.iChild;
			if ( is_leaf( iNode ) ) {
				return iOffset == nBytes ? m_leafValues.data() + ( iNode & ~LEAF_TAG ) : nullptr;
			}
		}
		return &pNodes[iNode].value;
	}

	bool add_edge( uint32_t iParent, const uint8_t *pData, size_t nBytes, const T& value )
	{
		if ( nBytes > UINT32_MAX - m_labels.size() ) {
			return false;
		}
		Node& rParent = m_nodes[iParent];
		if ( rParent.edges.size() == rParent.edges.capacity() ) {
			const uint32_t nOld = rParent.edges.capacity();
			const uint32_t nRequired = nOld == 0 ? 1u : nOld * 2u;
			const bool eReserve = rParent.edges.reserve( nRequired );
			if ( !eReserve ) {
				return eReserve;
			}
		}
		std::optional<T> leaf( std::in_place, value );
		bool eResult = reserve_leaf();
		if ( !eResult ) {
			return eResult;
		}
		const Edge edge = make_edge( m_labels.size(), static_cast<uint32_t>( nBytes ), LEAF_TAG | m_leafValues.size(), pData );
		eResult = m_labels.append_range( pData, edge.nLength );
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_leafValues.emplace_back( std::move( leaf ) );
		SIR_ASSERT( ( eResult ) && "SIRRadixTrie::add_edge: eResult" );
		Node& rNewParent = m_nodes[iParent];
		eResult = rNewParent.edges.push_back( edge );
		SIR_ASSERT( ( eResult ) && "SIRRadixTrie::add_edge: eResult" );
		( void )eResult;
		rNewParent.record_edge( edge.nFirst, rNewParent.edges.size() - 1 );
		++m_nSize;
		return true;
	}

	bool extend_leaf( uint32_t iParent, uint32_t iEdge, const uint8_t *pRemaining, size_t nRemaining, const T& rValue )
	{
		if ( nRemaining > UINT32_MAX - m_labels.size() ) {
			return false;
		}
		const uint32_t iOldLeaf = m_nodes[iParent].edges[iEdge].iChild;
		const uint32_t iMiddle = m_nodes.size();
		std::optional<T> newValue( std::in_place, rValue );
		Node middle( &m_edgePool.m_allocator );
		bool eResult = reserve_nodes( 1 );
		if ( !eResult ) {
			return eResult;
		}
		eResult = middle.edges.reserve( 1 );
		if ( !eResult ) {
			return eResult;
		}
		const Edge edge = make_edge( m_labels.size(), static_cast<uint32_t>( nRemaining ), iOldLeaf, pRemaining );
		eResult = m_labels.append_range( pRemaining, edge.nLength );
		if ( !eResult ) {
			return eResult;
		}
		eResult = middle.edges.push_back( edge );
		SIR_ASSERT( ( eResult ) && "SIRRadixTrie::extend_leaf: eResult" );
		middle.record_edge( edge.nFirst, 0 );
		std::optional<T>& rOldValue = node_value( iOldLeaf );
		if ( rOldValue ) {
			middle.value.emplace( std::move( *rOldValue ) );
		}
		rOldValue.reset();
		rOldValue.emplace( std::move( *newValue ) );
		eResult = m_nodes.emplace_back( std::move( middle ) );
		SIR_ASSERT( ( eResult ) && "SIRRadixTrie::extend_leaf: eResult" );
		( void )eResult;
		m_nodes[iParent].edges[iEdge].iChild = iMiddle;
		++m_nSize;
		return true;
	}

	bool split_edge( uint32_t iParent, uint32_t iEdge, const uint8_t *pRemaining, size_t nRemaining, size_t nMatch, const T& value )
	{
		if ( nRemaining > UINT32_MAX - m_labels.size() ) {
			return false;
		}
		const Edge original = m_nodes[iParent].edges[iEdge];
		const uint32_t iMiddle = m_nodes.size();
		Node middle( &m_edgePool.m_allocator );
		std::optional<T> leaf;
		if ( nRemaining == 0 ) {
			middle.value.emplace( value );
		} else {
			leaf.emplace( value );
		}
		bool eResult = reserve_nodes( 1 );
		if ( !eResult ) {
			return eResult;
		}
		if ( nRemaining != 0 ) {
			eResult = reserve_leaf();
			if ( !eResult ) {
				return eResult;
			}
		}
		eResult = middle.edges.reserve( nRemaining == 0 ? 1u : 2u );
		if ( !eResult ) {
			return eResult;
		}
		const uint32_t iSuffix = original.iLabel + static_cast<uint32_t>( nMatch );
		const Edge oldSuffix = make_edge( iSuffix, original.nLength - static_cast<uint32_t>( nMatch ), original.iChild, m_labels.data() + iSuffix );
		eResult = middle.edges.push_back( oldSuffix );
		SIR_ASSERT( ( eResult ) && "SIRRadixTrie::split_edge: eResult" );
		middle.record_edge( oldSuffix.nFirst, 0 );
		if ( nRemaining != 0 ) {
			const Edge newSuffix = make_edge( m_labels.size(), static_cast<uint32_t>( nRemaining ), LEAF_TAG | m_leafValues.size(), pRemaining );
			eResult = m_labels.append_range( pRemaining, newSuffix.nLength );
			if ( !eResult ) {
				return eResult;
			}
			eResult = middle.edges.push_back( newSuffix );
			SIR_ASSERT( ( eResult ) && "SIRRadixTrie::split_edge: eResult" );
			middle.record_edge( newSuffix.nFirst, 1 );
		}
		eResult = m_nodes.emplace_back( std::move( middle ) );
		SIR_ASSERT( ( eResult ) && "SIRRadixTrie::split_edge: eResult" );
		if ( nRemaining != 0 ) {
			eResult = m_leafValues.emplace_back( std::move( leaf ) );
			SIR_ASSERT( ( eResult ) && "SIRRadixTrie::split_edge: eResult" );
		}
		( void )eResult;
		Edge& rParentEdge = m_nodes[iParent].edges[iEdge];
		rParentEdge.nLength = static_cast<uint32_t>( nMatch );
		rParentEdge.iChild = iMiddle;
		++m_nSize;
		return true;
	}

	// Recycle the common one- and two-edge allocations across trie nodes.
	// This retains node/edge move semantics without enlarging every node.
	class EdgePool
	{
		template <uint32_t CAPACITY>
		struct Bucket
		{
			struct Slot
			{
				Slot *pNext;
				alignas( Edge ) unsigned char szData[CAPACITY * sizeof( Edge )];
			};

			struct Block
			{
				Block *pNext;
				Slot szSlots[64];
			};

			const SIRContainerAllocator *pUpstream;
			Block *pFirst = nullptr;
			Slot *pFree = nullptr;

			explicit Bucket( const SIRContainerAllocator *pAllocator ) noexcept
				: pUpstream( pAllocator )
			{
			}

			Bucket( const Bucket& ) = delete;
			Bucket& operator=( const Bucket& ) = delete;
			Bucket( Bucket&& ) = delete;
			Bucket& operator=( Bucket&& ) = delete;

			~Bucket( void ) noexcept
			{
				clear();
			}

			void transfer_from( Bucket& rOther ) noexcept
			{
				clear();
				pUpstream = rOther.pUpstream;
				pFirst = std::exchange( rOther.pFirst, nullptr );
				pFree = std::exchange( rOther.pFree, nullptr );
			}

			void clear( void ) noexcept
			{
				while ( pFirst != nullptr ) {
					Block *pNext = pFirst->pNext;
					SIRRawStorage::deallocate( pUpstream, pFirst, sizeof( Block ), alignof( Block ) );
					pFirst = pNext;
				}
				pFree = nullptr;
			}

			void *acquire( void ) noexcept
			{
				if ( pFree == nullptr ) {
					void *pMemory = nullptr;
					const bool eResult = SIRRawStorage::tryAllocate( pUpstream, sizeof( Block ), alignof( Block ), &pMemory );
					if ( !eResult ) {
						return nullptr;
					}
					Block *pBlock = static_cast<Block *>( pMemory );
					pBlock->pNext = pFirst;
					pFirst = pBlock;
					for ( uint32_t iSlot = 0; iSlot < 64; ++iSlot ) {
						pBlock->szSlots[iSlot].pNext = pFree;
						pFree = &pBlock->szSlots[iSlot];
					}
				}
				Slot *pSlot = pFree;
				pFree = pSlot->pNext;
				return pSlot->szData;
			}

			void release( void *pMemory ) noexcept
			{
				Slot *pSlot = reinterpret_cast<Slot *>( static_cast<unsigned char *>( pMemory ) - offsetof( Slot, szData ) );
				pSlot->pNext = pFree;
				pFree = pSlot;
			}
		};

		const SIRContainerAllocator *m_pUpstream;
		Bucket<1> m_One;
		Bucket<2> m_Two;
		Bucket<4> m_Four;
		Bucket<8> m_Eight;
		Bucket<16> m_Sixteen;

		static void *allocate( void *pContext, size_t nBytes, size_t nAlignment ) noexcept
		{
			EdgePool *pPool = static_cast<EdgePool *>( pContext );
			if ( nAlignment <= alignof( Edge ) ) {
				if ( nBytes == sizeof( Edge ) ) {
					return pPool->m_One.acquire();
				}
				if ( nBytes == 2 * sizeof( Edge ) ) {
					return pPool->m_Two.acquire();
				}
				if ( nBytes == 4 * sizeof( Edge ) ) {
					return pPool->m_Four.acquire();
				}
				if ( nBytes == 8 * sizeof( Edge ) ) {
					return pPool->m_Eight.acquire();
				}
				if ( nBytes == 16 * sizeof( Edge ) ) {
					return pPool->m_Sixteen.acquire();
				}
			}
			return pPool->m_pUpstream->pfnAllocate( pPool->m_pUpstream->pContext, nBytes, nAlignment );
		}

		static void deallocate( void *pContext, void *pMemory, size_t nBytes, size_t nAlignment ) noexcept
		{
			EdgePool *pPool = static_cast<EdgePool *>( pContext );
			if ( pMemory == nullptr ) {
				return;
			}
			if ( nAlignment <= alignof( Edge ) ) {
				if ( nBytes == sizeof( Edge ) ) {
					pPool->m_One.release( pMemory );
					return;
				}
				if ( nBytes == 2 * sizeof( Edge ) ) {
					pPool->m_Two.release( pMemory );
					return;
				}
				if ( nBytes == 4 * sizeof( Edge ) ) {
					pPool->m_Four.release( pMemory );
					return;
				}
				if ( nBytes == 8 * sizeof( Edge ) ) {
					pPool->m_Eight.release( pMemory );
					return;
				}
				if ( nBytes == 16 * sizeof( Edge ) ) {
					pPool->m_Sixteen.release( pMemory );
					return;
				}
			}
			pPool->m_pUpstream->pfnDeallocate( pPool->m_pUpstream->pContext, pMemory, nBytes, nAlignment );
		}

	public:
		SIRContainerAllocator m_allocator;

		EdgePool( const EdgePool& ) = delete;
		EdgePool& operator=( const EdgePool& ) = delete;
		EdgePool( EdgePool&& ) = delete;
		EdgePool& operator=( EdgePool&& ) = delete;
		~EdgePool( void ) noexcept = default;

		void transfer_from( EdgePool& rOther ) noexcept
		{
			m_One.transfer_from( rOther.m_One );
			m_Two.transfer_from( rOther.m_Two );
			m_Four.transfer_from( rOther.m_Four );
			m_Eight.transfer_from( rOther.m_Eight );
			m_Sixteen.transfer_from( rOther.m_Sixteen );
			m_pUpstream = rOther.m_pUpstream;
			m_allocator = rOther.m_allocator;
			m_allocator.pContext = this;
		}

		explicit EdgePool( const SIRContainerAllocator *pAllocator ) noexcept
			: m_pUpstream( pAllocator ),
			  m_One( pAllocator ),
			  m_Two( pAllocator ),
			  m_Four( pAllocator ),
			  m_Eight( pAllocator ),
			  m_Sixteen( pAllocator ),
			  m_allocator{ this, allocate, deallocate, pAllocator->nDomainId, pAllocator->nOwnerTag }
		{
		}
	};

	const SIRContainerAllocator *m_pAllocator;
	EdgePool m_edgePool;
	SIRVector<Node> m_nodes;
	SIRVector<std::optional<T>> m_leafValues;
	SIRVector<uint8_t> m_labels;
	uint32_t m_nSize = 0;
};
#endif // __SIR_RADIXTRIE_H__
