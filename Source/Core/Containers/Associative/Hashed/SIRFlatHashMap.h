// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_FLATHASHMAP_H__
#define __SIR_FLATHASHMAP_H__

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIMD/SIRSIMD.h>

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
	SIRHashProbePolicy eProbe = bGroupProbe ? SIRHashProbePolicy::Adaptive : SIRHashProbePolicy::Linear>
class SIRFlatHashMap : private SIRFlatHashStorage<
						   SIRFlatHashMap<K, V, Hash, Equal, bCompactControl, bGroupProbe, nInlineCapacity, eMix, eProbe>,
						   K,
						   std::pair<K, V>,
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
		SIRFlatHashMap<K, V, Hash, Equal, bCompactControl, bGroupProbe, nInlineCapacity, eMix, eProbe>,
		K,
		std::pair<K, V>,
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
		invalidate_sparse_iteration();
	}

private:
	struct IterationState
	{
		size_t nBytes;
		uint32_t *pSlots;
		uint32_t nCount;
		bool bPrepared;
	};

	static_assert( eProbe == SIRHashProbePolicy::Linear || bGroupProbe, "Quadratic probing requires byte fingerprints" );

public:
	using Base::capacity;
	using Base::clear;
	using Base::contains;
	using Base::count;
	using Base::empty;

	using Base::load_factor;
	using Base::mixed_hash;
	using Base::reserve;
	using Base::shrink_to_fit;
	using Base::size;
	using typename Base::size_type;

	using key_type = K;
	using mapped_type = V;
	using value_type = std::pair<K, V>;
	using difference_type = ptrdiff_t;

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

		const_iterator( const SIRFlatHashMap *pOwner, uint32_t iSlot ) noexcept
			: m_pOwner( pOwner ),
			  m_iSlot( iSlot )
		{
			m_bPrepared = pOwner != nullptr && pOwner->m_pIterationState != nullptr && pOwner->m_pIterationState->bPrepared;
			if ( m_bPrepared ) {
				const IterationState *pState = pOwner->m_pIterationState;
				m_iPreparedIndex = iSlot == 0 ? 0 : pState->nCount;
				m_iSlot = m_iPreparedIndex < pState->nCount ? pState->pSlots[m_iPreparedIndex] : pOwner->m_nCapacity;
				return;
			}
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
			if ( m_bPrepared ) {
				++m_iPreparedIndex;
				const IterationState *pState = m_pOwner->m_pIterationState;
				m_iSlot = m_iPreparedIndex < pState->nCount ? pState->pSlots[m_iPreparedIndex] : m_pOwner->m_nCapacity;
			} else {
				++m_iSlot;
				skip_vacant();
			}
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
		const SIRFlatHashMap *m_pOwner = nullptr;
		uint32_t m_iSlot = 0;
		SIRHashProbe::IterationMask m_mask;
		bool m_bPrepared = false;
		uint32_t m_iPreparedIndex = 0;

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

	// Optional read-mostly snapshot of live slot indices. Invalidated by writes.
	// This avoids repeatedly scanning empty buckets when the table is mostly vacant.
	bool try_prepare_sparse_iteration( void )
	{
		SIRRawStorage::Layout layout{};
		if ( !SIRRawStorage::appendPlane<uint32_t>( sizeof( IterationState ), m_nSize, layout ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, layout.nBytes, alignof( IterationState ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}

		uint32_t *pSlots = reinterpret_cast<uint32_t *>( static_cast<uint8_t *>( pMemory ) + layout.nOffset );
		IterationState *pCandidate = ::new ( pMemory ) IterationState{ layout.nBytes, pSlots, m_nSize, true };
		uint32_t iWrite = 0;
		for ( uint32_t iBase = 0; iBase < m_nCapacity; iBase += 32 ) {
			const uint32_t nValid = m_nCapacity - iBase < 32 ? m_nCapacity - iBase : 32;
			uint32_t nLive = SIRHashProbe::occupied_mask<bCompactControl, bGroupProbe>( m_pControl, iBase, nValid );
			while ( nLive != 0 ) {
				SIR_ASSERT( iWrite < m_nSize );
				::new ( pSlots + iWrite ) uint32_t( iBase + SIRBitOps::firstBit( nLive ) );
				++iWrite;
				nLive &= nLive - 1;
			}
		}
		SIR_ASSERT( iWrite == m_nSize );

		IterationState *pPrevious = m_pIterationState;
		m_pIterationState = pCandidate;
		release_iteration_state( pPrevious );
		return true;
	}

	void invalidate_sparse_iteration( void ) noexcept
	{
		if ( m_pIterationState != nullptr ) {
			m_pIterationState->bPrepared = false;
		}
	}

	explicit SIRFlatHashMap( const SIRContainerAllocator *pAllocator, Hash hash = Hash(), Equal equal = Equal() )
		: Base( pAllocator, std::move( hash ), std::move( equal ) )
	{
	}

	~SIRFlatHashMap() noexcept
	{
		clear();
		free_table( m_pControl, m_nCapacity );
		release_iteration_state( m_pIterationState );
	}

	SIRFlatHashMap( const SIRFlatHashMap& ) = delete;
	SIRFlatHashMap& operator=( const SIRFlatHashMap& ) = delete;
	SIRFlatHashMap( SIRFlatHashMap&& ) = delete;
	SIRFlatHashMap& operator=( SIRFlatHashMap&& ) = delete;

	// Cold, before any allocation. The descriptor outlives the map.
	bool bind_allocator( const SIRContainerAllocator& rAllocator ) noexcept
	{
		if ( m_nCapacity != 0 || m_pIterationState != nullptr || !SIRRawStorage::isValidAllocator( &rAllocator ) ) {
			return false;
		}
		m_pAllocator = &rAllocator;
		return true;
	}

	uint32_t deleted_count( void ) const noexcept
	{
		return m_nDeleted;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		SIRContainerFootprint footprint = Base::footprint();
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
	bool try_insert_generated( const K& rKey, Factory& rFactory )
	{
		static_assert( std::is_scalar<V>::value, "Generated insertion requires a scalar-valued index" );
		return insert_internal<true>( rKey, rFactory, nullptr );
	}

	// Resolve or insert in one probe; returned pointer follows ordinary find invalidation rules.
	bool try_insert_or_find( const K& key, const V& value, V **ppValue, bool *pInserted = nullptr )
	{
		SIR_CONTAINER_REQUIRE( !( ppValue == nullptr ), false );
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
	SIR_FORCEINLINE bool try_insert_reserved( const K& rKey, const V& rValue, bool *pInserted = nullptr )
	{
		return insert_internal_mixed<false, false, true>( rKey, rValue, mixed_hash( rKey ), { pInserted, nullptr } );
	}

	SIR_FORCEINLINE bool try_insert_or_assign_prepared( const K& rKey, const V& rValue )
	{
		return insert_internal_mixed<false, true, true>( rKey, rValue, mixed_hash( rKey ), { nullptr, nullptr } );
	}

	V *find( const K& key )
	{
		uint32_t iIndex = locate( key );
		return iIndex == UINT32_MAX ? nullptr : &m_pEntries[iIndex].second;
	}

	const V *find( const K& key ) const
	{
		uint32_t iIndex = locate( key );
		return iIndex == UINT32_MAX ? nullptr : &m_pEntries[iIndex].second;
	}

	// Cached mixed hashes are valid for the same key, hash functor and mixing policy.
	// Capacity changes do not invalidate the hash. Supplying another key's hash is invalid.
	const V *find_mixed( const K& key, size_t nMixed ) const
	{
		const uint32_t iIndex = m_nCapacity == 0 ? UINT32_MAX : locate_mixed( key, nMixed );
		return iIndex == UINT32_MAX ? nullptr : &m_pEntries[iIndex].second;
	}

	V *find_mixed( const K& key, size_t nMixed )
	{
		const uint32_t iIndex = m_nCapacity == 0 ? UINT32_MAX : locate_mixed( key, nMixed );
		return iIndex == UINT32_MAX ? nullptr : &m_pEntries[iIndex].second;
	}

	SIR_FORCEINLINE bool try_insert_mixed( const K& key, const V& value, size_t nMixed, bool *pInserted = nullptr )
	{
		return insert_internal_mixed<false>( key, value, nMixed, { pInserted, nullptr } );
	}

	bool erase_mixed( const K& key, size_t nMixed )
	{
		return erase_at<false>( m_nCapacity == 0 ? UINT32_MAX : this->template locate_mixed<true>( key, nMixed ), nullptr );
	}

	// Independent queries: resolve hashes and prefetch the first control group
	// ahead of the probe phase. The caller supplies disjoint input/output spans.
	// Large byte-control tables can suspend lookup chains after prefetching.
	// Resident and compact tables use the lower-overhead batched schedule.
	void find_batch_interleaved( const K *pKeys, const V **pValues, uint32_t nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, true>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pValues, nCount }
		);
	}

	void find_batch( const K *pKeys, const V **pValues, uint32_t nCount ) const
	{
		SIRHashProbe::locate_batch<bCompactControl, bGroupProbe, eMix, eProbe, false>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pValues, nCount }
		);
	}

	// Disjoint input/output spans, stable hash and equivalence policy.
	// Adjacent equivalent queries reuse a result; no mutation during the batch.
	void find_batch_coalesced( const K *pKeys, const V **pValues, uint32_t nCount ) const
	{
		SIRHashProbe::locate_coalesced_batch<bCompactControl, bGroupProbe, eMix, eProbe>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pValues, nCount }
		);
	}

	// Disjoint key, mixed-hash and result spans; every hash corresponds to its key.
	void find_batch_mixed( const K *pKeys, const size_t *pMixed, const V **pValues, uint32_t nCount ) const
	{
		SIRHashProbe::locate_prepared_batch<bCompactControl, bGroupProbe, eProbe>(
			m_pControl, m_nCapacity, BatchQuery{ { m_pEntries, m_equal, pKeys }, m_hash, pValues, nCount }, pMixed
		);
	}

	// Bounded migration primitive for the incremental storage policy. The
	// cursor counts inspected physical slots, including tombstones. A failed
	// destination insertion leaves that source entry live and retryable.
	template <bool Reserved = false>
	bool try_migrate_to( SIRFlatHashMap& rDestination, uint32_t& iCursor, uint32_t nBudget )
	{
		return this->template migrate_to<Reserved>( rDestination, iCursor, nBudget );
	}

	// Exclusive maintenance on a table with no live entries. No probes until
	// the cursor reaches capacity; reset mirrored byte controls as well.
	bool try_reset_empty_range( uint32_t& iCursor, uint32_t nBudget ) noexcept
	{
		if ( m_nSize != 0 || iCursor > m_nCapacity ) {
			return false;
		}
		const uint32_t iEnd = iCursor + std::min( nBudget, m_nCapacity - iCursor );
		if constexpr ( !bCompactControl ) {
			if ( iCursor != iEnd ) {
				memset( m_pControl + iCursor, SIRHashProbe::EMPTY, iEnd - iCursor );
				if ( m_nCapacity >= 16 && iCursor < SIRHashProbe::MIRROR_BYTES ) {
					const uint32_t iMirrorEnd = std::min( iEnd, SIRHashProbe::MIRROR_BYTES );
					memset( m_pControl + m_nCapacity + iCursor, SIRHashProbe::EMPTY, iMirrorEnd - iCursor );
				}
			}
			iCursor = iEnd;
		} else {
			for ( ; iCursor < iEnd; ++iCursor ) {
				SIRHashProbe::publish_control<bCompactControl>( m_pControl, iCursor, m_nCapacity, SIRHashProbe::EMPTY );
			}
		}
		if ( iCursor == m_nCapacity ) {
			m_nDeleted = 0;
			invalidate_sparse_iteration();
		}
		return true;
	}

	bool erase( const K& key )
	{
		return erase_impl<false>( key, nullptr );
	}

	// Extract pointer-valued payloads before destroying their index entry.
	bool erase_pointer( const K& key, V *pRemoved )
	{
		static_assert( std::is_pointer<V>::value, "Pointer extraction requires pointer-valued entries" );
		return pRemoved != nullptr && erase_impl<true>( key, pRemoved );
	}

	bool erase_scalar( const K& key, V *pRemoved )
	{
		static_assert( std::is_scalar<V>::value, "Scalar extraction requires scalar-valued entries" );
		return pRemoved != nullptr && erase_impl<true>( key, pRemoved );
	}

