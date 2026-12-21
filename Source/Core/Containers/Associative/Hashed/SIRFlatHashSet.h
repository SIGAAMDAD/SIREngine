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

#ifndef __SIR_FLATHASHSET_H__
#define __SIR_FLATHASHSET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRBitWords.h>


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

template <typename K,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	bool bCompactControl = false,
	bool bGroupProbe = !bCompactControl,
	uint32_t nInlineCapacity = 0,
	SIRHashMixPolicy eMix = SIRHashMixPolicy::WidthAdaptive,
	SIRHashProbePolicy eProbe = SIRHashProbePolicy::Linear>
class SIRFlatHashSet
{
public:
	using size_type = uint32_t;
	using reference = const K&;
	using const_reference = const K&;
	using pointer = const K *;
	using const_pointer = const K *;

	constexpr uint32_t size() const noexcept
	{
		return m_table.size();
	}

	constexpr uint32_t capacity() const noexcept
	{
		return m_table.capacity();
	}

	constexpr bool empty() const noexcept
	{
		return m_table.empty();
	}

	float load_factor() const noexcept
	{
		return m_table.load_factor();
	}

	bool contains( const K& rKey ) const
	{
		return m_table.contains( rKey );
	}

	size_type count( const K& rKey ) const
	{
		return contains( rKey ) ? 1 : 0;
	}

	size_t mixed_hash( const K& rKey ) const
	{
		return m_table.mixed_hash( rKey );
	}

	void clear() noexcept
	{
		m_table.clear();
	}

	bool reserve( uint32_t nElements )
	{
		return m_table.reserve( nElements );
	}

	bool shrink_to_fit()
	{
		return m_table.shrink_to_fit();
	}

	SIRContainerFootprint footprint() const noexcept
	{
		return m_table.footprint();
	}

	using key_type = K;
	using value_type = K;
	using difference_type = ptrdiff_t;

	explicit SIRFlatHashSet( const SIRContainerAllocator *pAllocator = getDefaultAllocator(), Hash hash = Hash(), Equal equal = Equal() )
		: m_table( pAllocator, std::move( hash ), std::move( equal ) )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<K>::CAN_COPY && std::is_nothrow_copy_constructible<Hash>::value && std::is_nothrow_copy_constructible<Equal>::value && std::is_nothrow_move_constructible<Hash>::value && std::is_nothrow_move_constructible<Equal>::value && std::is_nothrow_move_assignable<Hash>::value && std::is_nothrow_move_assignable<Equal>::value;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRFlatHashSet, CAN_FALLIBLE_COPY>::Type;

	SIRFlatHashSet( CopyArgument rOther ) : m_table( rOther.m_table ) {}
	SIRFlatHashSet( CopyArgument rOther, const SIRContainerAllocator *pAllocator ) : m_table( rOther.m_table, pAllocator ) {}
	SIRFlatHashSet& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	SIRFlatHashSet( SIRFlatHashSet&& rOther ) noexcept( std::is_nothrow_move_constructible<Hash>::value && std::is_nothrow_move_constructible<Equal>::value )
		: m_table( std::move( rOther.m_table ) )
	{}

	SIRFlatHashSet& operator=( SIRFlatHashSet&& rOther ) noexcept( std::is_nothrow_move_assignable<Hash>::value && std::is_nothrow_move_assignable<Equal>::value )
	{
		if ( this != &rOther ) {
			m_table = std::move( rOther.m_table );
		}
		return *this;
	}

