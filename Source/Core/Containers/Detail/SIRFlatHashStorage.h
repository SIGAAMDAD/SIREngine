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

#ifndef __SIR_FLATHASHSTORAGE_H__
#define __SIR_FLATHASHSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Hashing/SIRTypedHash.h>
#include <Core/Containers/Detail/SIRHashProbe.h>
#include <Core/Containers/Detail/SIRInlineHashStorage.h>

// Map and set share one owner for the control and entry planes. Entry policy
// retains the key-only set layout and the map's paired value layout.
template <typename K, typename Entry>
struct SIRHashEntryKey
{
	constexpr const K& operator()( const Entry& rEntry ) const noexcept
	{
		return rEntry.first;
	}
};

template <typename K>
struct SIRHashEntryKey<K, K>
{
	constexpr const K& operator()( const K& rEntry ) const noexcept
	{
		return rEntry;
	}
};

template <typename K, typename Entry, typename Hash, typename Equal, bool COMPACT, bool GROUP, uint32_t INLINE, SIRHashMixPolicy MIX, SIRHashProbePolicy PROBE>
class SIRFlatHashStorage : protected SIRInlineHashStorage<Entry, COMPACT, INLINE>
{
public:
	using RehashKey = SIRHashEntryKey<K, Entry>;
	using GroupMatch = SIRHashProbe::GroupMatch<Entry, K, Equal, RehashKey>;
	uint8_t *m_pControl = nullptr;
	Entry *m_pEntries = nullptr;
	uint32_t m_nSize = 0;
	uint32_t m_nCapacity = 0;
	uint32_t m_nDeleted = 0;
	Hash m_hash;
	Equal m_equal;
	const SIRContainerAllocator *m_pAllocator;

