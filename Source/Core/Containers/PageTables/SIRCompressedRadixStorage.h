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

#ifndef __SIR_COMPRESSEDRADIXSTORAGE_H__
#define __SIR_COMPRESSEDRADIXSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Containers/PageTables/SIRPageTableOps.h>
#include <Core/Containers/PageTables/SIRPageTablePrefixOps.h>
#include <Core/Containers/Detail/SIRContainerCount.h>

// Patricia directory over leaf prefixes. A branch stores only the highest
// differing bit; unary paths consume no nodes. Prefix cache is advisory and
// exact (a reversible quotient). No allocations occur after initialization.
// Inline-singleton leaves use a separate dense-leaf capacity; a second distinct
// mapping promotes the leaf. getLeaf returns an empty span for an inline leaf;
// copyLeaf always returns the full logical leaf. Existing radix policy is unchanged.
template <typename Key, typename Page, uint32_t Bits, bool InlineSingleton, uint32_t CountShards = 1>
class SIRCompressedRadixStorage
{
public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	static_assert( Bits >= 1 && Bits <= 12 && Bits < sizeof( Key ) * 8, "Unsupported leaf width" );
	static constexpr uint32_t FANOUT = 1u << Bits;
	static constexpr uint32_t MASK = FANOUT - 1;
	static constexpr Page INVALID_PAGE = Page( -1 );

