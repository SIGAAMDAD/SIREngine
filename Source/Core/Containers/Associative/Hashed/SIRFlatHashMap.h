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

#ifndef __SIR_FLATHASHMAP_H__
#define __SIR_FLATHASHMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>

#include <Core/Base/SIRBitOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIMD/SIRSIMD.h>


#include <Core/Memory/Storage/SIRRawStorage.h>

#include <iterator>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

#include <Core/Hashing/SIRTypedHash.h>

#include <Core/Base/SIRAssertCore.h>

#include <functional>
#include <new>
#include <type_traits>
#include <utility>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRHashProbe.h>
#include <Core/Containers/Detail/SIRFlatHashStorage.h>

// Fingerprinted SIMD probing is the default for byte controls; compact four-bit controls
// use three fingerprint bits. Callers may explicitly choose either policy.
template <
	typename K,
	typename V,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	bool bCompactControl = false,
	bool bGroupProbe = !bCompactControl,
	uint32_t nInlineCapacity = 0,
	SIRHashMixPolicy eMix = SIRHashMixPolicy::WidthAdaptive,
	SIRHashProbePolicy eProbe = SIRHashProbePolicy::Linear>
class SIRFlatHashMap
{
public:
	using size_type = uint32_t;
	using key_type = K;
	using mapped_type = V;
	using value_type = std::pair<K, V>;
	using difference_type = ptrdiff_t;
	using reference = const value_type&;
	using const_reference = const value_type&;
	using pointer = const value_type *;
	using const_pointer = const value_type *;

