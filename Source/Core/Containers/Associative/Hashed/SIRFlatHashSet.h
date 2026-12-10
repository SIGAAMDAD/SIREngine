// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_FLATHASHSET_H__
#define __SIR_FLATHASHSET_H__

#include <Core/Containers/Detail/SIRBitWords.h>

#include <Core/Containers/Detail/SIRSequenceOps.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/SIRPCH.h>
#include <iterator>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRTypedHash.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Containers/Detail/SIRHashTableOps.h>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

template <
	typename K,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	bool bCompactControl = false,
	bool bGroupProbe = !bCompactControl,
	uint32_t nInlineCapacity = 0,
	SIRHashMixPolicy eMix = SIRHashMixPolicy::WidthAdaptive,
	SIRHashProbePolicy eProbe = bGroupProbe ? SIRHashProbePolicy::Adaptive : SIRHashProbePolicy::Linear>
class SIRFlatHashSet : private SIRFlatHashStorage<
						   SIRFlatHashSet<K, Hash, Equal, bCompactControl, bGroupProbe, nInlineCapacity, eMix, eProbe>,
						   K,
						   K,
						   Hash,
						   Equal,
						   bCompactControl,
						   bGroupProbe,
						   nInlineCapacity,
						   eMix,
						   eProbe>
{
private:
	using Base = SIRFlatHashStorage<
		SIRFlatHashSet<K, Hash, Equal, bCompactControl, bGroupProbe, nInlineCapacity, eMix, eProbe>,
		K,
		K,
		Hash,
		Equal,
		bCompactControl,
		bGroupProbe,
		nInlineCapacity,
		eMix,
		eProbe>;
	friend Base;
	using Base::free_table;
	using Base::locate;
	using Base::locate_mixed;
	using Base::m_equal;
	using Base::m_hash;
	using Base::m_nCapacity;
	using Base::m_nDeleted;
	using Base::m_nSize;
	using Base::m_pAllocator;
	using Base::m_pControl;
	using Base::m_pEntries;
	using Base::owns_address;
	using Base::rehash;
	using typename Base::GroupMatch;
	using typename Base::InsertPosition;
	using typename Base::RehashKey;

	void on_table_mutation() noexcept
	{
	}

	static_assert( eProbe == SIRHashProbePolicy::Linear || bGroupProbe, "Quadratic probing requires byte fingerprints" );

public:
	using Base::capacity;
	using Base::clear;
	using Base::contains;
	using Base::count;
	using Base::empty;

	using Base::footprint;

	using Base::load_factor;
	using Base::mixed_hash;
	using Base::reserve;
	using Base::shrink_to_fit;
	using Base::size;
	using typename Base::size_type;

	using key_type = K;
	using value_type = K;
	using difference_type = ptrdiff_t;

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

		const_iterator( const SIRFlatHashSet *pOwner, uint32_t iSlot ) noexcept
			: m_pOwner( pOwner ),
			  m_iSlot( iSlot )
		{
			skip_vacant();
		}

		reference operator*( void ) const noexcept
		{
			SIR_ASSERT( m_pOwner != nullptr && m_iSlot < m_pOwner->m_nCapacity );
			return m_pOwner->m_pEntries[m_iSlot];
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

		bool operator==( const const_iterator& rOther ) const noexcept
		{
			return m_pOwner == rOther.m_pOwner && m_iSlot == rOther.m_iSlot;
		}

		bool operator!=( const const_iterator& rOther ) const noexcept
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
				SIRHashProbe::skip_vacant<bCompactControl, bGroupProbe>( m_pOwner->m_pControl, m_pOwner->m_nCapacity, m_iSlot, m_mask );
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
		return { this, m_nCapacity };
	}

	const_iterator begin( void ) const noexcept
	{
		return { this, 0 };
	}

	const_iterator end( void ) const noexcept
	{
		return { this, m_nCapacity };
	}

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	explicit SIRFlatHashSet( const SIRContainerAllocator *pAllocator, Hash hash = Hash(), Equal equal = Equal() )
		: Base( pAllocator, std::move( hash ), std::move( equal ) )
	{
	}

	~SIRFlatHashSet() noexcept
	{
		clear();
		free_table( m_pControl, m_nCapacity );
	}

	SIRFlatHashSet( const SIRFlatHashSet& ) = delete;
	SIRFlatHashSet& operator=( const SIRFlatHashSet& ) = delete;
	SIRFlatHashSet( SIRFlatHashSet&& ) = delete;
	SIRFlatHashSet& operator=( SIRFlatHashSet&& ) = delete;

	// Same-key, same-policy cached mixed hash; independent of capacity.
	bool contains_mixed( const K& key, size_t nMixed ) const
	{
		return m_nCapacity != 0 && locate_mixed( key, nMixed ) != UINT32_MAX;
	}

	SIR_FORCEINLINE bool try_insert_mixed( const K& key, size_t nMixed, bool *pInserted = nullptr )
	{
		return insert_internal_mixed( key, nMixed, pInserted );
	}

	bool erase_mixed( const K& key, size_t nMixed )
	{
		return erase_at( m_nCapacity == 0 ? UINT32_MAX : this->template locate_mixed<true>( key, nMixed ) );
	}

	// Large byte-control tables can suspend lookup chains after prefetching.
	// Resident and compact tables use the lower-overhead batched schedule.
	void contains_batch_interleaved( const K *pKeys, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, true>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pPresent, nCount }
		);
	}

	void contains_batch( const K *pKeys, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, false>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pPresent, nCount }
		);
	}

	// Disjoint input/output spans, stable hash and equivalence policy.
	// Adjacent equivalent queries reuse a result; no mutation during the batch.
	void contains_batch_coalesced( const K *pKeys, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_coalesced_batch<bCompactControl, bGroupProbe, eMix, eProbe>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pPresent, nCount }
		);
	}

	// Disjoint key, mixed-hash and result spans; every hash corresponds to its key.
	void contains_batch_mixed( const K *pKeys, const size_t *pMixed, bool *pPresent, uint32_t nCount ) const
	{
		SIRHashProbe::locate_prepared_batch<bCompactControl, bGroupProbe, eProbe>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pPresent, nCount }, pMixed
		);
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
	bool try_migrate_to( SIRFlatHashSet& rDestination, uint32_t& iCursor, uint32_t nBudget )
	{
		return this->migrate_to( rDestination, iCursor, nBudget );
	}

	bool erase( const K& key )
	{
		return erase_at( this->template locate<true>( key ) );
	}