	SIRFlatHashStorage( const SIRContainerAllocator *pAllocator, Hash&& hash, Equal&& equal )
		: m_hash( std::move( hash ) ),
		  m_equal( std::move( equal ) ),
		  m_pAllocator( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<Entry>::CAN_COPY && std::is_nothrow_copy_constructible<Hash>::value && std::is_nothrow_copy_constructible<Equal>::value && std::is_nothrow_move_assignable<Hash>::value && std::is_nothrow_move_assignable<Equal>::value && std::is_nothrow_move_constructible<Hash>::value && std::is_nothrow_move_constructible<Equal>::value;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRFlatHashStorage, CAN_FALLIBLE_COPY>::Type;

	SIRFlatHashStorage( CopyArgument rOther )
		: SIRFlatHashStorage( rOther, rOther.m_pAllocator )
	{
	}

	SIRFlatHashStorage( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRFlatHashStorage( pAllocator, Hash( rOther.m_hash ), Equal( rOther.m_equal ) )
	{
		SIR_CHECK( try_clone_table( rOther ) );
	}

	SIRFlatHashStorage& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	SIRFlatHashStorage( SIRFlatHashStorage&& rOther ) noexcept( std::is_nothrow_move_constructible<Hash>::value && std::is_nothrow_move_constructible<Equal>::value )
		: SIRFlatHashStorage( rOther.m_pAllocator, std::move( rOther.m_hash ), std::move( rOther.m_equal ) )
	{
		move_table_from( rOther );
	}

	SIRFlatHashStorage& operator=( SIRFlatHashStorage&& rOther ) noexcept( std::is_nothrow_move_assignable<Hash>::value && std::is_nothrow_move_assignable<Equal>::value )
	{
		if ( this != &rOther ) {
			clear();
			free_table( m_pControl, m_nCapacity );
			m_pControl = nullptr;
			m_pEntries = nullptr;
			m_nCapacity = 0;
			m_pAllocator = rOther.m_pAllocator;
			m_hash = std::move( rOther.m_hash );
			m_equal = std::move( rOther.m_equal );
			move_table_from( rOther );
		}
		return *this;
	}

	~SIRFlatHashStorage( void ) noexcept
	{
		clear();
		free_table( m_pControl, m_nCapacity );
	}

	bool try_copy_from( const SIRFlatHashStorage& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Table cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRFlatHashStorage replacement( m_pAllocator, Hash( rOther.m_hash ), Equal( rOther.m_equal ) );
		if ( !replacement.try_clone_table( rOther ) ) {
			return false;
		}
		*this = std::move( replacement );
		return true;
	}

private:
	bool try_clone_table( const SIRFlatHashStorage& rOther ) noexcept
	{
		if ( rOther.m_nCapacity == 0 ) {
			return true;
		}
		SIRHashProbe::TablePlane<Entry> table{ nullptr, nullptr, rOther.m_nCapacity };
		if ( rOther.m_nCapacity != INLINE || !this->initialize_inline( table, nullptr ) ) {
			if ( !SIRHashProbe::try_allocate_table<COMPACT>( m_pAllocator, table ) ) {
				return false;
			}
		}
		m_pControl = table.pControl;
		m_pEntries = table.pEntries;
		m_nCapacity = table.nCapacity;
		for ( uint32_t i = rOther.next_live_slot( 0, m_nCapacity ); i < m_nCapacity; i = rOther.next_live_slot( i + 1, m_nCapacity ) ) {
			if ( !SIRLifetimeCopyTraits<Entry>::try_construct( m_pEntries + i, rOther.m_pEntries[i] ) ) {
				return false;
			}
			SIRHashProbe::publish_control<COMPACT>( m_pControl, i, m_nCapacity, SIRHashProbe::control<COMPACT>( rOther.m_pControl, i ) );
			++m_nSize;
		}
		memcpy( m_pControl, rOther.m_pControl, SIRHashProbe::allocated_control_bytes<COMPACT>( m_nCapacity ) );
		m_nDeleted = rOther.m_nDeleted;
		return true;
	}

	void move_table_from( SIRFlatHashStorage& rOther ) noexcept
	{
		m_nCapacity = rOther.m_nCapacity;
		m_nSize = rOther.m_nSize;
		m_nDeleted = rOther.m_nDeleted;
		if ( rOther.m_pControl && rOther.owns_inline( rOther.m_pControl ) ) {
			SIRHashProbe::TablePlane<Entry> table{ nullptr, nullptr, m_nCapacity };
			SIR_CHECK( this->initialize_inline( table, nullptr ) );
			m_pControl = table.pControl;
			m_pEntries = table.pEntries;
			for ( uint32_t i = rOther.next_live_slot( 0, m_nCapacity ); i < m_nCapacity; i = rOther.next_live_slot( i + 1, m_nCapacity ) ) {
				SIRLifetimeOps<Entry>::relocate( m_pEntries + i, rOther.m_pEntries + i, 1 );
				SIRLifetimeOps<Entry>::destroy_source_after_relocate( rOther.m_pEntries + i, 1 );
			}
			memcpy( m_pControl, rOther.m_pControl, SIRHashProbe::allocated_control_bytes<COMPACT>( m_nCapacity ) );
		} else {
			m_pControl = rOther.m_pControl;
			m_pEntries = rOther.m_pEntries;
		}
		rOther.m_pControl = nullptr;
		rOther.m_pEntries = nullptr;
		rOther.m_nCapacity = 0;
		rOther.m_nSize = 0;
		rOther.m_nDeleted = 0;
	}

public:
	void free_table( void *pBlock, uint32_t nCapacity ) const noexcept
	{
		if ( !this->owns_inline( pBlock ) ) {
			SIRHashProbe::release_table<COMPACT, Entry>( m_pAllocator, pBlock, nCapacity );
		}
	}

	bool owns_address( const void *pAddress ) const noexcept
	{
		return SIRHashProbe::owns_address<COMPACT, Entry>( m_pControl, m_nCapacity, pAddress );
	}

	template <bool MUTATION = false>
	uint32_t locate( const K& rKey ) const
	{
		return m_nCapacity == 0 ? UINT32_MAX : locate_mixed<MUTATION>( rKey, mixed_hash( rKey ) );
	}

	template <bool MUTATION = false>
	uint32_t locate_mixed( const K& rKey, size_t nMixed ) const
	{
		return SIRHashProbe::locate_mixed<COMPACT, GROUP, PROBE, MUTATION>( m_pControl, m_nCapacity, nMixed, GroupMatch{ m_pEntries, m_equal, rKey } );
	}

	bool rehash( uint32_t nCapacity )
	{
		SIRHashProbe::TablePlane<Entry> table{ nullptr, nullptr, nCapacity };
		( void )this->initialize_inline( table, m_pControl );
		const bool eResult =
			SIRHashProbe::try_rehash_table<COMPACT, GROUP, MIX, PROBE, RehashKey>( m_pAllocator, { m_pControl, m_pEntries, m_nCapacity }, table, m_hash );
		if ( !eResult ) {
			return eResult;
		}
		m_nDeleted = 0;
		free_table( m_pControl, m_nCapacity );
		m_pControl = table.pControl;
		m_pEntries = table.pEntries;
		m_nCapacity = table.nCapacity;
		return true;
	}

	bool erase_slot( uint32_t iSlot )
	{
		if ( iSlot == UINT32_MAX ) {
			return false;
		}
		m_pEntries[iSlot].~Entry();
		m_nDeleted += SIRHashProbe::erase_control<COMPACT, PROBE>( m_pControl, iSlot, m_nCapacity );
		--m_nSize;
		return true;
	}

	struct InsertPosition
	{
		size_t nMixed;
		uint32_t iBucket = UINT32_MAX;
		uint32_t iDeleted = UINT32_MAX;
		uint8_t nFingerprint;
	};

	bool probe_position( const K& rKey, InsertPosition& rPosition ) const
	{
		if ( m_nCapacity == 0 ) {
			return false;
		}
		SIRHashProbe::GroupCursor cursor{ m_pControl, m_nCapacity, static_cast<uint32_t>( rPosition.nMixed ) & ( m_nCapacity - 1 ), 0, rPosition.nFingerprint };
		const bool bFound = SIRHashProbe::probe_insert<COMPACT, GROUP, PROBE>( cursor, rPosition.iDeleted, GroupMatch{ m_pEntries, m_equal, rKey } );
		rPosition.iBucket = cursor.iBucket;
		return bFound;
	}

	void publish_slot( const InsertPosition& rPosition ) noexcept
	{
		const uint32_t iSlot = rPosition.iDeleted == UINT32_MAX ? rPosition.iBucket : rPosition.iDeleted;
		m_nDeleted -= ( rPosition.iDeleted != UINT32_MAX );
		SIRHashProbe::publish_control<COMPACT>( m_pControl, iSlot, m_nCapacity, rPosition.nFingerprint );
		++m_nSize;
	}

	bool insertion_capacity( uint32_t& nNeeded, uint32_t& nCapacity ) const noexcept
	{
		const bool eResult = SIRHashProbe::capacity_for_count<COMPACT>( m_nSize + 1, &nNeeded );
		if ( !eResult ) {
			return eResult;
		}
		nCapacity = nNeeded > m_nCapacity ? nNeeded : m_nCapacity;
		if ( m_nCapacity == 0 && INLINE == 0 ) {
			nCapacity = SIRHashProbe::first_insert_capacity<Entry>( nCapacity );
		}
		return eResult;
	}

	bool rebuild_for_insert( uint32_t nNeeded, uint32_t nCapacity )
	{
		bool eResult = rehash( nCapacity );
		if ( !eResult && m_nCapacity == 0 && nCapacity != nNeeded ) {
			eResult = rehash( nNeeded );
		}
		return eResult;
	}

	// Find the next live slot in a bounded physical range. The owning map or
	// set performs insertion and erasure explicitly.
	uint32_t next_live_slot( uint32_t iSlot, uint32_t iEnd ) const noexcept
	{
		while ( iSlot < iEnd ) {
			const uint32_t nRemaining = iEnd - iSlot;
			const uint32_t nGroup = nRemaining < 32 ? nRemaining : 32;
			const uint32_t nLive = SIRHashProbe::occupied_mask<COMPACT, GROUP>( m_pControl, iSlot, nGroup );
			if ( nLive != 0 ) {
				return iSlot + SIRBitOps::firstBit32( nLive );
			}
			iSlot += nGroup;
		}
		return iEnd;
	}

	using size_type = uint32_t;

	constexpr uint32_t size() const noexcept
	{
		return m_nSize;
	}

	constexpr uint32_t capacity() const noexcept
	{
		return m_nCapacity;
	}

	constexpr bool empty() const noexcept
	{
		return m_nSize == 0;
	}

	constexpr float load_factor() const noexcept
	{
		return m_nCapacity == 0 ? 0.0f : static_cast<float>( m_nSize ) / m_nCapacity;
	}

	size_type count( const K& rKey ) const
	{
		return contains( rKey ) ? 1 : 0;
	}

	bool contains( const K& rKey ) const
	{
		return locate( rKey ) != UINT32_MAX;
	}

	size_t mixed_hash( const K& rKey ) const
	{
		return SIRHashMix::mixKey<MIX, K>( m_hash, rKey );
	}

	SIRContainerFootprint footprint() const noexcept
	{
		size_t nOffset = 0, nBytes = 0;
		if ( m_nCapacity != 0 ) {
			SIRHashProbe::table_layout<COMPACT, Entry>( m_nCapacity, &nOffset, &nBytes );
		}
		return { this->inline_bytes(), this->owns_inline( m_pControl ) ? 0 : nBytes, 0, 0, static_cast<uint64_t>( m_nSize * sizeof( Entry ) ) };
	}

	bool reserve( uint32_t nElements )
	{
		if ( nElements <= m_nSize ) {
			return true;
		}
		uint32_t nRequired = 0;
		const bool eResult = SIRHashProbe::capacity_for_count<COMPACT>( nElements, &nRequired );
		if ( !eResult ) {
			return eResult;
		}
		return nRequired <= m_nCapacity ? true : rehash( nRequired );
	}

	bool shrink_to_fit()
	{
		if ( m_nSize == 0 ) {
			clear();
			free_table( m_pControl, m_nCapacity );
			m_pControl = nullptr;
			m_pEntries = nullptr;
			m_nCapacity = 0;
			return true;
		}
		uint32_t nRequired = 0;
		const bool eResult = SIRHashProbe::capacity_for_count<COMPACT>( m_nSize, &nRequired );
		if ( !eResult ) {
			return eResult;
		}
		if ( m_nDeleted == 0 && ( nRequired == m_nCapacity || this->owns_inline( m_pControl ) ) ) {
			return true;
		}
		return rehash( nRequired );
	}

	void clear() noexcept
	{
		SIRHashProbe::clear_table<COMPACT, GROUP>( m_pControl, m_pEntries, m_nCapacity );
		m_nSize = m_nDeleted = 0;
	}
};

#endif // __SIR_FLATHASHSTORAGE_H__
