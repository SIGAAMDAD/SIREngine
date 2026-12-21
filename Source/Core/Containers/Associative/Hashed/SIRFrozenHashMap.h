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

#ifndef __SIR_FROZENHASHMAP_H__
#define __SIR_FROZENHASHMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>
#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Detail/SIRFrozenHashTableOps.h>

/**
 * Immutable associative map with a compile-time verified perfect hash.
 *
 * Example (C++17, namespace scope):
 * using Map = SIRFrozenHashMap<SIRStringView, uint32_t, 2>;
 * inline constexpr Map::input_type INPUT = Map::make_input( { { "draw", 1 }, { "copy", 2 } } );
 * inline constexpr Map MAP = Map::make<INPUT>();
 * static_assert( *MAP.find( "copy" ) == 2 );
 *
 * The extent is the exact number of unique keys, not a reservation. The input
 * must be usable in a constant expression. String views borrow their bytes;
 * use string literals or other immutable static-lifetime character arrays.
 * Copies share immutable static storage. All readers may run concurrently.
 * find() returns nullptr on a miss. index_of() returns the declaration ordinal
 * or INVALID_INDEX. Iteration is contiguous and preserves declaration order.
 * COMPACT uses N hash slots rather than a power-of-two plane of at least 2N.
 * Neither policy permits runtime construction, probing, allocation or mutation.
 */
template <typename Key, typename Value, size_t N, typename Policy = SIRPerfectHashPolicy<Key>, bool COMPACT = false>
class SIRFrozenHashMap final
{
public:
	constexpr SIRFrozenHashMap( const SIRFrozenHashMap& rOther ) noexcept = default;
	constexpr SIRFrozenHashMap( SIRFrozenHashMap&& rOther ) noexcept = default;
	SIRFrozenHashMap& operator=( const SIRFrozenHashMap& rOther ) = delete;
	SIRFrozenHashMap& operator=( SIRFrozenHashMap&& rOther ) = delete;
	~SIRFrozenHashMap( void ) noexcept = default;

	struct Entry
	{
		Key key;
		Value value;
	};

	using key_type = Key;
	using mapped_type = Value;
	using value_type = Entry;
	using input_type = SIRFrozenHashInput<Entry, N>;
	using const_iterator = const Entry *;
	static constexpr size_t INVALID_INDEX = SIZE_MAX;

	template <size_t M>
	static constexpr input_type make_input( const Entry ( &rEntries )[M] ) noexcept
	{
		return Ops::make_input( rEntries );
	}

	static constexpr input_type make_input( void ) noexcept
	{
		return Ops::make_input();
	}

	template <const input_type& rEntries>
	static constexpr SIRFrozenHashMap make( void ) noexcept
	{
		return SIRFrozenHashMap( Ops::template make<rEntries>() );
	}

	constexpr const Value *find( const Key& rKey ) const noexcept
	{
		const Entry *pEntry = m_Ops.find_entry( rKey );
		return pEntry == nullptr ? nullptr : &pEntry->value;
	}

	constexpr bool contains( const Key& rKey ) const noexcept
	{
		return m_Ops.index_of( rKey ) != INVALID_INDEX;
	}

	constexpr size_t count( const Key& rKey ) const noexcept
	{
		return contains( rKey ) ? 1u : 0u;
	}

	constexpr const Value& at( const Key& rKey ) const
	{
		const Value *pValue = find( rKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRFrozenHashMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	constexpr const Value& operator[]( const Key& rKey ) const
	{
		return at( rKey );
	}

	constexpr Value get_or( const Key& rKey, const Value& rDefault ) const noexcept( std::is_nothrow_copy_constructible<Value>::value )
	{
		const Value *pValue = find( rKey );
		return pValue == nullptr ? rDefault : *pValue;
	}

	constexpr size_t index_of( const Key& rKey ) const noexcept
	{
		return m_Ops.index_of( rKey );
	}

	constexpr size_t size( void ) const noexcept
	{
		return N;
	}

	constexpr bool empty( void ) const noexcept
	{
		return N == 0;
	}

	constexpr const Entry *data( void ) const noexcept
	{
		return m_Ops.data();
	}

	constexpr const_iterator begin( void ) const noexcept
	{
		return data();
	}

	constexpr const_iterator end( void ) const noexcept
	{
		return m_Ops.end();
	}

	constexpr const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const_iterator cend( void ) const noexcept
	{
		return end();
	}

	constexpr SIRPerfectHashStrategy strategy( void ) const noexcept
	{
		return m_Ops.strategy();
	}

	constexpr size_t metadata_bytes( void ) const noexcept
	{
		return m_Ops.metadata_bytes();
	}

	static constexpr size_t descriptor_bytes( void ) noexcept
	{
		return Ops::descriptor_bytes();
	}

private:
	struct KeyAccess
	{
		static constexpr const Key& key( const Entry& rEntry ) noexcept
		{
			return rEntry.key;
		}
	};

	using Ops = SIRFrozenHashTableOps<Key, Entry, N, Policy, KeyAccess, COMPACT>;

	constexpr explicit SIRFrozenHashMap( const Ops& rOps ) noexcept
		: m_Ops( rOps )
	{
	}

	Ops m_Ops;
};

#endif // __SIR_FROZENHASHMAP_H__
