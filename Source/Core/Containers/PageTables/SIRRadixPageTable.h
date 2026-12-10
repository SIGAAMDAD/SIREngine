// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_RADIX_PAGE_TABLE_H__
#define __SIR_RADIX_PAGE_TABLE_H__

#include <Core/SIRPCH.h>
#include <Core/Algorithms/SIRMemoryOps.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/PageTables/SIRPageTableTreeStorage.h>
#include <Core/Containers/PageTables/SIRCompressedRadixStorage.h>

// Full integer key domain with compile-time radix depth and fixed node pools.
template <
	typename KeyType = uint64_t,
	typename PageType = uint32_t,
	uint32_t LevelBits = 8,
	typename DirectoryType = uint32_t,
	bool CompactDirectory = true,
	bool CompressedPaths = false,
	bool InlineSingleton = false,
	uint32_t CountShards = 1>
class SIRRadixPageTable
{
public:
	static_assert( !InlineSingleton || CompressedPaths, "Inline singleton requires compressed paths" );
	static constexpr uint32_t DEPTH = ( sizeof( KeyType ) * 8 + LevelBits - 1 ) / LevelBits;
	static constexpr PageType INVALID_PAGE = PageType( -1 );

	explicit SIRRadixPageTable( const SIRContainerAllocator *pAllocator ) noexcept
		: m_tree( pAllocator )
	{
	}

	SIRRadixPageTable( const SIRRadixPageTable& ) = delete;
	SIRRadixPageTable& operator=( const SIRRadixPageTable& ) = delete;

	bool initialize( const SIRSpan<const uint32_t>& rLevelCapacities ) noexcept
	{
		if constexpr ( CompressedPaths ) {
			return false;
		} else {
			return m_tree.initialize( 1u << ( sizeof( KeyType ) * 8 - ( DEPTH - 1 ) * LevelBits ), rLevelCapacities );
		}
	}

	// Compressed policy reserves leaf prefixes independently of internal levels.
	bool try_initialize_compressed( uint32_t nLeaves, uint32_t nDenseLeaves ) noexcept
	{
		if constexpr ( CompressedPaths ) {
			return m_tree.initialize( nLeaves, nDenseLeaves );
		}
		return false;
	}

	bool copy_leaf( KeyType iKey, const SIRSpan<PageType>& rValues ) const noexcept
	{
		if constexpr ( CompressedPaths ) {
			return m_tree.copy_leaf( iKey, rValues );
		} else {
			const SIRSpan<const PageType> rLeaf = m_tree.leaf( iKey );
			if ( rLeaf.empty() || rValues.size() != rLeaf.size() || !rValues.data() ) {
				return false;
			}
			SIRMemoryOps::moveBytes( rValues.data(), rLeaf.data(), rValues.size_bytes() );
			return true;
		}
	}

	SIRSpan<const PageType> leaf( KeyType iKey ) const noexcept
	{
		return m_tree.leaf( iKey );
	}

	SIR_FORCEINLINE PageType resolve( KeyType iKey ) const noexcept
	{
		return m_tree.resolve( iKey );
	}

	bool is_mapped( KeyType iKey ) const noexcept
	{
		return resolve( iKey ) != INVALID_PAGE;
	}

	bool try_prepare( KeyType iKey ) noexcept
	{
		return m_tree.try_prepare( iKey );
	}

	SIR_FORCEINLINE bool try_map_prepared( KeyType iKey, PageType iPage ) noexcept
	{
		return m_tree.try_map_prepared( iKey, iPage );
	}

	SIR_FORCEINLINE bool try_map( KeyType iKey, PageType iPage ) noexcept
	{
		return m_tree.try_map( iKey, iPage );
	}

	SIR_FORCEINLINE bool unmap( KeyType iKey ) noexcept
	{
		return m_tree.unmap( iKey );
	}

	bool resolve_batch( const SIRSpan<const KeyType>& rKeys, const SIRSpan<PageType>& rValues ) const noexcept
	{
		return SIRPageTableOps::resolve_batch( *this, rKeys, rValues );
	}

	bool try_map_leaf_range( KeyType iKey, const SIRSpan<const PageType>& rValues ) noexcept
	{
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
	using Tree = typename std::conditional<
		CompressedPaths,
		SIRCompressedRadixStorage<KeyType, PageType, LevelBits, InlineSingleton, CountShards>,
		SIRPageTableTreeStorage<KeyType, PageType, LevelBits, DEPTH, DirectoryType, CompactDirectory && ( DEPTH >= 4 ), CountShards>>::type;
	Tree m_tree;
};
#endif // __SIR_RADIX_PAGE_TABLE_H__
