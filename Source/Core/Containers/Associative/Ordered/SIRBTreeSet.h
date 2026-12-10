// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIRBTREESET_H__
#define __SIRBTREESET_H__

#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <Core/Containers/Associative/Ordered/SIRBTreeMap.h>
#include <functional>

// Compact set facade over the ordered 32-way leaf directory.
template <typename K, typename Less = std::less<K>, auto nLeafSize = 32, bool bGapLeaves = false>
class SIRBTreeSet
{
	static constexpr uint32_t LEAF_SIZE = SIRTemplateExtent<nLeafSize>::template as<uint32_t>();

public:
	explicit SIRBTreeSet( const SIRContainerAllocator *pAllocator, Less less = Less() )
		: m_map( pAllocator, less )
	{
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

	bool insert( const K& key )
	{
		return m_map.insert( key, static_cast<uint8_t>( 1 ) );
	}

	bool try_append_increasing( const K& key )
	{
		return m_map.try_append_increasing( key, static_cast<uint8_t>( 1 ) );
	}

	bool try_prepare_numeric_lookup( void )
	{
		return m_map.try_prepare_numeric_lookup();
	}

	uint32_t leaf_count( void ) const noexcept
	{
		return m_map.leaf_count();
	}

	bool try_build_sorted( const K *pKeys, uint32_t nCount )
	{
		return m_map.try_build_sorted( pKeys, nCount );
	}

	bool try_insert_sorted_range( const K *pKeys, uint32_t nCount )
	{
		return m_map.try_insert_sorted_range( pKeys, nCount );
	}

	bool try_erase_sorted_range( const K *pKeys, uint32_t nCount, uint32_t *pRemoved = nullptr )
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
#endif // __SIRBTREESET_H__
