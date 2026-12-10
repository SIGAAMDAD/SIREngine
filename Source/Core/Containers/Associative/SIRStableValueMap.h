// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_STABLEVALUEMAP_H__
#define __SIR_STABLEVALUEMAP_H__

#include <Core/Hashing/SIRTypedHash.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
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
	bool allocate_value( Slot *pValue, Args&&...args )
	{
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

		~ValueFactory() noexcept
		{
			if ( bAllocated ) {
				( void )rOwner.release_value( value );
			}
		}

		template <size_t... I>
		bool construct( Slot *pValue, std::index_sequence<I...> )
		{
			const bool eResult = rOwner.allocate_value( &value, std::forward<Args>( std::get<I>( args ) )... );
			if ( eResult ) {
				*pValue = value;
				bAllocated = true;
			}
			return eResult;
		}

		bool operator()( Slot *pValue )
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

		bool operator==( const const_iterator& rOther ) const noexcept
		{
			return m_iterator == rOther.m_iterator;
		}

		bool operator!=( const const_iterator& rOther ) const noexcept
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

	explicit SIRStableValueMap( const SIRContainerAllocator *pAllocator )
		: m_values( pAllocator ),
		  m_index( pAllocator )
	{
	}

	SIRStableValueMap( const SIRStableValueMap& ) = delete;
	SIRStableValueMap& operator=( const SIRStableValueMap& ) = delete;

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
				SIR_ASSERT( bErased );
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
			SIR_ASSERT( bErased );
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
