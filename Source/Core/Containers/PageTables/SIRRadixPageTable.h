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

#ifndef __SIR_RADIXPAGETABLE_H__
#define __SIR_RADIXPAGETABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>


#include <Core/Containers/PageTables/SIRPageTableTreeStorage.h>
#include <Core/Containers/PageTables/SIRCompressedRadixStorage.h>

// Full integer key domain with compile-time radix depth and fixed node pools.
template <typename KeyType = uint64_t,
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

	explicit SIRRadixPageTable( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_tree( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRRadixPageTable, CAN_FALLIBLE_COPY>::Type;

	SIRRadixPageTable( CopyArgument rOther )
		: SIRRadixPageTable( rOther.m_tree.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRRadixPageTable( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRRadixPageTable( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRRadixPageTable& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRRadixPageTable *pDestination, const SIRRadixPageTable& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRRadixPageTable( rSource.m_tree.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRRadixPageTable();
		return false;
	}

	bool try_copy_from( const SIRRadixPageTable& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRRadixPageTable replacement( m_tree.get_allocator() );
		if ( !replacement.m_tree.try_copy_from( rOther.m_tree ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}
	SIRRadixPageTable( SIRRadixPageTable&& rOther ) noexcept
		: SIRRadixPageTable( rOther.m_tree.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRRadixPageTable& operator=( SIRRadixPageTable&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_tree = std::move( rOther.m_tree );
		}
		return *this;
	}

	~SIRRadixPageTable( void ) noexcept = default;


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

	SIR_FORCEINLINE PageType operator[]( KeyType iKey ) const noexcept
	{
		return resolve( iKey );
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

	constexpr uint32_t size( void ) const noexcept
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
	using Tree = typename std::conditional<CompressedPaths,
		SIRCompressedRadixStorage<KeyType, PageType, LevelBits, InlineSingleton, CountShards>,
		SIRPageTableTreeStorage<KeyType, PageType, LevelBits, DEPTH, DirectoryType, CompactDirectory && ( DEPTH >= 4 ), CountShards>>::type;
	Tree m_tree;
};
#endif // __SIR_RADIXPAGETABLE_H__
