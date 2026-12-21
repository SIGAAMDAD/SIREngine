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

#ifndef __SIR_FROZENHASHSET_H__
#define __SIR_FROZENHASHSET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRFrozenHashTableOps.h>

/**
 * Immutable membership set with compile-time verified perfect hashing.
 *
 * using Set = SIRFrozenHashSet<SIRStringView, 2>;
 * inline constexpr Set::input_type INPUT = Set::make_input( { ".sirm", ".sirp" } );
 * inline constexpr Set SET = Set::make<INPUT>();
 * static_assert( SET.contains( ".sirp" ) );
 *
 * The extent is exact; duplicates and unbuildable layouts are compile errors.
 * find() returns a pointer to the original immutable key or nullptr; index_of()
 * returns the declaration ordinal or INVALID_INDEX. Iteration preserves input
 * order. Empty sets expose null begin/end/data. Copies share static storage.
 * String views borrow immutable static-lifetime bytes. No initialization,
 * allocation, insertion, erasure or runtime probing is required.
 */
template <typename Key, size_t N, typename Policy = SIRPerfectHashPolicy<Key>, bool COMPACT = false>
class SIRFrozenHashSet final
{
public:
	constexpr SIRFrozenHashSet( const SIRFrozenHashSet& rOther ) noexcept = default;
	constexpr SIRFrozenHashSet( SIRFrozenHashSet&& rOther ) noexcept = default;
	SIRFrozenHashSet& operator=( const SIRFrozenHashSet& rOther ) = delete;
	SIRFrozenHashSet& operator=( SIRFrozenHashSet&& rOther ) = delete;
	~SIRFrozenHashSet( void ) noexcept = default;

	using key_type = Key;
	using value_type = Key;
	using input_type = SIRFrozenHashInput<Key, N>;
	using const_iterator = const Key *;
	static constexpr size_t INVALID_INDEX = SIZE_MAX;

	template <size_t M>
	static constexpr input_type make_input( const Key ( &rEntries )[M] ) noexcept
	{
		return Ops::make_input( rEntries );
	}

	static constexpr input_type make_input( void ) noexcept
	{
		return Ops::make_input();
	}

	template <const input_type& rEntries>
	static constexpr SIRFrozenHashSet make( void ) noexcept
	{
		return SIRFrozenHashSet( Ops::template make<rEntries>() );
	}

	constexpr const Key *find( const Key& rKey ) const noexcept
	{
		return m_Ops.find_entry( rKey );
	}

	constexpr bool contains( const Key& rKey ) const noexcept
	{
		return m_Ops.index_of( rKey ) != INVALID_INDEX;
	}

	constexpr size_t index_of( const Key& rKey ) const noexcept
	{
		return m_Ops.index_of( rKey );
	}

	constexpr size_t count( const Key& rKey ) const noexcept
	{
		return contains( rKey ) ? 1u : 0u;
	}

	constexpr size_t size( void ) const noexcept
	{
		return N;
	}

	constexpr bool empty( void ) const noexcept
	{
		return N == 0;
	}

	constexpr const Key *data( void ) const noexcept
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
		static constexpr const Key& key( const Key& rKey ) noexcept
		{
			return rKey;
		}
	};

	using Ops = SIRFrozenHashTableOps<Key, Key, N, Policy, KeyAccess, COMPACT>;

	constexpr explicit SIRFrozenHashSet( const Ops& rOps ) noexcept
		: m_Ops( rOps )
	{
	}

	Ops m_Ops;
};

#endif // __SIR_FROZENHASHSET_H__
