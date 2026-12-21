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

#ifndef __SIR_PAGETABLETREESTORAGE_H__
#define __SIR_PAGETABLETREESTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>


#include <Core/Containers/PageTables/SIRPageTableOps.h>
#include <Core/Containers/PageTables/SIRPageTablePrefixOps.h>
#include <Core/Containers/Detail/SIRContainerCount.h>

// Fixed-depth index tree. Each child plane has a reserved immutable node zero.
// All memory is reserved up front; preparing a prefix activates reserved nodes.
template <typename Key,
	typename Page,
	uint32_t Bits,
	uint32_t Depth,
	typename DirectoryType = uint32_t,
	bool CompactDirectory = ( Depth >= 4 ),
	uint32_t CountShards = 1>
class SIRPageTableTreeStorage
{
public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	static_assert( Depth >= 2 && Bits >= 1 && Bits <= 12 && ( Depth - 1 ) * Bits < 64, "Unsupported tree geometry" );
	static_assert( SIRPageTableOps::is_page_integer<Key>() && SIRPageTableOps::is_page_integer<Page>(), "Unsigned IDs required" );
	static_assert( SIRPageTableOps::is_page_integer<DirectoryType>() && sizeof( DirectoryType ) <= 4, "Directory IDs must be unsigned and at most 32 bits" );
	static constexpr uint32_t FANOUT = 1u << Bits;
	static constexpr uint32_t MASK = FANOUT - 1;
	static constexpr Page INVALID_PAGE = Page( -1 );

