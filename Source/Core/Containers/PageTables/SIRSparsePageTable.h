// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_SPARSE_PAGE_TABLE_H__
#define __SIR_SPARSE_PAGE_TABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/PageTables/SIRPageTableTreeStorage.h>

// Bounded virtual page domain; zero directory entries share the sentinel leaf.
template <typename PageType = uint16_t, uint32_t LeafBits = 7, typename DirectoryType = uint32_t, uint32_t CountShards = 1>
class SIRSparsePageTable
{
public:
	static constexpr PageType INVALID_PAGE = PageType( -1 );

	explicit SIRSparsePageTable( const SIRContainerAllocator *pAllocator ) noexcept
		: m_tree( pAllocator )
	{
	}

	SIRSparsePageTable( const SIRSparsePageTable& ) = delete;
	SIRSparsePageTable& operator=( const SIRSparsePageTable& ) = delete;

	bool initialize( uint32_t nVirtualPages, uint32_t nReservedLeaves ) noexcept
	{
		if ( !nVirtualPages || m_nCapacity ) {
			return false;
		}
		const uint32_t nRoots = uint32_t( ( uint64_t( nVirtualPages ) + ( 1u << LeafBits ) - 1 ) >> LeafBits );
		const bool eResult = m_tree.initialize( nRoots, SIRSpan<const uint32_t>( &nReservedLeaves, 1 ) );
		if ( eResult ) {
			m_nCapacity = nVirtualPages;
		}
		return eResult;
	}

	SIRSpan<const PageType> leaf( uint32_t iKey ) const noexcept
	{
		if ( iKey >= m_nCapacity ) {
			return {};
		}
		const uint32_t nRemaining = m_nCapacity - ( iKey & ~( ( 1u << LeafBits ) - 1 ) );
		const SIRSpan<const PageType> rLeaf = m_tree.leaf( iKey );
		return nRemaining < rLeaf.size() ? rLeaf.first( nRemaining ) : rLeaf;
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	SIR_FORCEINLINE PageType resolve( uint32_t iKey ) const noexcept
	{
		return iKey < m_nCapacity ? m_tree.resolve_unchecked( iKey ) : INVALID_PAGE;
	}

	bool is_mapped( uint32_t iKey ) const noexcept
	{
		return resolve( iKey ) != INVALID_PAGE;
	}

	bool try_prepare( uint32_t iKey ) noexcept
	{
		return iKey < m_nCapacity ? m_tree.try_prepare( iKey ) : false;
	}

	SIR_FORCEINLINE bool try_map_prepared( uint32_t iKey, PageType iPage ) noexcept
	{
		return iKey < m_nCapacity ? m_tree.try_map_prepared( iKey, iPage ) : false;
	}

	SIR_FORCEINLINE bool try_map( uint32_t iKey, PageType iPage ) noexcept
	{
		return iKey < m_nCapacity ? m_tree.try_map( iKey, iPage ) : false;
	}

	SIR_FORCEINLINE bool unmap( uint32_t iKey ) noexcept
	{
		return iKey < m_nCapacity && m_tree.unmap( iKey );
	}

	bool resolve_batch( const SIRSpan<const uint32_t>& rKeys, const SIRSpan<PageType>& rValues ) const noexcept
	{
		return SIRPageTableOps::resolve_batch( *this, rKeys, rValues );
	}

	bool try_map_leaf_range( uint32_t iKey, const SIRSpan<const PageType>& rValues ) noexcept
	{
		if ( iKey >= m_nCapacity || rValues.size() > m_nCapacity - iKey ) {
			return false;
		}
		return m_tree.try_map_leaf_range( iKey, rValues );
	}

	uint32_t size( void ) const noexcept
	{
		return m_tree.size();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_tree.footprint();
	}

	void clear( void ) noexcept
	{
		m_tree.clear();
	}

private:
	SIRPageTableTreeStorage<uint32_t, PageType, LeafBits, 2, DirectoryType, false, CountShards> m_tree;
	uint32_t m_nCapacity = 0;
};
#endif // __SIR_SPARSE_PAGE_TABLE_H__