	explicit SIRFlatHashMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator(), Hash hash = Hash(), Equal equal = Equal() )
		: m_table( pAllocator, std::move( hash ), std::move( equal ) )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<value_type>::CAN_COPY && std::is_nothrow_copy_constructible<Hash>::value && std::is_nothrow_copy_constructible<Equal>::value && std::is_nothrow_move_constructible<Hash>::value && std::is_nothrow_move_constructible<Equal>::value && std::is_nothrow_move_assignable<Hash>::value && std::is_nothrow_move_assignable<Equal>::value;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRFlatHashMap, CAN_FALLIBLE_COPY>::Type;

	SIRFlatHashMap( CopyArgument rOther ) : m_table( rOther.m_table ) {}
	SIRFlatHashMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator ) : m_table( rOther.m_table, pAllocator ) {}
	SIRFlatHashMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	SIRFlatHashMap( SIRFlatHashMap&& rOther ) noexcept( std::is_nothrow_move_constructible<Hash>::value && std::is_nothrow_move_constructible<Equal>::value )
		: m_table( std::move( rOther.m_table ) ), m_pIterationState( std::exchange( rOther.m_pIterationState, nullptr ) )
	{}

	SIRFlatHashMap& operator=( SIRFlatHashMap&& rOther ) noexcept( std::is_nothrow_move_assignable<Hash>::value && std::is_nothrow_move_assignable<Equal>::value )
	{
		if ( this != &rOther ) {
			 release_iteration_state( m_pIterationState );
			m_pIterationState = std::exchange( rOther.m_pIterationState, nullptr );
			m_table = std::move( rOther.m_table );
		}
		return *this;
	}

	~SIRFlatHashMap( void ) noexcept
	{
		release_iteration_state( m_pIterationState );
	}

	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_table.m_pAllocator;
	}

	bool try_copy_from( const SIRFlatHashMap& rOther ) noexcept
	{
		if ( !m_table.try_copy_from( rOther.m_table ) ) {
			return false;
		}
		invalidate_sparse_iteration();
		return true;
	}

	static bool try_clone_construct( SIRFlatHashMap *pDestination, const SIRFlatHashMap& rSource ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Table cannot be cloned" );
		::new ( static_cast<void *>( pDestination ) ) SIRFlatHashMap( rSource.get_allocator(), rSource.m_table.m_hash, rSource.m_table.m_equal );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRFlatHashMap();
		return false;
	}


	constexpr SIR_FORCEINLINE size_type size( void ) const noexcept
	{
		return m_table.size();
	}

	constexpr SIR_FORCEINLINE size_type capacity( void ) const noexcept
	{
		return m_table.capacity();
	}

	constexpr SIR_FORCEINLINE bool empty( void ) const noexcept
	{
		return m_table.empty();
	}

	SIR_FORCEINLINE constexpr float load_factor( void ) const noexcept
	{
		return m_table.load_factor();
	}

	SIR_FORCEINLINE bool contains( const K& rKey ) const noexcept
	{
		return m_table.contains( rKey );
	}

	SIR_FORCEINLINE size_type count( const K& rKey ) const noexcept
	{
		return contains( rKey ) ? 1 : 0;
	}

	SIR_FORCEINLINE size_t mixed_hash( const K& rKey ) const noexcept
	{
		return m_table.mixed_hash( rKey );
	}

	SIR_FORCEINLINE void clear( void ) noexcept
	{
		m_table.clear();
		invalidate_sparse_iteration();
	}

	SIR_FORCEINLINE bool reserve( size_type nElements ) noexcept
	{
		const size_type nPrevious = m_table.capacity();
		const bool bResult = m_table.reserve( nElements );
		if ( bResult && nPrevious != m_table.capacity() ) {
			invalidate_sparse_iteration();
		}
		return bResult;
	}

	SIR_FORCEINLINE bool shrink_to_fit( void ) noexcept
	{
		const bool bResult = m_table.shrink_to_fit();
		if ( bResult ) {
			invalidate_sparse_iteration();
		}
		return bResult;
	}

	// Keys are immutable through iterators to preserve the table's hash invariants.
	// Mutable mapped values remain available through find().
	class const_iterator
	{
	public:
		using value_type = std::pair<K, V>;
		using difference_type = ptrdiff_t;
		using pointer = const value_type *;
		using reference = const value_type&;
		using iterator_category = std::forward_iterator_tag;

		const_iterator( void ) noexcept = default;

		const_iterator( const const_iterator& ) noexcept = default;
		const_iterator( const_iterator&& ) noexcept = default;
		const_iterator& operator=( const const_iterator& ) noexcept = default;
		const_iterator& operator=( const_iterator&& ) noexcept = default;
		~const_iterator( void ) = default;

		const_iterator( const SIRFlatHashMap *pOwner, size_type iSlot ) noexcept
			: m_pOwner( pOwner ),
			  m_iSlot( iSlot )
		{
			m_bPrepared = pOwner != nullptr && pOwner->m_pIterationState != nullptr && pOwner->m_pIterationState->bPrepared;
			if ( m_bPrepared ) {
				const IterationState *pState = pOwner->m_pIterationState;
				m_iPreparedIndex = iSlot == 0 ? 0 : pState->nCount;
				m_iSlot = m_iPreparedIndex < pState->nCount ? pState->pSlots[m_iPreparedIndex] : pOwner->m_table.m_nCapacity;
				return;
			}
			skip_vacant();
		}

		SIR_FORCEINLINE reference operator*( void ) const
		{
			SIR_ASSERT(
				( m_pOwner != nullptr && m_iSlot < m_pOwner->m_table.m_nCapacity ) &&
				"SIRFlatHashMap::operator*: m_pOwner != nullptr && m_iSlot < m_pOwner->m_table.m_nCapacity" );
			return m_pOwner->m_table.m_pEntries[m_iSlot];
		}

		SIR_FORCEINLINE pointer operator->( void ) const noexcept
		{
			return &operator*();
		}

		const_iterator& operator++( void ) noexcept
		{
			if ( m_bPrepared ) {
				++m_iPreparedIndex;
				const IterationState *pState = m_pOwner->m_pIterationState;
				m_iSlot = m_iPreparedIndex < pState->nCount ? pState->pSlots[m_iPreparedIndex] : m_pOwner->m_table.m_nCapacity;
			} else {
				++m_iSlot;
				skip_vacant();
			}
			return *this;
		}

		SIR_FORCEINLINE const_iterator operator++( int ) noexcept
		{
			const_iterator old( *this );
			++*this;
			return old;
		}

		SIR_FORCEINLINE constexpr bool operator==( const const_iterator& rOther ) const noexcept
		{
			return m_pOwner == rOther.m_pOwner && m_iSlot == rOther.m_iSlot;
		}

		SIR_FORCEINLINE constexpr bool operator!=( const const_iterator& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		const SIRFlatHashMap *m_pOwner = nullptr;
		size_type m_iSlot = 0;
		SIRHashProbe::IterationMask m_mask;
		bool m_bPrepared = false;
		size_type m_iPreparedIndex = 0;

		SIR_FORCEINLINE void skip_vacant( void ) noexcept
		{
			if ( m_pOwner != nullptr ) {
				SIRHashProbe::skip_vacant<bCompactControl, bGroupProbe>( m_pOwner->m_table.m_pControl, m_pOwner->m_table.m_nCapacity, m_iSlot, m_mask );
			}
		}
	};

	using iterator = const_iterator;

	SIR_FORCEINLINE iterator begin( void ) noexcept
	{
		return { this, 0 };
	}

	SIR_FORCEINLINE iterator end( void ) noexcept
	{
		return { this, m_table.m_nCapacity };
	}

	SIR_FORCEINLINE const_iterator begin( void ) const noexcept
	{
		return { this, 0 };
	}

	SIR_FORCEINLINE const_iterator end( void ) const noexcept
	{
		return { this, m_table.m_nCapacity };
	}

	SIR_FORCEINLINE const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	SIR_FORCEINLINE const_iterator cend( void ) const noexcept
	{
		return end();
	}

	// Optional read-mostly snapshot of live slot indices. Invalidated by writes.
	// This avoids repeatedly scanning empty buckets when the table is mostly vacant.
	bool try_prepare_sparse_iteration( void ) noexcept
	{
		SIRRawStorage::Layout layout{};
		if ( !SIRRawStorage::appendPlane<size_type>( sizeof( IterationState ), m_table.m_nSize, layout ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( m_table.m_pAllocator, layout.nBytes, alignof( IterationState ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}

		size_type *pSlots = reinterpret_cast<size_type *>( static_cast<uint8_t *>( pMemory ) + layout.nOffset );
		IterationState *pCandidate = ::new ( pMemory ) IterationState{ layout.nBytes, pSlots, m_table.m_nSize, true };
		size_type iWrite = 0;
		for ( size_type iBase = 0; iBase < m_table.m_nCapacity; iBase += 32 ) {
			const size_type nValid = m_table.m_nCapacity - iBase < 32 ? m_table.m_nCapacity - iBase : 32;
			size_type nLive = SIRHashProbe::occupied_mask<bCompactControl, bGroupProbe>( m_table.m_pControl, iBase, nValid );
			while ( nLive != 0 ) {
				if ( iWrite >= m_table.m_nSize ) {
					release_iteration_state( pCandidate );
					return false;
				}
				::new ( pSlots + iWrite ) size_type( iBase + SIRBitOps::firstBit( nLive ) );
				++iWrite;
				nLive &= nLive - 1;
			}
		}
		if ( iWrite != m_table.m_nSize ) {
			release_iteration_state( pCandidate );
			return false;
		}

		IterationState *pPrevious = m_pIterationState;
		m_pIterationState = pCandidate;
		release_iteration_state( pPrevious );
		return true;
	}

	SIR_FORCEINLINE constexpr void invalidate_sparse_iteration( void ) noexcept
	{
		if ( m_pIterationState != nullptr ) {
			m_pIterationState->bPrepared = false;
		}
	}

	// Cold, before any allocation. The descriptor outlives the map.
	bool bind_allocator( const SIRContainerAllocator& rAllocator ) noexcept
	{
		if ( m_table.m_nCapacity != 0 || m_pIterationState != nullptr || !SIRRawStorage::isValidAllocator( &rAllocator ) ) {
			return false;
		}
		m_table.m_pAllocator = &rAllocator;
		return true;
	}

	SIR_FORCEINLINE constexpr size_type deleted_count( void ) const noexcept
	{
		return m_table.m_nDeleted;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		SIRContainerFootprint footprint = m_table.footprint();
		footprint.nLiveDomainBytes += m_pIterationState == nullptr ? 0 : m_pIterationState->nBytes;
		return footprint;
	}

	// Explicitly reclaim oversized tables after removals. A failed rehash
	// preserves the original table and all live values.
	SIR_FORCEINLINE bool insert( const K& key, const V& value, bool *pInserted = nullptr )
	{
		return insert_internal( key, value, pInserted );
	}

	SIR_FORCEINLINE bool insert( K&& key, V&& value, bool *pInserted = nullptr )
	{
		return insert_internal( std::move( key ), std::move( value ), pInserted );
	}

	template <typename KeyArg, typename ValueArg>
	SIR_FORCEINLINE bool emplace( KeyArg&& key, ValueArg&& value, bool *pInserted = nullptr )
	{
		return insert_internal( std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), pInserted );
	}

	// Factory runs only for a missing key; its caller owns rollback.
	template <typename Factory>
	bool try_insert_generated( const K& rKey, Factory& rFactory ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value,
			"Insertion requires nonthrowing copies" );
		static_assert( std::is_nothrow_move_constructible<K>::value && std::is_nothrow_move_constructible<V>::value,
			"Aliased insertion requires nonthrowing moves" );
		static_assert( std::is_nothrow_move_constructible<Pair>::value || std::is_nothrow_copy_constructible<Pair>::value,
			"Rehash relocation must be nonthrowing" );
		static_assert( std::is_nothrow_destructible<Pair>::value,
			"Destruction must be nonthrowing" );
		static_assert( std::is_nothrow_invocable_r<bool, Factory&, V *>::value,
			"Generated insertion requires a nonthrowing factory" );
		static_assert( std::is_scalar<V>::value, "Generated insertion requires a scalar-valued index" );
		return insert_internal<true>( rKey, rFactory, nullptr );
	}

	// Resolve or insert in one probe; returned pointer follows ordinary find invalidation rules.
	bool try_insert_or_find( const K& key, const V& value, V **ppValue, bool *pInserted = nullptr ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value,
			"Insertion requires nonthrowing copies" );
		static_assert( std::is_nothrow_move_constructible<K>::value && std::is_nothrow_move_constructible<V>::value,
			"Aliased insertion requires nonthrowing moves" );
		static_assert( std::is_nothrow_move_constructible<Pair>::value || std::is_nothrow_copy_constructible<Pair>::value,
			"Rehash relocation must be nonthrowing" );
		static_assert( std::is_nothrow_destructible<Pair>::value,
			"Destruction must be nonthrowing" );
		if ( ppValue == nullptr ) {
			return false;
		}
		*ppValue = nullptr;
		return insert_internal( key, value, pInserted, ppValue );
	}

	// Assign an existing value or insert with the same probe. The prepared
	// variant refuses rebuilds (including tombstone maintenance).
	SIR_FORCEINLINE bool insert_or_assign( const K& rKey, const V& rValue )
	{
		return insert_internal_mixed<false, true, false>( rKey, rValue, mixed_hash( rKey ), { nullptr, nullptr } );
	}

	// Insert only into existing capacity; no allocation or maintenance.
	SIR_FORCEINLINE bool try_insert_reserved( const K& rKey, const V& rValue, bool *pInserted = nullptr ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value,
			"Prepared insertion requires nonthrowing copies" );
		return insert_internal_mixed<false, false, true>( rKey, rValue, mixed_hash( rKey ), { pInserted, nullptr } );
	}

	SIR_FORCEINLINE bool try_insert_reserved_mixed( const K& rKey, const V& rValue, size_t nMixed, bool *pInserted = nullptr ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value,
			"Prepared insertion requires nonthrowing copies" );
		return insert_internal_mixed<false, false, true>( rKey, rValue, nMixed, { pInserted, nullptr } );
	}

	// For tombstone-free, bounded linear tables. Relocates entries, so no
	// pointer or iterator may survive the operation.
	bool erase_backshift_mixed( const K& rKey, size_t nMixed ) noexcept
	{
		static_assert( !bCompactControl && eProbe == SIRHashProbePolicy::Linear, "Linear byte controls required" );
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value, "Nonthrowing copies required" );
		if ( m_table.m_nDeleted != 0 || m_table.m_nCapacity == 0 ) {
			return false;
		}
		size_type iHole = m_table.locate_mixed( rKey, nMixed );
		if ( iHole == std::numeric_limits<size_type>::max() ) {
			return false;
		}
		const size_type nMask = m_table.m_nCapacity - 1;
		m_table.m_pEntries[iHole].~Pair();
		size_type iScan = ( iHole + 1 ) & nMask;
		while ( m_table.m_pControl[iScan] != SIRHashProbe::EMPTY ) {
			const size_type iHome = ( size_type )mixed_hash( m_table.m_pEntries[iScan].first ) & nMask;
			if ( ( ( iScan - iHome ) & nMask ) > ( ( iHole - iHome ) & nMask ) ) {
				new ( m_table.m_pEntries + iHole ) Pair( m_table.m_pEntries[iScan].first, m_table.m_pEntries[iScan].second );
				m_table.m_pEntries[iScan].~Pair();
				SIRHashProbe::publish_control<false>( m_table.m_pControl, iHole, m_table.m_nCapacity, m_table.m_pControl[iScan] );
				iHole = iScan;
			}
			iScan = ( iScan + 1 ) & nMask;
		}
		SIRHashProbe::publish_control<false>( m_table.m_pControl, iHole, m_table.m_nCapacity, SIRHashProbe::EMPTY );
		--m_table.m_nSize;
		invalidate_sparse_iteration();
		return true;
	}

	SIR_FORCEINLINE bool try_insert_or_assign_prepared( const K& rKey, const V& rValue ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value && std::is_nothrow_copy_assignable<V>::value,
			"Prepared assignment requires nonthrowing construction and assignment" );
		return insert_internal_mixed<false, true, true>( rKey, rValue, mixed_hash( rKey ), { nullptr, nullptr } );
	}

	SIR_FORCEINLINE constexpr V *find( const K& key )
	{
		size_type iIndex = m_table.locate( key );
		return iIndex == std::numeric_limits<size_type>::max() ? nullptr : &m_table.m_pEntries[iIndex].second;
	}

	SIR_FORCEINLINE constexpr const V *find( const K& key ) const
	{
		size_type iIndex = m_table.locate( key );
		return iIndex == std::numeric_limits<size_type>::max() ? nullptr : &m_table.m_pEntries[iIndex].second;
	}

	V& at( const K& rKey )
	{
		V *pValue = find( rKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRFlatHashMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	const V& at( const K& rKey ) const
	{
		const V *pValue = find( rKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRFlatHashMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	V get_or( const K& rKey, const V& rFallback ) const
	{
		const V *pValue = find( rKey );
		return pValue != nullptr ? *pValue : rFallback;
	}

	bool try_get_or_insert( const K& rKey, V **ppValue ) noexcept
	{
		return try_emplace_mapped<false>( rKey, ppValue );
	}

	bool try_get_or_insert( K&& rKey, V **ppValue ) noexcept
	{
		return try_emplace_mapped<false>( std::move( rKey ), ppValue );
	}

	template <typename... Args>
	bool try_emplace( const K& rKey, Args&&...rArgs ) noexcept
	{
		V *pValue = nullptr;
		return try_emplace_mapped<true>( rKey, &pValue, std::forward<Args>( rArgs )... );
	}

	template <typename... Args>
	bool try_emplace( K&& rKey, Args&&...rArgs ) noexcept
	{
		V *pValue = nullptr;
		return try_emplace_mapped<true>( std::move( rKey ), &pValue, std::forward<Args>( rArgs )... );
	}

	V& operator[]( const K& rKey )
	{
		V *pValue = nullptr;
		const bool bInserted = try_get_or_insert( rKey, &pValue );
		if ( !bInserted ) {
			SIR_ASSERT( bInserted && "SIRFlatHashMap::operator[]: insertion failed" );
			std::abort();
		}
		return *pValue;
	}

	V& operator[]( K&& rKey )
	{
		V *pValue = nullptr;
		const bool bInserted = try_get_or_insert( std::move( rKey ), &pValue );
		if ( !bInserted ) {
			SIR_ASSERT( bInserted && "SIRFlatHashMap::operator[]: insertion failed" );
			std::abort();
		}
		return *pValue;
	}

	// Cached mixed hashes are valid for the same key, hash functor and mixing policy.
	// Capacity changes do not invalidate the hash. Supplying another key's hash is invalid.
	SIR_FORCEINLINE const V *find_mixed( const K& key, size_t nMixed ) const
	{
		const size_type iIndex = m_table.m_nCapacity == 0 ? std::numeric_limits<size_type>::max() : m_table.locate_mixed( key, nMixed );
		return iIndex == std::numeric_limits<size_type>::max() ? nullptr : &m_table.m_pEntries[iIndex].second;
	}

	SIR_FORCEINLINE V *find_mixed( const K& key, size_t nMixed )
	{
		const size_type iIndex = m_table.m_nCapacity == 0 ? std::numeric_limits<size_type>::max() : m_table.locate_mixed( key, nMixed );
		return iIndex == std::numeric_limits<size_type>::max() ? nullptr : &m_table.m_pEntries[iIndex].second;
	}

	SIR_FORCEINLINE bool try_insert_mixed( const K& key, const V& value, size_t nMixed, bool *pInserted = nullptr ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value,
			"Insertion requires nonthrowing copies" );
		static_assert( std::is_nothrow_move_constructible<K>::value && std::is_nothrow_move_constructible<V>::value,
			"Aliased insertion requires nonthrowing moves" );
		static_assert( std::is_nothrow_move_constructible<Pair>::value || std::is_nothrow_copy_constructible<Pair>::value,
			"Rehash relocation must be nonthrowing" );
		static_assert( std::is_nothrow_destructible<Pair>::value,
			"Destruction must be nonthrowing" );
		return insert_internal_mixed<false>( key, value, nMixed, { pInserted, nullptr } );
	}

	SIR_FORCEINLINE bool erase_mixed( const K& key, size_t nMixed )
	{
		return erase_at<false>(
			m_table.m_nCapacity == 0 ? std::numeric_limits<size_type>::max() : m_table.template locate_mixed<true>( key, nMixed ), nullptr
		);
	}

	// Independent queries: resolve hashes and prefetch the first control group
	// ahead of the probe phase. The caller supplies disjoint input/output spans.
	// Large byte-control tables can suspend lookup chains after prefetching.
	// Resident and compact tables use the lower-overhead batched schedule.
	SIR_FORCEINLINE void find_batch_interleaved( const K *pKeys, const V **pValues, size_type nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, true>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pValues, nCount }
		);
	}

	SIR_FORCEINLINE void find_batch( const K *pKeys, const V **pValues, size_type nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, false>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pValues, nCount }
		);
	}

	// Disjoint input/output spans, stable hash and equivalence policy.
	// Adjacent equivalent queries reuse a result; no mutation during the batch.
	SIR_FORCEINLINE void find_batch_coalesced( const K *pKeys, const V **pValues, size_type nCount ) const
	{
		SIRHashProbe::locate_coalesced_batch<bCompactControl, bGroupProbe, eMix, eProbe>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pValues, nCount }
		);
	}

	// Disjoint key, mixed-hash and result spans; every hash corresponds to its key.
	SIR_FORCEINLINE void find_batch_mixed( const K *pKeys, const size_t *pMixed, const V **pValues, size_type nCount ) const
	{
		SIRHashProbe::locate_prepared_batch<bCompactControl, bGroupProbe, eProbe>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pValues, nCount }, pMixed
		);
	}

	// Bounded migration primitive for the incremental storage policy. The
	// cursor counts inspected physical slots, including tombstones. A failed
	// destination insertion leaves that source entry live and retryable.
	template <bool Reserved = false>
	bool try_migrate_to( SIRFlatHashMap& rDestination, size_type& iCursor, size_type nBudget ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_move_constructible<Pair>::value || std::is_nothrow_copy_constructible<Pair>::value,
			"Rehash relocation must be nonthrowing" );
		static_assert( std::is_nothrow_destructible<Pair>::value,
			"Destruction must be nonthrowing" );
		static_assert( ( std::is_nothrow_move_constructible<K>::value || std::is_nothrow_copy_constructible<K>::value ) &&
	( std::is_nothrow_move_constructible<V>::value || std::is_nothrow_copy_constructible<V>::value ),
			"Migration requires nonthrowing entry relocation" );
		static_assert( !std::is_copy_constructible<K>::value || !std::is_copy_constructible<V>::value ||
	( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value &&
	  std::is_nothrow_move_constructible<K>::value && std::is_nothrow_move_constructible<V>::value ),
			"Aliased migration requires nonthrowing staging" );
		if ( &rDestination == this || iCursor > m_table.m_nCapacity ) {
			return false;
		}

		const size_type iEnd = iCursor + std::min( nBudget, m_table.m_nCapacity - iCursor );
		while ( iCursor < iEnd ) {
			iCursor = m_table.next_live_slot( iCursor, iEnd );
			if ( iCursor == iEnd ) {
				break;
			}
			bool bInserted = false;
			const bool bResult = rDestination.template migrate_entry<Reserved>( m_table.m_pEntries[iCursor], &bInserted );
			if ( !bResult || !bInserted ) {
				return false;
			}
			erase_at<false>( iCursor++, nullptr );
		}
		return true;
	}

	// Exclusive maintenance on a table with no live entries. No probes until
	// the cursor reaches capacity; reset mirrored byte controls as well.
	bool try_reset_empty_range( size_type& iCursor, size_type nBudget ) noexcept
	{
		if ( m_table.m_nSize != 0 || iCursor > m_table.m_nCapacity ) {
			return false;
		}
		const size_type iEnd = iCursor + std::min( nBudget, m_table.m_nCapacity - iCursor );
		if constexpr ( !bCompactControl ) {
			if ( iCursor != iEnd ) {
				memset( m_table.m_pControl + iCursor, SIRHashProbe::EMPTY, iEnd - iCursor );
				if ( m_table.m_nCapacity >= 16 && iCursor < SIRHashProbe::MIRROR_BYTES ) {
					const size_type iMirrorEnd = std::min( iEnd, SIRHashProbe::MIRROR_BYTES );
					memset( m_table.m_pControl + m_table.m_nCapacity + iCursor, SIRHashProbe::EMPTY, iMirrorEnd - iCursor );
				}
			}
			iCursor = iEnd;
		} else {
			for ( ; iCursor < iEnd; ++iCursor ) {
				SIRHashProbe::publish_control<bCompactControl>( m_table.m_pControl, iCursor, m_table.m_nCapacity, SIRHashProbe::EMPTY );
			}
		}
		if ( iCursor == m_table.m_nCapacity ) {
			m_table.m_nDeleted = 0;
			invalidate_sparse_iteration();
		}
		return true;
	}

	SIR_FORCEINLINE constexpr bool erase( const K& key )
	{
		return erase_impl<false>( key, nullptr );
	}

	// Extract pointer-valued payloads before destroying their index entry.
	SIR_FORCEINLINE constexpr bool erase_pointer( const K& key, V *pRemoved )
	{
		static_assert( std::is_pointer<V>::value, "Pointer extraction requires pointer-valued entries" );
		return pRemoved != nullptr && erase_impl<true>( key, pRemoved );
	}

	SIR_FORCEINLINE constexpr bool erase_scalar( const K& key, V *pRemoved )
	{
		static_assert( std::is_scalar<V>::value, "Scalar extraction requires scalar-valued entries" );
		return pRemoved != nullptr && erase_impl<true>( key, pRemoved );
	}