	explicit SIRPageTableTreeStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator ),
		  m_directory( pAllocator ),
		  m_pages( pAllocator ),
		  m_prefixKeys( pAllocator ),
		  m_compact( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPageTableTreeStorage, CAN_FALLIBLE_COPY>::Type;

	SIRPageTableTreeStorage( CopyArgument rOther )
		: SIRPageTableTreeStorage( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPageTableTreeStorage( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPageTableTreeStorage( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPageTableTreeStorage& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPageTableTreeStorage *pDestination, const SIRPageTableTreeStorage& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPageTableTreeStorage( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPageTableTreeStorage();
		return false;
	}

	bool try_copy_from( const SIRPageTableTreeStorage& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPageTableTreeStorage replacement( m_pAllocator );
		if ( !replacement.m_directory.try_copy_from( rOther.m_directory ) ) {
			return false;
		}
		if ( !replacement.m_pages.try_copy_from( rOther.m_pages ) ) {
			return false;
		}
		if ( !replacement.m_prefixKeys.try_copy_from( rOther.m_prefixKeys ) ) {
			return false;
		}
		replacement.m_nCacheMask = rOther.m_nCacheMask;
		replacement.m_nOverflowBit = rOther.m_nOverflowBit;
		replacement.m_nRoots = rOther.m_nRoots;
		replacement.m_nSize = rOther.m_nSize;
		memcpy( replacement.m_offsets, rOther.m_offsets, sizeof( m_offsets ) );
		memcpy( replacement.m_capacities, rOther.m_capacities, sizeof( m_capacities ) );
		memcpy( replacement.m_used, rOther.m_used, sizeof( m_used ) );
		if constexpr ( CompactDirectory ) {
			if ( !replacement.m_compact.heads.try_copy_from( rOther.m_compact.heads ) || !replacement.m_compact.edges.try_copy_from( rOther.m_compact.edges ) || !replacement.m_compact.denseNodes.try_copy_from( rOther.m_compact.denseNodes ) ) {
				return false;
			}
			memcpy( replacement.m_compact.edgeOffsets, rOther.m_compact.edgeOffsets, sizeof( m_compact.edgeOffsets ) );
			memcpy( replacement.m_compact.denseOffsets, rOther.m_compact.denseOffsets, sizeof( m_compact.denseOffsets ) );
			memcpy( replacement.m_compact.denseUsed, rOther.m_compact.denseUsed, sizeof( m_compact.denseUsed ) );
		}
		*this = std::move( replacement );
		return true;
	}
	SIRPageTableTreeStorage( SIRPageTableTreeStorage&& rOther ) noexcept
		: SIRPageTableTreeStorage( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRPageTableTreeStorage& operator=( SIRPageTableTreeStorage&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_directory = std::move( rOther.m_directory );
			m_pages = std::move( rOther.m_pages );
			m_prefixKeys = std::move( rOther.m_prefixKeys );
			m_nCacheMask = std::exchange( rOther.m_nCacheMask, 0u );
			m_nOverflowBit = std::exchange( rOther.m_nOverflowBit, 0u );
			m_nRoots = std::exchange( rOther.m_nRoots, 0u );
			m_pAllocator = rOther.m_pAllocator;
			memcpy( m_offsets, rOther.m_offsets, sizeof( m_offsets ) );
			memset( rOther.m_offsets, 0, sizeof( rOther.m_offsets ) );
			memcpy( m_capacities, rOther.m_capacities, sizeof( m_capacities ) );
			memset( rOther.m_capacities, 0, sizeof( rOther.m_capacities ) );
			memcpy( m_used, rOther.m_used, sizeof( m_used ) );
			memset( rOther.m_used, 0, sizeof( rOther.m_used ) );
			m_nSize = rOther.m_nSize;
			rOther.m_nSize.clear();
			if constexpr ( CompactDirectory ) {
				m_compact = std::move( rOther.m_compact );
				memset( rOther.m_compact.edgeOffsets, 0, sizeof( rOther.m_compact.edgeOffsets ) );
				memset( rOther.m_compact.denseOffsets, 0, sizeof( rOther.m_compact.denseOffsets ) );
				memset( rOther.m_compact.denseUsed, 0, sizeof( rOther.m_compact.denseUsed ) );
			}
		}
		return *this;
	}

	~SIRPageTableTreeStorage( void ) noexcept = default;


	bool initialize( uint32_t nRoots, const SIRSpan<const uint32_t>& rCapacities ) noexcept
	{
		if ( m_nRoots || !nRoots || rCapacities.size() != Depth - 1 ) {
			return false;
		}
		if ( !rCapacities.data() ) {
			return false;
		}
		uint64_t nDirectory = nRoots;
		uint64_t nHeads = 0, nEdges = 0, nDense = 0;
		for ( uint32_t i = 1; i < Depth - 1; ++i ) {
			if constexpr ( CompactDirectory ) {
				if ( rCapacities[i] >= DENSE_TAG ) {
					return false;
				}
				m_offsets[i] = uint32_t( nHeads );
				m_compact.edgeOffsets[i] = uint32_t( nEdges );
				m_compact.denseOffsets[i] = uint32_t( nDense );
				nHeads += uint64_t( rCapacities[i - 1] ) + 1;
				nEdges += uint64_t( rCapacities[i] ) + 1;
				nDense += uint64_t( rCapacities[i] / PROMOTE_AT ) * FANOUT;
				if ( nHeads > UINT32_MAX || nEdges > UINT32_MAX || nDense > UINT32_MAX ) {
					return false;
				}
			} else {
				m_offsets[i] = uint32_t( nDirectory );
				nDirectory += ( uint64_t( rCapacities[i - 1] ) + 1 ) * FANOUT;
				if ( nDirectory > UINT32_MAX ) {
					return false;
				}
			}
		}
		const uint64_t nPages = ( uint64_t( rCapacities[Depth - 2] ) + 1 ) * FANOUT;
		if ( nPages > UINT32_MAX ) {
			return false;
		}
		SIRPageTableOps::ExactVector<DirectoryType> directory( m_pAllocator );
		SIRPageTableOps::ExactVector<Page> pages( m_pAllocator );
		SIRPageTableOps::ExactVector<uint64_t> prefixKeys( m_pAllocator );
		SIRPageTableOps::ExactVector<uint32_t> heads( m_pAllocator );
		SIRPageTableOps::ExactVector<Edge> edges( m_pAllocator );
		SIRPageTableOps::ExactVector<DirectoryType> denseNodes( m_pAllocator );
		for ( uint32_t i = 0; i < Depth - 1; ++i ) {
			if ( uint64_t( rCapacities[i] ) > uint64_t( DirectoryType( -1 ) ) ) {
				return false;
			}
		}
		bool eResult = directory.resize( uint32_t( nDirectory ) );
		if ( !eResult ) {
			return eResult;
		}
		if constexpr ( CompactDirectory ) {
			eResult = heads.resize( uint32_t( nHeads ) );
			if ( !eResult ) {
				return eResult;
			}
			eResult = edges.resize( uint32_t( nEdges ) );
			if ( !eResult ) {
				return eResult;
			}
			eResult = denseNodes.resize( uint32_t( nDense ) );
			if ( !eResult ) {
				return eResult;
			}
		}
		eResult = SIRPageTableOps::initialize_sentinel( pages, uint32_t( nPages ) );
		if ( !eResult ) {
			return eResult;
		}
		if constexpr ( Depth >= 4 ) {
			const uint64_t nWanted = uint64_t( rCapacities[Depth - 2] ) * 8;
			if ( nWanted > ( 1u << 29 ) ) {
				return false;
			}
			uint32_t nCache = 4;
			while ( nCache < nWanted ) {
				nCache <<= 1;
			}
			eResult = prefixKeys.resize( nCache );
			if ( !eResult ) {
				return eResult;
			}
			m_nCacheMask = nCache / 2 - 1;
			m_nOverflowBit = ( m_nCacheMask + 1 ) >> 1;
		}
		m_prefixKeys = std::move( prefixKeys );
		if constexpr ( CompactDirectory ) {
			m_compact.heads = std::move( heads );
			m_compact.edges = std::move( edges );
			m_compact.denseNodes = std::move( denseNodes );
		}
		m_directory = std::move( directory );
		m_pages = std::move( pages );
		for ( uint32_t i = 0; i < Depth - 1; ++i ) {
			m_capacities[i] = rCapacities[i];
		}
		m_nRoots = nRoots;
		return true;
	}

	SIR_FORCEINLINE constexpr bool valid( Key iKey ) const noexcept
	{
		return ( uint64_t( iKey ) >> ( ( Depth - 1 ) * Bits ) ) < m_nRoots;
	}

	SIR_FORCEINLINE uint32_t leaf_id( Key iKey ) const noexcept
	{
		const uint64_t nKey = iKey;
		if constexpr ( Depth >= 4 ) {
			return find_prefix( nKey >> Bits );
		}
		return tree_leaf_id( nKey );
	}

	SIR_FORCEINLINE uint32_t tree_leaf_id( uint64_t nKey ) const noexcept
	{
		const DirectoryType *pDirectory = m_directory.data();
		uint32_t iNode = pDirectory[nKey >> ( ( Depth - 1 ) * Bits )];
		for ( uint32_t i = 1; i < Depth - 1; ++i ) {
			const uint32_t iSlot = uint32_t( nKey >> ( ( Depth - 1 - i ) * Bits ) ) & MASK;
			if constexpr ( CompactDirectory ) {
				if ( !iNode ) {
					return 0;
				}
				iNode = compact_child( i, iNode, iSlot );
			} else {
				iNode = pDirectory[m_offsets[i] + ( iNode << Bits ) + iSlot];
			}
		}
		return iNode;
	}

	SIR_FORCEINLINE Page resolve( Key iKey ) const noexcept
	{
		if ( !valid( iKey ) ) {
			return INVALID_PAGE;
		}
		return resolve_unchecked( iKey );
	}

	SIR_FORCEINLINE Page resolve_unchecked( Key iKey ) const noexcept
	{
		return m_pages.data()[( leaf_id( iKey ) << Bits ) + ( uint32_t( iKey ) & MASK )];
	}

	SIRSpan<const Page> leaf( Key iKey ) const noexcept
	{
		if ( !valid( iKey ) ) {
			return {};
		}
		return SIRSpan<const Page>( m_pages.data() + ( leaf_id( iKey ) << Bits ), FANOUT );
	}

	bool try_prepare( Key iKey ) noexcept
	{
		if ( !valid( iKey ) ) {
			return false;
		}
		if constexpr ( Depth >= 4 ) {
			if ( leaf_id( iKey ) ) {
				return true;
			}
		}
		if constexpr ( CompactDirectory ) {
			return prepare_compact( iKey );
		}
		DirectoryType *pDirectory = m_directory.data();
		const uint64_t nKey = iKey;
		DirectoryType *pSlot = pDirectory + ( nKey >> ( ( Depth - 1 ) * Bits ) );
		for ( uint32_t i = 0; i < Depth - 1; ++i ) {
			if ( !*pSlot ) {
				// Once a missing node is reached all lower nodes are missing.
				for ( uint32_t j = i; j < Depth - 1; ++j ) {
					if ( m_used[j] == m_capacities[j] ) {
						return false;
					}
				}
				for ( uint32_t j = i; j < Depth - 1; ++j ) {
					*pSlot = DirectoryType( ++m_used[j] );
					if ( j + 1 < Depth - 1 ) {
						pSlot = pDirectory + m_offsets[j + 1] + ( uint32_t( *pSlot ) << Bits ) + ( uint32_t( nKey >> ( ( Depth - 2 - j ) * Bits ) ) & MASK );
					}
				}
				cache_prefix( iKey, *pSlot );
				return true;
			}
			if ( i + 1 < Depth - 1 ) {
				pSlot = pDirectory + m_offsets[i + 1] + ( uint32_t( *pSlot ) << Bits ) + ( uint32_t( nKey >> ( ( Depth - 2 - i ) * Bits ) ) & MASK );
			}
		}
		cache_prefix( iKey, *pSlot );
		return true;
	}

	SIR_FORCEINLINE bool try_map_prepared( Key iKey, Page iPage ) noexcept
	{
		if ( iPage == INVALID_PAGE || !valid( iKey ) ) {
			return false;
		}
		const uint32_t iLeaf = leaf_id( iKey );
		if ( !iLeaf ) {
			return false;
		}
		SIRPageTableOps::replace( m_pages.data()[( iLeaf << Bits ) + ( uint32_t( iKey ) & MASK )], iPage, INVALID_PAGE, m_nSize.at( iLeaf ) );
		return true;
	}

	SIR_FORCEINLINE bool try_map( Key iKey, Page iPage ) noexcept
	{
		if ( iPage == INVALID_PAGE || !valid( iKey ) ) {
			return false;
		}
		if ( try_map_prepared( iKey, iPage ) ) {
			return true;
		}
		const bool ePrepare = try_prepare( iKey );
		return ePrepare ? try_map_prepared( iKey, iPage ) : ePrepare;
	}

	SIR_FORCEINLINE bool unmap( Key iKey ) noexcept
	{
		if ( !valid( iKey ) ) {
			return false;
		}
		const uint32_t iLeaf = leaf_id( iKey );
		return iLeaf &&
			   SIRPageTableOps::replace( m_pages.data()[( iLeaf << Bits ) + ( uint32_t( iKey ) & MASK )], INVALID_PAGE, INVALID_PAGE, m_nSize.at( iLeaf ) );
	}

	// Write a contiguous range within one already prepared leaf. Sentinel
	// entries remove mappings; count changes are accumulated in registers.
	bool try_map_leaf_range( Key iKey, const SIRSpan<const Page>& rValues ) noexcept
	{
		const uint32_t iSlot = uint32_t( iKey ) & MASK;
		const bool eCheck =
			SIRPageTableOps::validate_leaf_range( valid( iKey ), FANOUT - iSlot, rValues, SIRSpan<const Page>( m_pages.data(), m_pages.size() ) );
		if ( !eCheck || rValues.empty() ) {
			return eCheck;
		}
		const uint32_t iLeaf = leaf_id( iKey );
		if ( !iLeaf ) {
			return false;
		}
		Page *pSlots = m_pages.data() + ( iLeaf << Bits ) + iSlot;
		const Page *pValues = rValues.data();
		m_nSize.at( iLeaf ) = SIRAlgorithms::replaceSentinelRange( pSlots, pValues, rValues.size(), INVALID_PAGE, m_nSize.at( iLeaf ) );
		return true;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize.size();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		uint64_t nBytes = uint64_t( m_directory.capacity() ) * sizeof( DirectoryType ) + uint64_t( m_pages.capacity() ) * sizeof( Page ) +
						  uint64_t( m_prefixKeys.capacity() ) * sizeof( uint64_t );
		if constexpr ( CompactDirectory ) {
			nBytes += uint64_t( m_compact.heads.capacity() ) * sizeof( uint32_t ) + uint64_t( m_compact.edges.capacity() ) * sizeof( Edge ) +
					  uint64_t( m_compact.denseNodes.capacity() ) * sizeof( DirectoryType );
		}
		return SIRPageTableOps::footprint( nBytes, uint64_t( m_nSize.size() ) * sizeof( Page ) );
	}

	void clear( void ) noexcept
	{
		if ( !m_nRoots ) {
			return;
		}
		if ( m_directory.size() ) {
			memset( m_directory.data(), 0, size_t( m_directory.size() ) * sizeof( DirectoryType ) );
		}
		SIRPageTableOps::clear_sentinel( m_pages, m_pages.size() );
		if constexpr ( Depth >= 4 ) {
			if ( m_prefixKeys.size() ) {
				memset( m_prefixKeys.data(), 0, size_t( m_prefixKeys.size() ) * sizeof( uint64_t ) );
			}
		}
		if constexpr ( CompactDirectory ) {
			if ( m_compact.heads.size() ) {
				memset( m_compact.heads.data(), 0, size_t( m_compact.heads.size() ) * sizeof( uint32_t ) );
			}
			// Dense nodes are zeroed on promotion; unlinked edge records need no clearing.
			memset( m_compact.denseUsed, 0, sizeof( m_compact.denseUsed ) );
		}
		memset( m_used, 0, sizeof( m_used ) );
		m_nSize.clear();
	}

private:
	static constexpr uint32_t DENSE_TAG = UINT32_C( 1 ) << 31;
	static constexpr uint32_t PROMOTE_AT = FANOUT < 8 ? FANOUT : 8;

	struct Edge
	{
		uint32_t iNext;
		uint16_t iSlot;
	};

	// Each child ID is itself the index of its incoming edge. Promotion is
	// bounded by the number of children reserved at the corresponding level.
	SIR_FORCEINLINE uint32_t compact_child( uint32_t iLevel, uint32_t iParent, uint32_t iSlot ) const noexcept
	{
		const uint32_t iHead = m_compact.heads.data()[m_offsets[iLevel] + iParent];
		if ( iHead & DENSE_TAG ) {
			return m_compact.denseNodes.data()[m_compact.denseOffsets[iLevel] + ( ( iHead & ~DENSE_TAG ) - 1 ) * FANOUT + iSlot];
		}
		const Edge *pEdges = m_compact.edges.data() + m_compact.edgeOffsets[iLevel];
		for ( uint32_t iChild = iHead; iChild; iChild = pEdges[iChild].iNext ) {
			if ( pEdges[iChild].iSlot == iSlot ) {
				return iChild;
			}
		}
		return 0;
	}

	void add_compact_child( uint32_t iLevel, uint32_t iParent, uint32_t iSlot, uint32_t iChild ) noexcept
	{
		uint32_t& rHead = m_compact.heads.data()[m_offsets[iLevel] + iParent];
		if ( rHead & DENSE_TAG ) {
			m_compact.denseNodes.data()[m_compact.denseOffsets[iLevel] + ( ( rHead & ~DENSE_TAG ) - 1 ) * FANOUT + iSlot] = DirectoryType( iChild );
			return;
		}
		Edge *pEdges = m_compact.edges.data() + m_compact.edgeOffsets[iLevel];
		pEdges[iChild] = { rHead, uint16_t( iSlot ) };
		rHead = iChild;
		uint32_t nChildren = 0;
		for ( uint32_t i = rHead; i; i = pEdges[i].iNext ) {
			++nChildren;
		}
		if ( nChildren != PROMOTE_AT ) {
			return;
		}
		const uint32_t iDense = m_compact.denseUsed[iLevel]++;
		DirectoryType *pDense = m_compact.denseNodes.data() + m_compact.denseOffsets[iLevel] + iDense * FANOUT;
		memset( pDense, 0, sizeof( DirectoryType ) * FANOUT );
		for ( uint32_t i = rHead; i; i = pEdges[i].iNext ) {
			pDense[pEdges[i].iSlot] = DirectoryType( i );
		}
		rHead = DENSE_TAG | ( iDense + 1 );
	}

	SIR_NOINLINE bool prepare_compact( Key iKey ) noexcept
	{
		const uint64_t nKey = iKey;
		DirectoryType& rRoot = m_directory.data()[nKey >> ( ( Depth - 1 ) * Bits )];
		uint32_t iNode = rRoot;
		uint32_t iLevel = 0;
		for ( ; iNode && iLevel + 1 < Depth - 1; ) {
			const uint32_t iNext = iLevel + 1;
			const uint32_t iSlot = uint32_t( nKey >> ( ( Depth - 1 - iNext ) * Bits ) ) & MASK;
			const uint32_t iChild = compact_child( iNext, iNode, iSlot );
			if ( !iChild ) {
				break;
			}
			iNode = iChild;
			iLevel = iNext;
		}
		if ( iNode && iLevel == Depth - 2 ) {
			cache_prefix( iKey, iNode );
			return true;
		}
		const uint32_t iFirstMissing = iNode ? iLevel + 1 : 0;
		for ( uint32_t i = iFirstMissing; i < Depth - 1; ++i ) {
			if ( m_used[i] == m_capacities[i] ) {
				return false;
			}
		}
		for ( uint32_t i = iFirstMissing; i < Depth - 1; ++i ) {
			const uint32_t iChild = ++m_used[i];
			if ( !i ) {
				rRoot = DirectoryType( iChild );
			} else {
				add_compact_child( i, iNode, uint32_t( nKey >> ( ( Depth - 1 - i ) * Bits ) ) & MASK, iChild );
			}
			iNode = iChild;
		}
		cache_prefix( iKey, iNode );
		return true;
	}

	SIR_FORCEINLINE uint32_t resolve_overflow_prefix( uint64_t nPrefix ) const noexcept
	{
		return tree_leaf_id( nPrefix << Bits );
	}

	// The hash is a permutation of the 64-bit prefix. Its low bits are
	// implicit in the home bucket; the remaining bits and leaf ID fit one word.
	// A collision beyond two ways marks only misses for tree traversal.
	SIR_FORCEINLINE uint32_t find_prefix( uint64_t nPrefix ) const noexcept
	{
		const SIRPageTablePrefixOps::Lookup rLookup = SIRPageTablePrefixOps::find( m_prefixKeys.data(), nPrefix, m_nCacheMask, m_nOverflowBit );
		return rLookup.bOverflow ? resolve_overflow_prefix( nPrefix ) : rLookup.iLeaf;
	}

	void cache_prefix( Key iKey, uint32_t iLeaf ) noexcept
	{
		if constexpr ( Depth >= 4 ) {
			SIRPageTablePrefixOps::insert( m_prefixKeys.data(), uint64_t( iKey ) >> Bits, m_nCacheMask, iLeaf );
		}
	}

	const SIRContainerAllocator *m_pAllocator;
	SIRPageTableOps::ExactVector<DirectoryType> m_directory;
	SIRPageTableOps::ExactVector<Page> m_pages;
	SIRPageTableOps::ExactVector<uint64_t> m_prefixKeys;

	struct CompactState
	{
		explicit CompactState( const SIRContainerAllocator *pAllocator ) noexcept
			: heads( pAllocator ),
			  edges( pAllocator ),
			  denseNodes( pAllocator )
		{
		}

		CompactState( const CompactState& ) = default;
		CompactState( CompactState&& ) = default;
		CompactState& operator=( const CompactState& ) = default;
		CompactState& operator=( CompactState&& ) = default;
		~CompactState( void ) = default;

		SIRPageTableOps::ExactVector<uint32_t> heads;
		SIRPageTableOps::ExactVector<Edge> edges;
		SIRPageTableOps::ExactVector<DirectoryType> denseNodes;
		uint32_t edgeOffsets[Depth - 1]{};
		uint32_t denseOffsets[Depth - 1]{};
		uint32_t denseUsed[Depth - 1]{};
	};

	struct EmptyState
	{
		explicit EmptyState( const SIRContainerAllocator * ) noexcept
		{
		}
	};

	typename std::conditional<CompactDirectory, CompactState, EmptyState>::type m_compact;
	uint32_t m_nCacheMask = 0;
	uint32_t m_nOverflowBit = 0;
	uint32_t m_offsets[Depth - 1]{};
	uint32_t m_capacities[Depth - 1]{};
	uint32_t m_used[Depth - 1]{};
	uint32_t m_nRoots = 0;
	SIRContainerCount<CountShards> m_nSize;
};
#endif // __SIR_PAGETABLETREESTORAGE_H__