private:
	template <bool Reserved>
	bool migrate_entry( K& rEntry, bool *pInserted )
	{
		return emplace( std::move_if_noexcept( rEntry ), pInserted );
	}

private:
	bool erase_at( uint32_t iIndex )
	{
		return this->erase_slot( iIndex );
	}

public:
private:
	static_assert( SIRLifetimeOps<K>::CAN_RELOCATE, "Hash set growth requires copy or nothrow move" );
	static_assert( std::is_nothrow_invocable_r<size_t, Hash, const K&>::value, "Hash must be noexcept" );

	static_assert( !bCompactControl || !bGroupProbe, "Fingerprint control needs one byte per bucket" );

	struct ResultOf
	{
		bool operator()( const K& ) const noexcept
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
		if ( this->probe_position( key, position ) ) {
			return true;
		}
		if ( m_nSize == UINT32_MAX ) {
			return false;
		}
		if ( SIRHashProbe::needs_rebuild<bCompactControl>( m_nSize, m_nDeleted, m_nCapacity, position.iDeleted ) ) {
			return grow_and_insert( std::forward<KeyArg>( key ), nMixed, pInserted );
		}
		const uint32_t iSlot = position.iDeleted == UINT32_MAX ? position.iBucket : position.iDeleted;
		new ( m_pEntries + iSlot ) K( std::forward<KeyArg>( key ) );
		this->publish_slot( position );
		if ( pInserted != nullptr ) {
			*pInserted = true;
		}
		return true;
	}

	template <typename KeyArg>
	SIR_NOINLINE bool grow_and_insert( KeyArg&& key, size_t nMixed, bool *pInserted )
	{
		uint32_t nNeeded = 0, nCapacity = 0;
		bool eResult = this->insertion_capacity( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		if ( owns_address( &key ) ) {
			if constexpr ( std::is_copy_constructible<K>::value ) {
				K staged( key );
				eResult = rehash( nCapacity );
				if ( !eResult ) {
					return eResult;
				}
				return insert_internal_mixed( std::move( staged ), nMixed, pInserted );
			}
			return false;
		}
		eResult = this->rebuild_for_insert( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		uint32_t iIndex = static_cast<uint32_t>( nMixed ) & ( m_nCapacity - 1 );
		iIndex = SIRHashProbe::first_vacancy_for<bCompactControl, bGroupProbe, eProbe>( m_pControl, iIndex, m_nCapacity );
		new ( m_pEntries + iIndex ) K( std::forward<KeyArg>( key ) );
		this->publish_slot( InsertPosition{ nMixed, iIndex, UINT32_MAX, SIRHashProbe::control_fingerprint<bCompactControl, bGroupProbe>( nMixed ) } );
		if ( pInserted != nullptr ) {
			*pInserted = true;
		}
		return true;
	}
};

#endif // __SIR_FLATHASHSET_H__