	explicit SIRCompressedRadixStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator ),
		  m_nodes( pAllocator ),
		  m_leaves( pAllocator ),
		  m_pages( pAllocator ),
		  m_cache( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRCompressedRadixStorage, CAN_FALLIBLE_COPY>::Type;

	SIRCompressedRadixStorage( CopyArgument rOther )
		: SIRCompressedRadixStorage( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRCompressedRadixStorage( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRCompressedRadixStorage( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRCompressedRadixStorage& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRCompressedRadixStorage *pDestination, const SIRCompressedRadixStorage& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRCompressedRadixStorage( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRCompressedRadixStorage();
		return false;
	}

	bool try_copy_from( const SIRCompressedRadixStorage& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRCompressedRadixStorage replacement( m_pAllocator );
		if ( !replacement.m_nodes.try_copy_from( rOther.m_nodes ) ) {
			return false;
		}
		if ( !replacement.m_leaves.try_copy_from( rOther.m_leaves ) ) {
			return false;
		}
		if ( !replacement.m_pages.try_copy_from( rOther.m_pages ) ) {
			return false;
		}
		if ( !replacement.m_cache.try_copy_from( rOther.m_cache ) ) {
			return false;
		}
		replacement.m_nMask = rOther.m_nMask;
		replacement.m_nOverflow = rOther.m_nOverflow;
		replacement.m_iRoot = rOther.m_iRoot;
		replacement.m_nNodes = rOther.m_nNodes;
		replacement.m_nLeaves = rOther.m_nLeaves;
		replacement.m_nDenseUsed = rOther.m_nDenseUsed;
		replacement.m_nCapacity = rOther.m_nCapacity;
		replacement.m_nDenseCapacity = rOther.m_nDenseCapacity;
		replacement.m_nSize = rOther.m_nSize;
		*this = std::move( replacement );
		return true;
	}
	SIRCompressedRadixStorage( SIRCompressedRadixStorage&& rOther ) noexcept
		: SIRCompressedRadixStorage( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRCompressedRadixStorage& operator=( SIRCompressedRadixStorage&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_nodes = std::move( rOther.m_nodes );
			m_leaves = std::move( rOther.m_leaves );
			m_pages = std::move( rOther.m_pages );
			m_cache = std::move( rOther.m_cache );
			m_nMask = std::exchange( rOther.m_nMask, 0u );
			m_nOverflow = std::exchange( rOther.m_nOverflow, 0u );
			m_iRoot = std::exchange( rOther.m_iRoot, 0u );
			m_nNodes = std::exchange( rOther.m_nNodes, 0u );
			m_nLeaves = std::exchange( rOther.m_nLeaves, 0u );
			m_nDenseUsed = std::exchange( rOther.m_nDenseUsed, 0u );
			m_nCapacity = std::exchange( rOther.m_nCapacity, 0u );
			m_nDenseCapacity = std::exchange( rOther.m_nDenseCapacity, 0u );
			m_pAllocator = rOther.m_pAllocator;
			m_nSize = rOther.m_nSize;
			rOther.m_nSize.clear();
		}
		return *this;
	}

	~SIRCompressedRadixStorage( void ) noexcept = default;


	bool initialize( uint32_t nLeaves, uint32_t nDense ) noexcept
	{
		if ( m_nCapacity || !nLeaves || nDense > nLeaves ) {
			return false;
		}
		if ( nLeaves >= ( 1u << 25 ) || ( uint64_t( nDense ) + 1 ) * FANOUT > UINT32_MAX || uint64_t( nDense ) * FANOUT + ( nLeaves - nDense ) > UINT32_MAX ) {
			return false;
		}
		if constexpr ( !InlineSingleton ) {
			if ( nDense != nLeaves ) {
				return false;
			}
		}
		SIRPageTableOps::ExactVector<Node> nodes( m_pAllocator );
		SIRPageTableOps::ExactVector<Leaf> leaves( m_pAllocator );
		SIRPageTableOps::ExactVector<Page> pages( m_pAllocator );
		SIRPageTableOps::ExactVector<uint64_t> cache( m_pAllocator );
		bool e = nodes.resize( nLeaves );
		if ( e != true ) {
			return e;
		}
		e = leaves.resize( nLeaves + 1 );
		if ( e != true ) {
			return e;
		}
		e = pages.resize( ( nDense + 1 ) * FANOUT );
		if ( e != true ) {
			return e;
		}
		uint32_t nCache = 8;
		while ( nCache < nLeaves * 8 ) {
			nCache <<= 1;
		}
		e = cache.resize( nCache );
		if ( e != true ) {
			return e;
		}
		m_nodes = std::move( nodes );
		m_leaves = std::move( leaves );
		m_pages = std::move( pages );
		m_cache = std::move( cache );
		m_nMask = nCache / 2 - 1;
		m_nOverflow = ( m_nMask + 1 ) >> 1;
		m_nCapacity = nLeaves;
		m_nDenseCapacity = nDense;
		clear();
		return e;
	}

	SIR_FORCEINLINE Page resolve( Key iKey ) const noexcept
	{
		if ( !m_nCapacity ) {
			return INVALID_PAGE;
		}
		const uint32_t iLeaf = find_prefix( uint64_t( iKey ) >> Bits );
		const uint32_t iSlot = uint32_t( iKey ) & MASK;
		if constexpr ( InlineSingleton ) {
			const Leaf& rLeaf = m_leaves.data()[iLeaf];
			if ( !rLeaf.iDense ) {
				return rLeaf.iSlot == iSlot ? rLeaf.iPage : INVALID_PAGE;
			}
			return m_pages.data()[( rLeaf.iDense << Bits ) + iSlot];
		}
		return m_pages.data()[( iLeaf << Bits ) + iSlot];
	}

	bool try_prepare( Key iKey ) noexcept
	{
		if ( !m_nCapacity ) {
			return false;
		}
		const uint64_t nPrefix = uint64_t( iKey ) >> Bits;
		if ( find_prefix( nPrefix ) ) {
			return true;
		}
		if ( m_nLeaves == m_nCapacity ) {
			return false;
		}
		const uint32_t iLeaf = ++m_nLeaves;
		Leaf& rLeaf = m_leaves.data()[iLeaf];
		rLeaf = { nPrefix, 0, 0, INVALID_PAGE };
		const uint32_t iNew = LEAF_TAG | iLeaf;
		if ( !m_iRoot ) {
			m_iRoot = iNew;
		} else {
			const uint32_t iNear = walk( nPrefix );
			const uint32_t iBit = SIRBitOps::lastBit( nPrefix ^ m_leaves.data()[iNear].nPrefix );
			uint32_t *pLink = &m_iRoot;
			while ( !( *pLink & LEAF_TAG ) ) {
				Node& rNode = m_nodes.data()[*pLink];
				if ( rNode.iBit <= iBit ) {
					break;
				}
				pLink = &rNode.children[( nPrefix >> rNode.iBit ) & 1];
			}
			const uint32_t iNode = ++m_nNodes;
			Node& rNode = m_nodes.data()[iNode];
			const uint32_t iSide = uint32_t( nPrefix >> iBit ) & 1;
			rNode.iBit = iBit;
			rNode.children[iSide] = iNew;
			rNode.children[iSide ^ 1] = *pLink;
			*pLink = iNode;
		}
		cache_prefix( nPrefix, iLeaf );
		return true;
	}

	SIR_FORCEINLINE bool try_map_prepared( Key iKey, Page iPage ) noexcept
	{
		if ( !m_nCapacity || iPage == INVALID_PAGE ) {
			return false;
		}
		const uint32_t iLeaf = find_prefix( uint64_t( iKey ) >> Bits );
		if ( !iLeaf ) {
			return false;
		}
		return set( iLeaf, uint32_t( iKey ) & MASK, iPage );
	}

	bool try_map( Key iKey, Page iPage ) noexcept
	{
		if ( iPage == INVALID_PAGE ) {
			return false;
		}
		const uint32_t iLeaf = m_nCapacity ? find_prefix( uint64_t( iKey ) >> Bits ) : 0;
		if ( iLeaf ) {
			return set( iLeaf, uint32_t( iKey ) & MASK, iPage );
		}
		const bool e = try_prepare( iKey );
		return e == true ? try_map_prepared( iKey, iPage ) : e;
	}

	SIR_FORCEINLINE bool unmap( Key iKey ) noexcept
	{
		if ( !m_nCapacity ) {
			return false;
		}
		const uint32_t iLeaf = find_prefix( uint64_t( iKey ) >> Bits );
		if ( !iLeaf ) {
			return false;
		}
		const uint32_t iSlot = uint32_t( iKey ) & MASK;
		if constexpr ( InlineSingleton ) {
			Leaf& rLeaf = m_leaves.data()[iLeaf];
			if ( !rLeaf.iDense ) {
				if ( rLeaf.iSlot != iSlot ) {
					return false;
				}
				return SIRPageTableOps::replace( rLeaf.iPage, INVALID_PAGE, INVALID_PAGE, m_nSize.at( iLeaf ) );
			}
			return SIRPageTableOps::replace( m_pages.data()[( rLeaf.iDense << Bits ) + iSlot], INVALID_PAGE, INVALID_PAGE, m_nSize.at( iLeaf ) );
		}
		return SIRPageTableOps::replace( m_pages.data()[( iLeaf << Bits ) + iSlot], INVALID_PAGE, INVALID_PAGE, m_nSize.at( iLeaf ) );
	}

	SIRSpan<const Page> leaf( Key iKey ) const noexcept
	{
		if ( !m_nCapacity ) {
			return {};
		}
		const uint32_t iLeaf = find_prefix( uint64_t( iKey ) >> Bits );
		uint32_t iDense = iLeaf;
		if constexpr ( InlineSingleton ) {
			if ( iLeaf ) {
				iDense = m_leaves.data()[iLeaf].iDense;
				if ( !iDense ) {
					return {};
				}
			}
		}
		return SIRSpan<const Page>( m_pages.data() + ( iDense << Bits ), FANOUT );
	}

	bool copy_leaf( Key iKey, const SIRSpan<Page>& rValues ) const noexcept
	{
		if ( !m_nCapacity || rValues.size() != FANOUT || !rValues.data() ) {
			return false;
		}
		const SIRSpan<const Page> rLeaf = leaf( iKey );
		if ( !rLeaf.empty() ) {
			SIRMemoryOps::moveBytes( rValues.data(), rLeaf.data(), FANOUT * sizeof( Page ) );
		} else {
			memset( rValues.data(), 0xff, FANOUT * sizeof( Page ) );
			const Leaf& rInline = m_leaves.data()[find_prefix( uint64_t( iKey ) >> Bits )];
			rValues.data()[rInline.iSlot] = rInline.iPage;
		}
		return true;
	}

	bool try_map_leaf_range( Key iKey, const SIRSpan<const Page>& rValues ) noexcept
	{
		const uint32_t iSlot = uint32_t( iKey ) & MASK;
		const bool eCheck =
			SIRPageTableOps::validate_leaf_range( m_nCapacity != 0, FANOUT - iSlot, rValues, SIRSpan<const Page>( m_pages.data(), m_pages.size() ) );
		if ( !eCheck || rValues.empty() ) {
			return eCheck;
		}
		const uint32_t iLeaf = find_prefix( uint64_t( iKey ) >> Bits );
		if ( !iLeaf ) {
			return false;
		}
		uint32_t iDense = iLeaf;
		if constexpr ( InlineSingleton ) {
			Leaf& rLeaf = m_leaves.data()[iLeaf];
			if ( !rLeaf.iDense ) {
				uint32_t nMappings = uint32_t( rLeaf.iPage != INVALID_PAGE && ( rLeaf.iSlot < iSlot || rLeaf.iSlot >= iSlot + rValues.size() ) );
				for ( uint32_t i = 0; i < rValues.size(); ++i ) {
					nMappings += uint32_t( rValues[i] != INVALID_PAGE );
				}
				if ( nMappings <= 1 ) {
					if ( rLeaf.iSlot >= iSlot && rLeaf.iSlot < iSlot + rValues.size() ) {
						SIRPageTableOps::replace( rLeaf.iPage, INVALID_PAGE, INVALID_PAGE, m_nSize.at( iLeaf ) );
					}
					for ( uint32_t i = 0; i < rValues.size(); ++i ) {
						if ( rValues[i] != INVALID_PAGE ) {
							rLeaf.iSlot = uint16_t( iSlot + i );
							SIRPageTableOps::replace( rLeaf.iPage, rValues[i], INVALID_PAGE, m_nSize.at( iLeaf ) );
						}
					}
					return true;
				}
				if ( !promote( rLeaf ) ) {
					return false;
				}
			}
			iDense = rLeaf.iDense;
		}
		Page *pSlots = m_pages.data() + ( iDense << Bits ) + iSlot;
		m_nSize.at( iLeaf ) = SIRAlgorithms::replaceSentinelRange( pSlots, rValues.data(), rValues.size(), INVALID_PAGE, m_nSize.at( iLeaf ) );
		return true;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize.size();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return SIRPageTableOps::footprint( uint64_t( m_nodes.capacity() ) * sizeof( Node ) + uint64_t( m_leaves.capacity() ) * sizeof( Leaf ) +
											   uint64_t( m_pages.capacity() ) * sizeof( Page ) + uint64_t( m_cache.capacity() ) * sizeof( uint64_t ),
			uint64_t( m_nSize.size() ) * sizeof( Page ) );
	}

	void clear( void ) noexcept
	{
		if ( !m_nCapacity ) {
			return;
		}
		SIRPageTableOps::clear_sentinel( m_pages, m_pages.size() );
		memset( m_cache.data(), 0, size_t( m_cache.size() ) * sizeof( uint64_t ) );
		m_leaves.data()[0] = { 0, 0, 0, INVALID_PAGE };
		m_iRoot = 0;
		m_nNodes = 0;
		m_nLeaves = 0;
		m_nDenseUsed = 0;
		m_nSize.clear();
	}

private:
	static constexpr uint32_t LEAF_TAG = UINT32_C( 1 ) << 31;

	struct Node
	{
		uint32_t children[2];
		uint32_t iBit;
	};

	struct Leaf
	{
		uint64_t nPrefix;
		uint32_t iDense;
		uint16_t iSlot;
		Page iPage;
	};

	uint32_t walk( uint64_t nPrefix ) const noexcept
	{
		uint32_t iNode = m_iRoot;
		if ( !iNode ) {
			return 0;
		}
		while ( !( iNode & LEAF_TAG ) ) {
			const Node& rNode = m_nodes.data()[iNode];
			iNode = rNode.children[( nPrefix >> rNode.iBit ) & 1];
		}
		return iNode & ~LEAF_TAG;
	}

	SIR_FORCEINLINE uint32_t resolve_overflow( uint64_t nPrefix ) const noexcept
	{
		const uint32_t iLeaf = walk( nPrefix );
		return iLeaf && m_leaves.data()[iLeaf].nPrefix == nPrefix ? iLeaf : 0;
	}

	SIR_FORCEINLINE uint32_t find_prefix( uint64_t nPrefix ) const noexcept
	{
		const SIRPageTablePrefixOps::Lookup rLookup = SIRPageTablePrefixOps::find( m_cache.data(), nPrefix, m_nMask, m_nOverflow );
		return rLookup.bOverflow ? resolve_overflow( nPrefix ) : rLookup.iLeaf;
	}

	void cache_prefix( uint64_t nPrefix, uint32_t iLeaf ) noexcept
	{
		SIRPageTablePrefixOps::insert( m_cache.data(), nPrefix, m_nMask, iLeaf );
	}

	bool promote( Leaf& rLeaf ) noexcept
	{
		if ( m_nDenseUsed == m_nDenseCapacity ) {
			return false;
		}
		rLeaf.iDense = ++m_nDenseUsed;
		m_pages.data()[( rLeaf.iDense << Bits ) + rLeaf.iSlot] = rLeaf.iPage;
		return true;
	}

	SIR_FORCEINLINE bool set( uint32_t iLeaf, uint32_t iSlot, Page iPage ) noexcept
	{
		if constexpr ( InlineSingleton ) {
			Leaf& rLeaf = m_leaves.data()[iLeaf];
			if ( !rLeaf.iDense ) {
				if ( rLeaf.iPage == INVALID_PAGE || rLeaf.iSlot == iSlot ) {
					rLeaf.iSlot = uint16_t( iSlot );
					SIRPageTableOps::replace( rLeaf.iPage, iPage, INVALID_PAGE, m_nSize.at( iLeaf ) );
					return true;
				}
				if ( !promote( rLeaf ) ) {
					return false;
				}
			}
			SIRPageTableOps::replace( m_pages.data()[( rLeaf.iDense << Bits ) + iSlot], iPage, INVALID_PAGE, m_nSize.at( iLeaf ) );
		} else {
			SIRPageTableOps::replace( m_pages.data()[( iLeaf << Bits ) + iSlot], iPage, INVALID_PAGE, m_nSize.at( iLeaf ) );
		}
		return true;
	}

	const SIRContainerAllocator *m_pAllocator;
	SIRPageTableOps::ExactVector<Node> m_nodes;
	SIRPageTableOps::ExactVector<Leaf> m_leaves;
	SIRPageTableOps::ExactVector<Page> m_pages;
	SIRPageTableOps::ExactVector<uint64_t> m_cache;
	uint32_t m_nMask = 0, m_nOverflow = 0, m_iRoot = 0, m_nNodes = 0, m_nLeaves = 0, m_nDenseUsed = 0, m_nCapacity = 0, m_nDenseCapacity = 0;
	SIRContainerCount<CountShards> m_nSize;
};
#endif // __SIR_COMPRESSEDRADIXSTORAGE_H__
