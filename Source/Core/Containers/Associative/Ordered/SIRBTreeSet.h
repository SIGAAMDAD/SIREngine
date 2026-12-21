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

#ifndef __SIR_BTREESET_H__
#define __SIR_BTREESET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRIndexViewOps.h>
#include <Core/Containers/Associative/Ordered/SIRBTreeMap.h>
#include <functional>

// Compact set facade over the ordered 32-way leaf directory.
template <typename K, typename Less = std::less<K>, auto nLeafSize = 32, bool bGapLeaves = false>
class SIRBTreeSet
{
	static constexpr uint32_t LEAF_SIZE = SIRTemplateExtent<nLeafSize>::template as<uint32_t>();

public:
	explicit SIRBTreeSet( const SIRContainerAllocator *pAllocator = getDefaultAllocator(), Less less = Less() )
		: m_map( pAllocator, less )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRBTreeMap<K, uint8_t, Less, LEAF_SIZE, true, bGapLeaves>::CAN_FALLIBLE_COPY;

	SIRBTreeSet( const SIRBTreeSet& rOther ) = default;
	SIRBTreeSet( const SIRBTreeSet& rOther, const SIRContainerAllocator *pAllocator )
		: m_map( rOther.m_map, pAllocator )
	{
	}
	SIRBTreeSet( SIRBTreeSet&& rOther ) noexcept( std::is_nothrow_move_constructible<Less>::value ) = default;
	SIRBTreeSet& operator=( const SIRBTreeSet& rOther ) = default;
	SIRBTreeSet& operator=( SIRBTreeSet&& rOther ) noexcept( std::is_nothrow_move_assignable<Less>::value ) = default;
	~SIRBTreeSet( void ) noexcept = default;

	bool try_copy_from( const SIRBTreeSet& rOther ) noexcept
	{
		return m_map.try_copy_from( rOther.m_map );
	}

	static bool try_clone_construct( SIRBTreeSet *pDestination, const SIRBTreeSet& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRBTreeSet( rSource.m_map.get_allocator(), rSource.m_map.get_comparator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRBTreeSet();
		return false;
	}


	uint32_t size( void ) const noexcept
	{
		return m_map.size();
	}

	bool empty( void ) const noexcept
	{
		return m_map.empty();
	}

	bool contains( const K& key ) const
	{
		return m_map.contains( key );
	}

	using value_type = K;
	using key_type = K;
	using size_type = uint32_t;
	using const_iterator = typename SIRBTreeMap<K, uint8_t, Less, LEAF_SIZE, true, bGapLeaves>::const_iterator;
	using iterator = const_iterator;

	const_iterator begin( void ) const noexcept
	{
		return m_map.begin();
	}

	const_iterator end( void ) const noexcept
	{
		return m_map.end();
	}

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	uint32_t count( const K& rKey ) const
	{
		return m_map.count( rKey );
	}

	const_iterator lower_bound( const K& rKey ) const
	{
		return m_map.lower_bound( rKey );
	}

	const_iterator upper_bound( const K& rKey ) const
	{
		return m_map.upper_bound( rKey );
	}

	std::pair<const_iterator, const_iterator> equal_range( const K& rKey ) const
	{
		return m_map.equal_range( rKey );
	}

	bool insert( const K& key )
	{
		return m_map.insert( key, static_cast<uint8_t>( 1 ) );
	}

	bool try_append_increasing( const K& key ) noexcept
	{
		return m_map.try_append_increasing( key, static_cast<uint8_t>( 1 ) );
	}

	bool try_prepare_numeric_lookup( void ) noexcept
	{
		return m_map.try_prepare_numeric_lookup();
	}

	uint32_t leaf_count( void ) const noexcept
	{
		return m_map.leaf_count();
	}

	bool try_build_sorted( const K *pKeys, uint32_t nCount ) noexcept
	{
		return m_map.try_build_sorted( pKeys, nCount );
	}

	bool try_insert_sorted_range( const K *pKeys, uint32_t nCount ) noexcept
	{
		return m_map.try_insert_sorted_range( pKeys, nCount );
	}

	bool try_erase_sorted_range( const K *pKeys, uint32_t nCount, uint32_t *pRemoved = nullptr ) noexcept
	{
		return m_map.try_erase_sorted_range( pKeys, nCount, pRemoved );
	}

	bool erase( const K& key ) noexcept
	{
		return m_map.erase( key );
	}

	void clear( void ) noexcept
	{
		m_map.clear();
	}

	void clear_and_release( void ) noexcept
	{
		m_map.clear_and_release();
	}

	bool try_compact_directory( void ) noexcept
	{
		return m_map.try_compact_directory();
	}

private:
	SIRBTreeMap<K, uint8_t, Less, LEAF_SIZE, true, bGapLeaves> m_map;
};
#endif // __SIR_BTREESET_H__