private:
	using Storage = SIRFlatHashStorage<K, std::pair<K, V>, Hash, Equal, bCompactControl, bGroupProbe, nInlineCapacity, eMix, eProbe>;
	using InsertPosition = typename Storage::InsertPosition;
	using RehashKey = typename Storage::RehashKey;
	Storage m_table;

	struct IterationState
	{
		size_t nBytes;
		size_type *pSlots;
		size_type nCount;
		bool bPrepared;
	};

	static_assert( eProbe == SIRHashProbePolicy::Linear || bGroupProbe, "Quadratic probing requires byte fingerprints" );

	template <bool Reserved>
	SIR_FORCEINLINE constexpr bool migrate_entry( std::pair<K, V>& rEntry, bool *pInserted )
	{
		if constexpr ( Reserved ) {
			return try_insert_reserved( rEntry.first, rEntry.second, pInserted );
		} else {
			return emplace( std::move_if_noexcept( rEntry.first ), std::move_if_noexcept( rEntry.second ), pInserted );
		}
	}

	template <bool EXTRACT>
	SIR_FORCEINLINE constexpr bool erase_impl( const K& key, V *pRemoved )
	{
		return erase_at<EXTRACT>( m_table.template locate<true>( key ), pRemoved );
	}

	template <bool EXTRACT>
	bool erase_at( size_type iIndex, V *pRemoved )
	{
		if ( iIndex == std::numeric_limits<size_type>::max() ) {
			return false;
		}
		if constexpr ( EXTRACT ) {
			*pRemoved = m_table.m_pEntries[iIndex].second;
		}
		const bool bErased = m_table.erase_slot( iIndex );
		if ( bErased ) {
			invalidate_sparse_iteration();
		}
		return bErased;
	}

	using Pair = value_type;
	static_assert( !bGroupProbe || !bCompactControl, "Group probing requires byte-per-bucket control storage" );
	static_assert( SIRLifetimeOps<Pair>::CAN_RELOCATE, "Hash table growth requires copy or nothrow move" );
	static_assert( std::is_nothrow_invocable_r<size_t, Hash, const K&>::value, "Hash must be noexcept to preserve strong rehash failure guarantee" );

	IterationState *m_pIterationState = nullptr;

	void release_iteration_state( IterationState *pState ) noexcept
	{
		if ( pState == nullptr ) {
			return;
		}
		const size_t nBytes = pState->nBytes;
		pState->~IterationState();
		SIRRawStorage::deallocate( m_table.m_pAllocator, pState, nBytes, alignof( IterationState ) );
	}

	struct ResultOf
	{
		const V *operator()( const Pair& rEntry ) const noexcept
		{
			return &rEntry.second;
		}
	};

	using BatchQuery = SIRHashProbe::BatchQuery<SIRHashProbe::BatchMatch<Pair, K, Equal, RehashKey>, Hash, const V *, ResultOf>;

	struct InsertOutput
	{
		bool *pInserted;
		V **ppValue;
	};

	template <typename KeyArg, typename ValueArg>
	SIR_FORCEINLINE bool commit_insert( const InsertPosition& rPosition, KeyArg&& key, ValueArg&& value, InsertOutput output )
	{
		const size_type iBucket = rPosition.iDeleted == std::numeric_limits<size_type>::max() ? rPosition.iBucket : rPosition.iDeleted;
		new ( m_table.m_pEntries + iBucket ) Pair( std::forward<KeyArg>( key ), std::forward<ValueArg>( value ) );
		m_table.publish_slot( rPosition );
		invalidate_sparse_iteration();
		if ( output.ppValue != nullptr ) {
			*output.ppValue = &m_table.m_pEntries[iBucket].second;
		}
		if ( output.pInserted != nullptr ) {
			*output.pInserted = true;
		}
		return true;
	}

	template <typename KeyArg, typename ValueArg>
	SIR_NOINLINE bool grow_and_insert( InsertPosition position, KeyArg&& key, ValueArg&& value, InsertOutput output )
	{
		size_type nNeeded = 0, nCapacity = 0;
		bool eResult = m_table.insertion_capacity( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		if ( m_table.owns_address( &key ) || m_table.owns_address( &value ) ) {
			if constexpr ( std::is_copy_constructible<K>::value && std::is_copy_constructible<V>::value ) {
				Pair staged( key, value );
				eResult = m_table.rehash( nCapacity );
				if ( !eResult ) {
					return eResult;
				}
				invalidate_sparse_iteration();
				position.iBucket = SIRHashProbe::first_vacancy_for<bCompactControl, bGroupProbe, eProbe>(
					m_table.m_pControl, static_cast<size_type>( position.nMixed ) & ( m_table.m_nCapacity - 1 ), m_table.m_nCapacity
				);
				position.iDeleted = std::numeric_limits<size_type>::max();
				return commit_insert( position, std::move( staged.first ), std::move( staged.second ), output );
			}
			return false;
		}
		eResult = m_table.rebuild_for_insert( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		invalidate_sparse_iteration();
		position.iBucket = SIRHashProbe::first_vacancy_for<bCompactControl, bGroupProbe, eProbe>(
			m_table.m_pControl, static_cast<size_type>( position.nMixed ) & ( m_table.m_nCapacity - 1 ), m_table.m_nCapacity
		);
		position.iDeleted = std::numeric_limits<size_type>::max();
		return commit_insert( position, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
	}

	template <typename KeyArg, typename ValueArg>
	SIR_FORCEINLINE bool insert_probed( const InsertPosition& rPosition, KeyArg&& key, ValueArg&& value, InsertOutput output )
	{
		if ( SIRHashProbe::needs_rebuild<bCompactControl>( m_table.m_nSize, m_table.m_nDeleted, m_table.m_nCapacity, rPosition.iDeleted ) ) {
			return grow_and_insert( rPosition, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
		}
		return commit_insert( rPosition, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
	}

	// Construct only on a miss. Stage the mapped value before growth so
	// constructor arguments that refer to existing entries remain valid.
	template <bool INSERT_ONLY, typename KeyArg, typename... Args>
	bool try_emplace_mapped( KeyArg&& rKey, V **ppValue, Args&&...rArgs ) noexcept
	{
		static_assert( std::is_nothrow_constructible<K, KeyArg&&>::value, "Key construction must be nonthrowing" );
		static_assert( std::is_nothrow_constructible<V, Args&&...>::value, "Mapped construction must be nonthrowing" );
		static_assert( std::is_nothrow_move_constructible<K>::value && std::is_nothrow_move_constructible<V>::value,
			"Mapped insertion requires nonthrowing movement" );
		static_assert( std::is_nothrow_destructible<K>::value && std::is_nothrow_destructible<V>::value,
			"Mapped insertion requires nonthrowing destruction" );
		static_assert( !std::is_copy_constructible<K>::value || !std::is_copy_constructible<V>::value ||
			( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value ),
			"Aliased insertion requires nonthrowing copies" );
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( std::declval<const K&>() == std::declval<const K&>() ), "Key equality must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Key equality must be nonthrowing" );
		}
		if ( ppValue == nullptr ) {
			return false;
		}
		*ppValue = nullptr;
		const size_t nMixed = mixed_hash( rKey );
		InsertPosition position{ nMixed,
			std::numeric_limits<size_type>::max(),
			std::numeric_limits<size_type>::max(),
			SIRHashProbe::control_fingerprint<bCompactControl, bGroupProbe>( nMixed ) };
		if ( m_table.probe_position( rKey, position ) ) {
			if constexpr ( INSERT_ONLY ) {
				return false;
			}
			*ppValue = &m_table.m_pEntries[position.iBucket].second;
			return true;
		}
		if ( m_table.m_nSize == std::numeric_limits<size_type>::max() ) {
			return false;
		}
		V value( std::forward<Args>( rArgs )... );
		return insert_probed( position, std::forward<KeyArg>( rKey ), std::move( value ), { nullptr, ppValue } );
	}

	template <bool GENERATED = false, typename KeyArg, typename ValueArg>
	SIR_FORCEINLINE bool insert_internal( KeyArg&& key, ValueArg&& value, bool *pInserted, V **ppValue = nullptr )
	{
		return insert_internal_mixed<GENERATED>( std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), mixed_hash( key ), { pInserted, ppValue } );
	}

	template <bool GENERATED, bool ASSIGN = false, bool PREPARED = false, typename KeyArg, typename ValueArg>
	SIR_FORCEINLINE bool insert_internal_mixed( KeyArg&& key, ValueArg&& value, size_t nMixed, InsertOutput output )
	{
		if ( output.pInserted != nullptr ) {
			*output.pInserted = false;
		}
		InsertPosition position{ nMixed,
			std::numeric_limits<size_type>::max(),
			std::numeric_limits<size_type>::max(),
			SIRHashProbe::control_fingerprint<bCompactControl, bGroupProbe>( nMixed ) };
		if ( m_table.probe_position( key, position ) ) {
			if constexpr ( GENERATED ) {
				return false;
			}
			if constexpr ( ASSIGN ) {
				m_table.m_pEntries[position.iBucket].second = value;
			}
			if ( output.ppValue != nullptr ) {
				*output.ppValue = &m_table.m_pEntries[position.iBucket].second;
			}
			return true;
		}
		if ( m_table.m_nSize == std::numeric_limits<size_type>::max() ) {
			return false;
		}
		if constexpr ( PREPARED ) {
			if ( !m_table.m_nCapacity ||
				 SIRHashProbe::needs_rebuild<bCompactControl>( m_table.m_nSize, m_table.m_nDeleted, m_table.m_nCapacity, position.iDeleted ) ) {
				return false;
			}
			return commit_insert( position, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
		}
		if constexpr ( GENERATED ) {
			V generated{};
			const bool eResult = value( &generated );
			if ( !eResult ) {
				return eResult;
			}
			return insert_probed( position, std::forward<KeyArg>( key ), generated, output );
		} else {
			return insert_probed( position, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
		}
	}
};

#endif // __SIR_FLATHASHMAP_H__