	~SIRFlatHashSet( void ) noexcept
	{

	}

	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_table.m_pAllocator;
	}

	bool try_copy_from( const SIRFlatHashSet& rOther ) noexcept
	{
		if ( !m_table.try_copy_from( rOther.m_table ) ) {
			return false;
		}

		return true;
	}

	static bool try_clone_construct( SIRFlatHashSet *pDestination, const SIRFlatHashSet& rSource ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Table cannot be cloned" );
		::new ( static_cast<void *>( pDestination ) ) SIRFlatHashSet( rSource.get_allocator(), rSource.m_table.m_hash, rSource.m_table.m_equal );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRFlatHashSet();
		return false;
	}


	// Set keys cannot be mutated through an iterator.
	class const_iterator
	{
	public:
		using value_type = K;
		using difference_type = ptrdiff_t;
		using pointer = const K *;
		using reference = const K&;
		using iterator_category = std::forward_iterator_tag;

		const_iterator( void ) noexcept = default;

		const_iterator( const const_iterator& ) noexcept = default;
		const_iterator( const_iterator&& ) noexcept = default;
		const_iterator& operator=( const const_iterator& ) noexcept = default;
		const_iterator& operator=( const_iterator&& ) noexcept = default;
		~const_iterator( void ) = default;

		const_iterator( const SIRFlatHashSet *pOwner, uint32_t iSlot ) noexcept
			: m_pOwner( pOwner ),
			  m_iSlot( iSlot )
		{
			skip_vacant();
		}

		reference operator*( void ) const
		{
			SIR_ASSERT(
				( m_pOwner != nullptr && m_iSlot < m_pOwner->m_table.m_nCapacity ) &&
				"SIRFlatHashSet::operator*: m_pOwner != nullptr && m_iSlot < m_pOwner->m_table.m_nCapacity" );
			return m_pOwner->m_table.m_pEntries[m_iSlot];
		}

		pointer operator->( void ) const noexcept
		{
			return &operator*();
		}

		const_iterator& operator++( void ) noexcept
		{
			++m_iSlot;
			skip_vacant();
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
			return m_pOwner == rOther.m_pOwner && m_iSlot == rOther.m_iSlot;
		}

		constexpr bool operator!=( const const_iterator& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		const SIRFlatHashSet *m_pOwner = nullptr;
		uint32_t m_iSlot = 0;
		SIRHashProbe::IterationMask m_mask;

		void skip_vacant( void ) noexcept
		{
			if ( m_pOwner != nullptr ) {
				SIRHashProbe::skip_vacant<bCompactControl, bGroupProbe>( m_pOwner->m_table.m_pControl, m_pOwner->m_table.m_nCapacity, m_iSlot, m_mask );
			}
		}
	};

	using iterator = const_iterator;

	iterator begin( void ) noexcept
	{
		return { this, 0 };
	}

	iterator end( void ) noexcept
	{
		return { this, m_table.m_nCapacity };
	}

	const_iterator begin( void ) const noexcept
	{
		return { this, 0 };
	}

	const_iterator end( void ) const noexcept
	{
		return { this, m_table.m_nCapacity };
	}

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	const_iterator find( const K& rKey ) const
	{
		const uint32_t iSlot = m_table.locate( rKey );
		return iSlot == UINT32_MAX ? end() : const_iterator( this, iSlot );
	}

	// Same-key, same-policy cached mixed hash; independent of capacity.
	bool contains_mixed( const K& key, size_t nMixed ) const
	{
		return m_table.m_nCapacity != 0 && m_table.locate_mixed( key, nMixed ) != UINT32_MAX;
	}

	SIR_FORCEINLINE bool try_insert_mixed( const K& key, size_t nMixed, bool *pInserted = nullptr ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_move_constructible<K>::value || std::is_nothrow_copy_constructible<K>::value,
			"Rehash relocation must be nonthrowing" );
		static_assert( std::is_nothrow_destructible<K>::value,
			"Destruction must be nonthrowing" );
		static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_move_constructible<K>::value,
			"Insertion staging must be nonthrowing" );
		return insert_internal_mixed( key, nMixed, pInserted );
	}

	bool erase_mixed( const K& key, size_t nMixed )
	{
		return erase_at( m_table.m_nCapacity == 0 ? UINT32_MAX : m_table.template locate_mixed<true>( key, nMixed ) );
	}

	// Large byte-control tables can suspend lookup chains after prefetching.
	// Resident and compact tables use the lower-overhead batched schedule.
	void contains_batch_interleaved( const K *pKeys, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, true>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pPresent, nCount } );
	}

	void contains_batch( const K *pKeys, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, false>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pPresent, nCount } );
	}

	// Disjoint input/output spans, stable hash and equivalence policy.
	// Adjacent equivalent queries reuse a result; no mutation during the batch.
	void contains_batch_coalesced( const K *pKeys, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_coalesced_batch<bCompactControl, bGroupProbe, eMix, eProbe>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pPresent, nCount } );
	}

	// Disjoint key, mixed-hash and result spans; every hash corresponds to its key.
	void contains_batch_mixed( const K *pKeys, const size_t *pMixed, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_prepared_batch<bCompactControl, bGroupProbe, eProbe>(
			m_table.m_pControl, m_table.m_nCapacity, BatchQuery{ { m_table.m_pEntries, m_table.m_equal, pKeys }, m_table.m_hash, pPresent, nCount }, pMixed );
	}

	// Rebuild at the smallest load-safe capacity, or release an empty table.
	bool insert( const K& key, bool *pInserted = nullptr )
	{
		return insert_internal( key, pInserted );
	}

	bool insert( K&& key, bool *pInserted = nullptr )
	{
		return insert_internal( std::move( key ), pInserted );
	}

	template <typename KeyArg>
	bool emplace( KeyArg&& key, bool *pInserted = nullptr )
	{
		return insert_internal( std::forward<KeyArg>( key ), pInserted );
	}

	// Bounded migration primitive for the incremental storage policy. The
	// cursor counts inspected physical slots, including tombstones. A failed
	// destination insertion leaves that source entry live and retryable.
	bool try_migrate_to( SIRFlatHashSet& rDestination, uint32_t& iCursor, uint32_t nBudget ) noexcept
	{
		if constexpr ( std::is_same<Equal, std::equal_to<K>>::value ) {
			static_assert( noexcept( bool( std::declval<const K&>() == std::declval<const K&>() ) ), "Comparison must be nonthrowing" );
		} else {
			static_assert( std::is_nothrow_invocable_r<bool, const Equal&, const K&, const K&>::value, "Comparison must be nonthrowing" );
		}
		static_assert( std::is_nothrow_move_constructible<K>::value || std::is_nothrow_copy_constructible<K>::value,
			"Rehash relocation must be nonthrowing" );
		static_assert( std::is_nothrow_destructible<K>::value,
			"Destruction must be nonthrowing" );
		static_assert( !std::is_copy_constructible<K>::value || ( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_move_constructible<K>::value ),
			"Aliased migration requires nonthrowing staging" );
		if ( &rDestination == this || iCursor > m_table.m_nCapacity ) {
			return false;
		}
		const uint32_t iEnd = iCursor + std::min( nBudget, m_table.m_nCapacity - iCursor );
		while ( iCursor < iEnd ) {
			iCursor = m_table.next_live_slot( iCursor, iEnd );
			if ( iCursor == iEnd ) {
				break;
			}
			bool bInserted = false;
			const bool bResult = rDestination.template migrate_entry<false>( m_table.m_pEntries[iCursor], &bInserted );
			if ( !bResult || !bInserted ) {
				return false;
			}
			erase_at( iCursor++ );
		}
		return true;
	}

	bool erase( const K& key )
	{
		return erase_at( m_table.template locate<true>( key ) );
	}

