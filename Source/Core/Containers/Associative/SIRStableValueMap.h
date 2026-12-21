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

#ifndef __SIR_STABLEVALUEMAP_H__
#define __SIR_STABLEVALUEMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>

#include <Core/Hashing/SIRTypedHash.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Associative/Ordered/SIRBTreeMap.h>
#include <Core/Containers/Sequences/SIRColony.h>
#include <tuple>

// Optional split-value storage for large or immovable payloads. The index
// contains only keys and slot IDs or addresses. The colony owns the values; index
// reallocation or leaf movement does not invalidate a live mapped pointer.
// Iteration exposes key/value reference proxies, not contiguous std::pairs.
// The default flat and B-tree map representations are unchanged.
template <typename K, typename V, typename Index, bool EXTRACT_POINTER = false, bool GENERATE_VALUE = false, bool INDEXED_SLOT = false>
class SIRStableValueMap
{
	static_assert( !INDEXED_SLOT || GENERATE_VALUE, "Indexed slots require generated insertion" );
	using Slot = std::conditional_t<INDEXED_SLOT, uint32_t, V *>;
	using ValueStorage = SIRColony<V, 64, false, INDEXED_SLOT>;

	static V *resolve_value( const ValueStorage *pStorage, Slot value ) noexcept
	{
		if constexpr ( INDEXED_SLOT ) {
			return pStorage->resolve_slot( value );
		} else {
			return value;
		}
	}

	bool release_value( Slot value ) noexcept
	{
		if constexpr ( INDEXED_SLOT ) {
			return m_values.erase_slot( value );
		} else {
			return m_values.erase( value );
		}
	}

	template <typename... Args>
	bool allocate_value( Slot *pValue, Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<V, Args&&...>::value && std::is_nothrow_destructible<V>::value,
			"Stable value factory requires nonthrowing construction and destruction" );
		if constexpr ( INDEXED_SLOT ) {
			return m_values.try_emplace_slot( pValue, std::forward<Args>( args )... );
		} else {
			return m_values.emplace( pValue, std::forward<Args>( args )... );
		}
	}

	template <typename... Args>
	struct ValueFactory
	{
		SIRStableValueMap& rOwner;
		std::tuple<Args&&...> args;
		Slot value{};
		bool bAllocated = false;

		ValueFactory( SIRStableValueMap& rInOwner, std::tuple<Args&&...>&& rArgs ) noexcept
			: rOwner( rInOwner ),
			  args( std::move( rArgs ) )
		{
		}
		ValueFactory( const ValueFactory& ) = delete;
		ValueFactory( ValueFactory&& ) = delete;
		ValueFactory& operator=( const ValueFactory& ) = delete;
		ValueFactory& operator=( ValueFactory&& ) = delete;

		~ValueFactory() noexcept
		{
			if ( bAllocated ) {
				( void )rOwner.release_value( value );
			}
		}

		template <size_t... I>
		bool construct( Slot *pValue, std::index_sequence<I...> ) noexcept
		{
			const bool eResult = rOwner.allocate_value( &value, std::forward<Args>( std::get<I>( args ) )... );
			if ( eResult ) {
				*pValue = value;
				bAllocated = true;
			}
			return eResult;
		}

		bool operator()( Slot *pValue ) noexcept
		{
			return construct( pValue, std::index_sequence_for<Args...>{} );
		}
	};