private:
	template <bool Reserved>
	bool migrate_entry( std::pair<K, V>& rEntry, bool *pInserted )
	{
		if constexpr ( Reserved ) {
			return try_insert_reserved( rEntry.first, rEntry.second, pInserted );
		} else {
			return emplace( std::move_if_noexcept( rEntry.first ), std::move_if_noexcept( rEntry.second ), pInserted );
		}
	}

private:
	template <bool EXTRACT>
	bool erase_impl( const K& key, V *pRemoved )
	{
		return erase_at<EXTRACT>( this->template locate<true>( key ), pRemoved );
	}

	template <bool EXTRACT>
	bool erase_at( uint32_t iIndex, V *pRemoved )
	{
		if ( iIndex == UINT32_MAX ) {
			return false;
		}
		if constexpr ( EXTRACT ) {
			*pRemoved = m_pEntries[iIndex].second;
		}
		return this->erase_slot( iIndex );
	}

public:
private:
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
		SIRRawStorage::deallocate( m_pAllocator, pState, nBytes, alignof( IterationState ) );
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
		const uint32_t iBucket = rPosition.iDeleted == UINT32_MAX ? rPosition.iBucket : rPosition.iDeleted;
		new ( m_pEntries + iBucket ) Pair( std::forward<KeyArg>( key ), std::forward<ValueArg>( value ) );
		this->publish_slot( rPosition );
		if ( output.ppValue != nullptr ) {
			*output.ppValue = &m_pEntries[iBucket].second;
		}
		if ( output.pInserted != nullptr ) {
			*output.pInserted = true;
		}
		return true;
	}

	template <typename KeyArg, typename ValueArg>
	SIR_NOINLINE bool grow_and_insert( InsertPosition position, KeyArg&& key, ValueArg&& value, InsertOutput output )
	{
		uint32_t nNeeded = 0, nCapacity = 0;
		bool eResult = this->insertion_capacity( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		if ( owns_address( &key ) || owns_address( &value ) ) {
			if constexpr ( std::is_copy_constructible<K>::value && std::is_copy_constructible<V>::value ) {
				Pair staged( key, value );
				eResult = rehash( nCapacity );
				if ( !eResult ) {
					return eResult;
				}
				position.iBucket = SIRHashProbe::first_vacancy_for<bCompactControl, bGroupProbe, eProbe>(
					m_pControl, static_cast<uint32_t>( position.nMixed ) & ( m_nCapacity - 1 ), m_nCapacity
				);
				position.iDeleted = UINT32_MAX;
				return commit_insert( position, std::move( staged.first ), std::move( staged.second ), output );
			}
			return false;
		}
		eResult = this->rebuild_for_insert( nNeeded, nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		position.iBucket = SIRHashProbe::first_vacancy_for<bCompactControl, bGroupProbe, eProbe>(
			m_pControl, static_cast<uint32_t>( position.nMixed ) & ( m_nCapacity - 1 ), m_nCapacity
		);
		position.iDeleted = UINT32_MAX;
		return commit_insert( position, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
	}

	template <typename KeyArg, typename ValueArg>
	SIR_FORCEINLINE bool insert_probed( const InsertPosition& rPosition, KeyArg&& key, ValueArg&& value, InsertOutput output )
	{
		if ( SIRHashProbe::needs_rebuild<bCompactControl>( m_nSize, m_nDeleted, m_nCapacity, rPosition.iDeleted ) ) {
			return grow_and_insert( rPosition, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
		}
		return commit_insert( rPosition, std::forward<KeyArg>( key ), std::forward<ValueArg>( value ), output );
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
		InsertPosition position{ nMixed, UINT32_MAX, UINT32_MAX, SIRHashProbe::control_fingerprint<bCompactControl, bGroupProbe>( nMixed ) };
		if ( this->probe_position( key, position ) ) {
			if constexpr ( GENERATED ) {
				return false;
			}
			if constexpr ( ASSIGN ) {
				m_pEntries[position.iBucket].second = value;
			}
			if ( output.ppValue != nullptr ) {
				*output.ppValue = &m_pEntries[position.iBucket].second;
			}
			return true;
		}
		if ( m_nSize == UINT32_MAX ) {
			return false;
		}
		if constexpr ( PREPARED ) {
			if ( !m_nCapacity || SIRHashProbe::needs_rebuild<bCompactControl>( m_nSize, m_nDeleted, m_nCapacity, position.iDeleted ) ) {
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