private:
	using Storage = SIRFlatHashStorage<K, K, Hash, Equal, bCompactControl, bGroupProbe, nInlineCapacity, eMix, eProbe>;
	using InsertPosition = typename Storage::InsertPosition;
	using RehashKey = typename Storage::RehashKey;
	Storage m_table;

	static_assert( eProbe == SIRHashProbePolicy::Linear || bGroupProbe, "Quadratic probing requires byte fingerprints" );

	template <bool Reserved>
	bool migrate_entry( K& rEntry, bool *pInserted )
	{
		return emplace( std::move_if_noexcept( rEntry ), pInserted );
	}

	bool erase_at( uint32_t iIndex )
	{
		return m_table.erase_slot( iIndex );
	}

	static_assert( SIRLifetimeOps<K>::CAN_RELOCATE, "Hash set growth requires copy or nothrow move" );
	static_assert( std::is_nothrow_invocable_r<size_t, Hash, const K&>::value, "Hash must be noexcept" );

	static_assert( !bCompactControl || !bGroupProbe, "Fingerprint control needs one byte per bucket" );

	struct ResultOf
	{
		constexpr bool operator()( const K& ) const noexcept
		{
			return true;
		}
	};

	using BatchQuery = SIRHashProbe::BatchQuery<SIRHashProbe::BatchMatch<K, K, Equal, RehashKey>, Hash, bool, ResultOf>;

	template <typename KeyArg>
	bool insert_internal( KeyArg&& key, bool *pInserted )
	{
		return insert_internal_mixed( std::forward<KeyArg>( key ), mixed_hash( key ), pInserted );
	}

	template <typename KeyArg>
	SIR_FORCEINLINE bool insert_internal_mixed( KeyArg&& key, size_t nMixed, bool *pInserted )
	{
		if ( pInserted != nullptr ) {
			*pInserted = false;
		}
		InsertPosition position{ nMixed, UINT32_MAX, UINT32_MAX, SIRHashProbe::control_fingerprint<bCompactControl, bGroupProbe>( nMixed ) };
		if ( m_table.probe_position( key, position ) ) {
			return true;
		}
		if ( m_table.m_nSize == UINT32_MAX ) {
			return false;
		}
		if ( SIRHashProbe::needs_rebuild<bCompactControl>( m_table.m_nSize, m_table.m_nDeleted, m_table.m_nCapacity, position.iDeleted ) ) {
			return grow_and_insert( std::forward<KeyArg>( key ), nMixed, pInserted );
		}
		const uint32_t iSlot = position.iDeleted == UINT32_MAX ? position.iBucket : position.iDeleted;
		new ( m_table.m_pEntries + iSlot ) K( std::forward<KeyArg>( key ) );
		m_table.publish_slot( position );
		if ( pInserted != nullptr ) {
			*pInserted = true;
		}
		return true;
	}

	template <typename KeyArg>
	SIR_NOINLINE bool grow_and_insert( KeyArg&& key, size_t nMixed, bool *pInserted )
	{
		uint32_t nNeeded = 0, nCapacity = 0;
		bool eResult = m_table.insertion_capacity( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		if ( m_table.owns_address( &key ) ) {
			if constexpr ( std::is_copy_constructible<K>::value ) {
				K staged( key );
				eResult = m_table.rehash( nCapacity );
				if ( !eResult ) {
					return eResult;
				}
				return insert_internal_mixed( std::move( staged ), nMixed, pInserted );
			}
			return false;
		}
		eResult = m_table.rebuild_for_insert( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		uint32_t iIndex = static_cast<uint32_t>( nMixed ) & ( m_table.m_nCapacity - 1 );
		iIndex = SIRHashProbe::first_vacancy_for<bCompactControl, bGroupProbe, eProbe>( m_table.m_pControl, iIndex, m_table.m_nCapacity );
		new ( m_table.m_pEntries + iIndex ) K( std::forward<KeyArg>( key ) );
		m_table.publish_slot( InsertPosition{ nMixed, iIndex, UINT32_MAX, SIRHashProbe::control_fingerprint<bCompactControl, bGroupProbe>( nMixed ) } );
		if ( pInserted != nullptr ) {
			*pInserted = true;
		}
		return true;
	}
};

#endif // __SIR_FLATHASHSET_H__