public:
	struct Reference
	{
		const K& first;
		const V& second;
	};

	struct Arrow
	{
		Reference reference;

		const Reference *operator->( void ) const noexcept
		{
			return &reference;
		}
	};

	class const_iterator
	{
	public:
		using iterator_category = std::input_iterator_tag;
		using value_type = std::pair<K, V>;
		using difference_type = ptrdiff_t;
		using reference = Reference;
		using pointer = Arrow;

		const_iterator( const const_iterator& ) = default;
		const_iterator( const_iterator&& ) = default;
		const_iterator& operator=( const const_iterator& ) = default;
		const_iterator& operator=( const_iterator&& ) = default;
		~const_iterator( void ) = default;

		explicit const_iterator( typename Index::const_iterator iterator, const ValueStorage *pStorage = nullptr ) noexcept
			: m_iterator( iterator ),
			  m_pStorage( pStorage )
		{
		}

		Reference operator*( void ) const noexcept
		{
			return { m_iterator->first, *resolve_value( m_pStorage, m_iterator->second ) };
		}

		Arrow operator->( void ) const noexcept
		{
			return { operator*() };
		}

		const_iterator& operator++( void ) noexcept
		{
			++m_iterator;
			return *this;
		}

		const_iterator operator++( int ) noexcept
		{
			const_iterator old( *this );
			++*this;
			return old;
		}

		constexpr bool operator==( const const_iterator& rOther ) const noexcept
		{
			return m_iterator == rOther.m_iterator;
		}

		constexpr bool operator!=( const const_iterator& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		typename Index::const_iterator m_iterator;
		const ValueStorage *m_pStorage;
	};

	using iterator = const_iterator;
	using key_type = K;
	using mapped_type = V;
	using size_type = uint32_t;

	explicit SIRStableValueMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() )
		: m_values( pAllocator ),
		  m_index( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = std::is_nothrow_copy_constructible<K>::value && SIRLifetimeCopyTraits<V>::CAN_COPY && std::is_nothrow_move_constructible<V>::value && Index::CAN_FALLIBLE_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRStableValueMap, CAN_FALLIBLE_COPY>::Type;

	SIRStableValueMap( CopyArgument rOther )
		: SIRStableValueMap( rOther.m_index.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRStableValueMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRStableValueMap( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRStableValueMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRStableValueMap *pDestination, const SIRStableValueMap& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRStableValueMap( rSource.m_index.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRStableValueMap();
		return false;
	}

	bool try_copy_from( const SIRStableValueMap& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Stable values cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRStableValueMap replacement( m_index.get_allocator() );
		if ( !replacement.m_index.try_copy_from( rOther.m_index ) ) {
			return false;
		}
		replacement.m_index.clear();
		for ( const Reference rEntry : rOther ) {
			alignas( V ) unsigned char szValue[sizeof( V )];
			V *pValue = reinterpret_cast<V *>( szValue );
			if ( !SIRLifetimeCopyTraits<V>::try_construct( pValue, rEntry.second ) ) {
				return false;
			}
			const bool bInserted = replacement.try_emplace( rEntry.first, std::move( *pValue ) );
			pValue->~V();
			if ( !bInserted ) {
				return false;
			}
		}
		*this = std::move( replacement );
		return true;
	}

	SIRStableValueMap( SIRStableValueMap&& rOther ) noexcept( std::is_nothrow_move_constructible<Index>::value ) = default;
	SIRStableValueMap& operator=( SIRStableValueMap&& rOther ) noexcept( std::is_nothrow_move_assignable<Index>::value ) = default;
	~SIRStableValueMap( void ) noexcept = default;


	uint32_t size( void ) const noexcept
	{
		return m_index.size();
	}

	bool empty( void ) const noexcept
	{
		return m_index.empty();
	}

	const_iterator begin( void ) const noexcept
	{
		return const_iterator( m_index.begin(), &m_values );
	}

	const_iterator end( void ) const noexcept
	{
		return const_iterator( m_index.end(), &m_values );
	}

	V *find( const K& rKey )
	{
		Slot *pValue = m_index.find( rKey );
		return pValue == nullptr ? nullptr : resolve_value( &m_values, *pValue );
	}

	const V *find( const K& rKey ) const
	{
		const Slot *pValue = m_index.find( rKey );
		return pValue == nullptr ? nullptr : resolve_value( &m_values, *pValue );
	}

	bool contains( const K& rKey ) const
	{
		return m_index.contains( rKey );
	}

	V& at( const K& rKey )
	{
		V *pValue = find( rKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRStableValueMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	const V& at( const K& rKey ) const
	{
		const V *pValue = find( rKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRStableValueMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	V get_or( const K& rKey, const V& rFallback ) const
	{
		const V *pValue = find( rKey );
		return pValue != nullptr ? *pValue : rFallback;
	}

	V& operator[]( const K& rKey )
	{
		V *pValue = nullptr;
		const bool bResult = try_get_or_insert( rKey, &pValue );
		if ( !bResult ) {
			SIR_ASSERT( bResult && "SIRStableValueMap::operator[]: insertion failed" );
			std::abort();
		}
		return *pValue;
	}

	bool insert_or_assign( const K& rKey, const V& rValue )
	{
		V *pValue = find( rKey );
		if ( pValue != nullptr ) {
			*pValue = rValue;
			return true;
		}
		return try_emplace( rKey, rValue );
	}

	using value_type = std::pair<K, V>;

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
		return contains( rKey ) ? 1u : 0u;
	}

	template <typename... Args>
	bool try_emplace( const K& rKey, Args&&...rArgs ) noexcept
	{
		static_assert( std::is_nothrow_constructible<V, Args&&...>::value && std::is_nothrow_destructible<V>::value,
			"Stable insertion requires nonthrowing value construction and destruction" );
		if constexpr ( GENERATE_VALUE ) {
			ValueFactory<Args...> factory{ *this, std::forward_as_tuple( std::forward<Args>( rArgs )... ) };
			const bool bResult = m_index.try_insert_generated( rKey, factory );
			if ( bResult ) {
				factory.bAllocated = false;
			}
			return bResult;
		} else {
			static_assert( noexcept( m_index.contains( rKey ) ), "Recoverable stable insertion requires nonthrowing lookup" );
			if ( m_index.contains( rKey ) ) {
				return false;
			}
			V *pValue = nullptr;
			if ( !m_values.emplace( &pValue, std::forward<Args>( rArgs )... ) ) {
				return false;
			}
			if ( !m_index.try_emplace( rKey, pValue ) ) {
				( void )m_values.erase( pValue );
				return false;
			}
			return true;
		}
	}

	bool try_get_or_insert( const K& rKey, V **ppValue ) noexcept
	{
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_destructible<K>::value, "Key staging must be nonthrowing" );
		if ( ppValue == nullptr ) {
			return false;
		}
		*ppValue = find( rKey );
		if ( *ppValue != nullptr ) {
			return true;
		}
		const K key( rKey );
		if ( !try_emplace( key ) ) {
			return false;
		}
		*ppValue = find( key );
		return *ppValue != nullptr;
	}

	// Insertion rejects an existing key. No slot is allocated until uniqueness
	// has been checked. On index allocation failure, the unpublished value is
	// immediately destroyed; no existing value moves.
	template <typename... Args>
	bool emplace( const K& rKey, Args&&...args )
	{
		if constexpr ( GENERATE_VALUE ) {
			ValueFactory<Args...> factory{ *this, std::forward_as_tuple( std::forward<Args>( args )... ) };
			const bool eResult = m_index.try_insert_generated( rKey, factory );
			if ( eResult ) {
				factory.bAllocated = false;
			}
			return eResult;
		} else {
			if ( m_index.contains( rKey ) ) {
				return false;
			}
			V *pValue = nullptr;
			bool eResult = m_values.emplace( &pValue, std::forward<Args>( args )... );
			if ( !eResult ) {
				return eResult;
			}
			eResult = m_index.insert( rKey, pValue );
			if ( !eResult ) {
				const bool bErased = m_values.erase( pValue );
				SIR_ASSERT( ( bErased ) && "SIRStableValueMap::emplace: bErased" );
				( void )bErased;
			}
			return eResult;
		}
	}

	bool insert( const K& rKey, const V& rValue )
	{
		return emplace( rKey, rValue );
	}

	bool erase( const K& rKey )
	{
		Slot pValue{};
		if constexpr ( INDEXED_SLOT ) {
			if ( !m_index.erase_scalar( rKey, &pValue ) ) {
				return false;
			}
		} else if constexpr ( EXTRACT_POINTER ) {
			if ( !m_index.erase_pointer( rKey, &pValue ) ) {
				return false;
			}
		} else {
			pValue = find( rKey );
			if ( pValue == nullptr ) {
				return false;
			}
			const bool bErased = m_index.erase( rKey );
			SIR_ASSERT( ( bErased ) && "SIRStableValueMap::erase: bErased" );
			( void )bErased;
		}
		return release_value( pValue );
	}

	void clear( void ) noexcept
	{
		m_index.clear();
		m_values.clear();
	}

private:
	ValueStorage m_values;
	Index m_index;
};

template <typename K, typename V, typename Less = std::less<K>, auto nLeafSize = 32>
using SIRStableBTreeMap = SIRStableValueMap<K, V, SIRBTreeMap<K, uint32_t, Less, nLeafSize>, true, true, true>;

template <typename K, typename V, typename Hash = SIRTypedHash<K>, typename Equal = std::equal_to<K>>
using SIRSplitValueHashMap = SIRStableValueMap<K, V, SIRFlatHashMap<K, uint32_t, Hash, Equal>, true, true, true>;

#endif // __SIR_STABLEVALUEMAP_H__
