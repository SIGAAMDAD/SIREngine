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

#ifndef __SIR_FROZENHASHTABLEOPS_H__
#define __SIR_FROZENHASHTABLEOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRPerfectHash.h>

// Native aggregate input makes C++17 reference-NTTP construction possible
// without an allocator or default construction of any nonempty entry.
template <typename Entry, size_t N>
struct SIRFrozenHashInput
{
	Entry entries[N];

	constexpr const Entry *data( void ) const noexcept
	{
		return entries;
	}
};

template <typename Entry>
struct SIRFrozenHashInput<Entry, 0>
{
	constexpr const Entry *data( void ) const noexcept
	{
		return nullptr;
	}
};

// Shared immutable storage and lookup. Each input instantiation owns one
// static constexpr copy and one verified layout. Container copies are cheap
// handles to that storage; no runtime builder or mutable array is exposed.
template <typename Key, typename Entry, size_t N, typename Policy, typename Access, bool COMPACT>
class SIRFrozenHashTableOps final
{
public:
	static_assert( std::is_trivially_copyable<Entry>::value && std::is_nothrow_copy_constructible<Entry>::value,
		"Frozen entries must be nonthrowing, trivially copyable literal data" );
	constexpr SIRFrozenHashTableOps( const SIRFrozenHashTableOps& ) noexcept = default;
	constexpr SIRFrozenHashTableOps( SIRFrozenHashTableOps&& ) noexcept = default;
	SIRFrozenHashTableOps& operator=( const SIRFrozenHashTableOps& ) = delete;
	SIRFrozenHashTableOps& operator=( SIRFrozenHashTableOps&& ) = delete;
	~SIRFrozenHashTableOps( void ) = default;

	using input_type = SIRFrozenHashInput<Entry, N>;
	using hash_type = SIRPerfectHash<Key, N, Policy, COMPACT>;
	using index_type = typename hash_type::index_type;
	using layout_type = typename hash_type::Layout;
	static constexpr size_t INVALID_INDEX = SIZE_MAX;

	template <size_t M>
	static constexpr input_type make_input( const Entry ( &rEntries )[M] ) noexcept
	{
		static_assert( M == N, "Frozen hash input size does not match the declared extent" );
		return copy_input( rEntries, std::make_index_sequence<M>{} );
	}

	static constexpr input_type make_input( void ) noexcept
	{
		static_assert( N == 0, "Nonempty frozen hash input requires entries" );
		return {};
	}

	template <const input_type& rEntries>
	static constexpr SIRFrozenHashTableOps make( void ) noexcept
	{
		using Built = Build<rEntries>;
		static_assert( Built::RESULT.eStatus != SIRPerfectHashStatus::DuplicateKey, "Frozen hash input contains duplicate keys" );
		static_assert(
			Built::RESULT.eStatus != SIRPerfectHashStatus::SearchExhausted, "Compile-time perfect hash search exhausted; revise the key policy or layout" );
		static_assert( Built::verify(), "Frozen perfect hash layout failed verification" );
		return SIRFrozenHashTableOps( Built::INPUT.data(), &Built::Storage::LAYOUT );
	}

	constexpr size_t index_of( const Key& rKey ) const noexcept
	{
		if constexpr ( N == 0 ) {
			return INVALID_INDEX;
		} else {
			const index_type iIndex = hash_type::candidate( *m_pLayout, rKey );
			if ( iIndex == hash_type::INVALID ) {
				return INVALID_INDEX;
			}
			return Policy::equal( Access::key( m_pEntries[iIndex] ), rKey ) ? static_cast<size_t>( iIndex ) : INVALID_INDEX;
		}
	}

	constexpr const Entry *find_entry( const Key& rKey ) const noexcept
	{
		const size_t iIndex = index_of( rKey );
		return iIndex == INVALID_INDEX ? nullptr : m_pEntries + iIndex;
	}

	constexpr const Entry *data( void ) const noexcept
	{
		return m_pEntries;
	}

	constexpr const Entry *end( void ) const noexcept
	{
		if constexpr ( N == 0 ) {
			return nullptr;
		}
		return m_pEntries + N;
	}

	constexpr SIRPerfectHashStrategy strategy( void ) const noexcept
	{
		return m_pLayout->eStrategy;
	}

	// Bytes of the selected index/displacement planes, excluding descriptor,
	// input entries and the two-pointer handle. Shared by every handle copy.
	constexpr size_t metadata_bytes( void ) const noexcept
	{
		size_t nBytes = 0;
		if ( m_pLayout->pIndices != nullptr ) {
			nBytes = sizeof( index_type ) * ( strategy() == SIRPerfectHashStrategy::Direct ? N : hash_type::SLOTS );
		}
		if ( m_pLayout->pDisplacements != nullptr ) {
			nBytes += sizeof( uint32_t ) * hash_type::BUCKETS;
		}
		return nBytes;
	}

	static constexpr size_t descriptor_bytes( void ) noexcept
	{
		return sizeof( layout_type );
	}

private:
	template <size_t M, size_t... I>
	static constexpr input_type copy_input( const Entry ( &rEntries )[M], std::index_sequence<I...> ) noexcept
	{
		return input_type{ { rEntries[I]... } };
	}

	template <const input_type& rEntries>
	class Build final
	{
	public:
		// This copy forces the complete input, including map values, to be a
		// constant expression even for empty and singleton hash layouts.
		inline static constexpr input_type INPUT = rEntries;
		inline static constexpr typename hash_type::BuildResult RESULT = hash_type::template build<Access, input_type, INPUT>();
		using Storage = typename hash_type::template Storage<RESULT>;

		static constexpr bool verify( void ) noexcept
		{
			if constexpr ( RESULT.eStatus != SIRPerfectHashStatus::Success ) {
				return false;
			} else if constexpr ( N != 0 ) {
				for ( size_t i = 0; i < N; ++i ) {
					const Key& rKey = Access::key( INPUT.data()[i] );
					// Also require a constexpr seeded hash for singleton inputs.
					static_cast<void>( Policy::hash( rKey, Storage::LAYOUT.nSeed ) );
					if ( hash_type::candidate( Storage::LAYOUT, rKey ) != i || !Policy::equal( rKey, rKey ) ) {
						return false;
					}
				}
			}
			return true;
		}
	};

	constexpr SIRFrozenHashTableOps( const Entry *pEntries, const layout_type *pLayout ) noexcept
		: m_pEntries( pEntries ),
		  m_pLayout( pLayout )
	{
	}

	const Entry *const m_pEntries;
	const layout_type *const m_pLayout;
};

#endif // __SIR_FROZENHASHTABLEOPS_H__
