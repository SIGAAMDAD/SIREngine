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

#ifndef __SIR_PACKEDINTEGERHASHMAP_H__
#define __SIR_PACKEDINTEGERHASHMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>


#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Detail/SIRIntegerHashCapacity.h>
#include <Core/Hashing/SIRTypedHash.h>

// Narrow integer key/value specialization: four or eight adjacent packed entries per
// probe group, with exact key matching and an explicit occupied/tombstone bit.
// All 32-bit keys are representable; values are at most 16 bits.
template <typename Key, typename Value, uint32_t GroupWidth = 4>
class SIRPackedIntegerHashMap
{
public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	static_assert( sizeof( Key ) <= 4 && sizeof( Value ) <= 2 && std::is_unsigned<Key>::value && std::is_unsigned<Value>::value,
		"Narrow unsigned integer types required" );
	static_assert( GroupWidth == 4 || GroupWidth == 8, "Unsupported probe group width" );
	static constexpr Value INVALID = Value( -1 );

	explicit SIRPackedIntegerHashMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_groups( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPackedIntegerHashMap, CAN_FALLIBLE_COPY>::Type;

	SIRPackedIntegerHashMap( CopyArgument rOther )
		: SIRPackedIntegerHashMap( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedIntegerHashMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPackedIntegerHashMap( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRPackedIntegerHashMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRPackedIntegerHashMap *pDestination, const SIRPackedIntegerHashMap& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPackedIntegerHashMap( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRPackedIntegerHashMap();
		return false;
	}

	bool try_copy_from( const SIRPackedIntegerHashMap& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRPackedIntegerHashMap replacement( m_pAllocator );
		if ( !replacement.m_groups.try_copy_from( rOther.m_groups ) ) {
			return false;
		}
		replacement.m_nCapacity = rOther.m_nCapacity;
		replacement.m_nGroupMask = rOther.m_nGroupMask;
		replacement.m_nSize = rOther.m_nSize;
		replacement.m_nUsed = rOther.m_nUsed;
		*this = std::move( replacement );
		return true;
	}
	SIRPackedIntegerHashMap( SIRPackedIntegerHashMap&& rOther ) noexcept
		: SIRPackedIntegerHashMap( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRPackedIntegerHashMap& operator=( SIRPackedIntegerHashMap&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_groups = std::move( rOther.m_groups );
			m_nCapacity = std::exchange( rOther.m_nCapacity, 0u );
			m_nGroupMask = std::exchange( rOther.m_nGroupMask, 0u );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_nUsed = std::exchange( rOther.m_nUsed, 0u );
			m_pAllocator = rOther.m_pAllocator;
		}
		return *this;
	}

	~SIRPackedIntegerHashMap( void ) noexcept = default;


	bool reserve( uint32_t nCount ) noexcept
	{
		const uint32_t nSlots = SIRIntegerHashCapacity::reserve_slots( nCount, 8 );
		if ( !nSlots ) {
			return false;
		}
		return nSlots > m_nCapacity ? rebuild( nSlots ) : true;
	}

	static size_t mixed_hash( Key iKey ) noexcept
	{
		return SIRHashMix::narrowInteger( iKey );
	}

	SIR_FORCEINLINE Value get_or_empty( Key iKey ) const noexcept
	{
		return get_or_empty_mixed( iKey, mixed_hash( iKey ) );
	}

	bool contains( Key iKey ) const noexcept
	{
		return get_or_empty( iKey ) != INVALID;
	}

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	uint32_t count( Key iKey ) const noexcept
	{
		return contains( iKey ) ? 1u : 0u;
	}

	Value get_or( Key iKey, Value nFallback ) const noexcept
	{
		const Value nValue = get_or_empty( iKey );
		return nValue == INVALID ? nFallback : nValue;
	}

	SIR_FORCEINLINE Value get_or_empty_mixed( Key iKey, size_t nMixed ) const noexcept
	{
		if ( !m_nCapacity ) {
			return INVALID;
		}
		const uint64_t nTarget = PRESENT | uint64_t( iKey );
		const Group *pGroups = m_groups.data();
		uint32_t iGroup = uint32_t( nMixed ) & m_nGroupMask;
		for ( uint32_t i = 0; i <= m_nGroupMask; ++i ) {
			const uint64_t *pGroup = pGroups[iGroup].slots;
			bool bTerminal;
			const uint64_t nWord = select_group( pGroup, nTarget, bTerminal );
			if ( bTerminal ) {
				return Value( ( nWord >> 32 ) | uint64_t( 0u - uint32_t( !( nWord & LIVE ) ) ) );
			}
			iGroup = ( iGroup + 1 ) & m_nGroupMask;
		}
		return INVALID;
	}

	SIR_FORCEINLINE bool insert_or_assign( Key iKey, Value iValue ) noexcept
	{
		if ( iValue == INVALID ) {
			return false;
		}
		if ( try_insert_or_assign_prepared( iKey, iValue ) ) {
			return true;
		}
		return grow_and_insert( iKey, iValue );
	}

	SIR_FORCEINLINE bool try_insert_or_assign_prepared( Key iKey, Value iValue ) noexcept
	{
		if ( iValue == INVALID ) {
			return false;
		}
		if ( !m_nCapacity ) {
			return false;
		}
		const uint64_t nTarget = PRESENT | uint64_t( iKey );
		const uint64_t nEntry = LIVE | nTarget | ( uint64_t( iValue ) << 32 );
		uint32_t iGroup = uint32_t( mixed_hash( iKey ) ) & m_nGroupMask;
		uint64_t *pFirst = m_groups.data()[iGroup].slots;
		const uint32_t nFirstMatch = match_group( pFirst, KEY_MASK, nTarget );
		if ( nFirstMatch ) {
			return assign_matching_slot( pFirst[SIRBitOps::firstBit( nFirstMatch )], nEntry );
		}
		const uint32_t nFirstEmpty = match_group( pFirst, UINT64_MAX, 0 );
		if ( nFirstEmpty ) {
			if ( m_nSize >= m_nCapacity / 2 ) {
				return false;
			}
			const uint32_t nFree = ( GROUP_MASK & ~live_mask( pFirst ) );
			uint64_t& rSlot = pFirst[SIRBitOps::firstBit( nFree )];
			const bool bUnused = !rSlot;
			if ( bUnused && m_nUsed >= m_nCapacity - m_nCapacity / 8 ) {
				return false;
			}
			rSlot = nEntry;
			++m_nSize;
			m_nUsed += uint32_t( bUnused );
			return true;
		}
		const uint32_t nFirstFree = GROUP_MASK & ~live_mask( pFirst );
		uint64_t *pFree = nFirstFree ? pFirst + SIRBitOps::firstBit( nFirstFree ) : nullptr;
		iGroup = ( iGroup + 1 ) & m_nGroupMask;
		for ( uint32_t i = 0; i < m_nGroupMask; ++i ) {
			uint64_t *pGroup = m_groups.data()[iGroup].slots;
			const uint32_t nMatch = match_group( pGroup, KEY_MASK, nTarget );
			if ( nMatch ) {
				return assign_matching_slot( pGroup[SIRBitOps::firstBit( nMatch )], nEntry );
			}
			const uint32_t nFree = ( GROUP_MASK & ~live_mask( pGroup ) );
			if ( !pFree && nFree ) {
				pFree = pGroup + SIRBitOps::firstBit( nFree );
			}
			const uint32_t nEmpty = match_group( pGroup, UINT64_MAX, 0 );
			if ( nEmpty ) {
				break;
			}
			iGroup = ( iGroup + 1 ) & m_nGroupMask;
		}
		if ( !pFree || m_nSize >= m_nCapacity / 2 ) {
			return false;
		}
		if ( !*pFree && m_nUsed >= m_nCapacity - m_nCapacity / 8 ) {
			return false;
		}
		m_nUsed += uint32_t( !*pFree );
		*pFree = nEntry;
		++m_nSize;
		return true;
	}

	SIR_FORCEINLINE bool erase( Key iKey ) noexcept
	{
		if ( !m_nCapacity ) {
			return false;
		}
		const uint64_t nTarget = PRESENT | uint64_t( iKey );
		uint32_t iGroup = uint32_t( mixed_hash( iKey ) ) & m_nGroupMask;
		for ( uint32_t i = 0; i <= m_nGroupMask; ++i ) {
			uint64_t *pGroup = m_groups.data()[iGroup].slots;
			const uint32_t nMatch = match_group( pGroup, KEY_MASK, nTarget );
			if ( nMatch ) {
				uint64_t& rSlot = pGroup[SIRBitOps::firstBit( nMatch )];
				const bool bLive = ( rSlot & LIVE ) != 0;
				rSlot = nTarget;
				m_nSize -= uint32_t( bLive );
				return bLive;
			}
			if ( match_group( pGroup, UINT64_MAX, 0 ) ) {
				return false;
			}
			iGroup = ( iGroup + 1 ) & m_nGroupMask;
		}
		return false;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	constexpr SIRContainerFootprint footprint( void ) const noexcept
	{
		return { 0, uint64_t( m_nCapacity ) * sizeof( uint64_t ), 0, 0, uint64_t( m_nSize ) * ( sizeof( Key ) + sizeof( Value ) ) };
	}

	void clear( void ) noexcept
	{
		if ( m_nCapacity ) {
			memset( m_groups.data(), 0, size_t( m_nCapacity ) * sizeof( uint64_t ) );
		}
		m_nSize = 0;
		m_nUsed = 0;
	}

private:
	static constexpr uint64_t LIVE = UINT64_C( 1 ) << 63;
	static constexpr uint64_t PRESENT = UINT64_C( 1 ) << 62;
	static constexpr uint64_t KEY_MASK = PRESENT | UINT32_MAX;
	static constexpr uint32_t GROUP_MASK = ( 1u << GroupWidth ) - 1;

	static SIR_FORCEINLINE uint32_t match_group( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept
	{
		if constexpr ( GroupWidth == 8 ) {
			return SIRSIMD::getKernels().maskedEqual8( pWords, nMask, nKey );
		}
		return SIRSIMD::getKernels().maskedEqual4( pWords, nMask, nKey );
	}

	static SIR_FORCEINLINE uint64_t select_group( const uint64_t *pWords, uint64_t nKey, bool& rTerminal ) noexcept
	{
		if constexpr ( GroupWidth == 8 ) {
			return SIRSIMD::getKernels().selectPacked8( pWords, KEY_MASK, nKey, rTerminal );
		}
		return SIRSIMD::getKernels().selectPacked4( pWords, KEY_MASK, nKey, rTerminal );
	}

	static SIR_FORCEINLINE uint32_t live_mask( const uint64_t *pWords ) noexcept
	{
		if constexpr ( GroupWidth == 8 ) {
			return SIRSIMD::getKernels().signMask8( pWords );
		}
		return SIRSIMD::getKernels().signMask4( pWords );
	}

	// Erasure retains the exact key. A matching tombstone is unique and may
	// be revived in place: insertion checks every preceding group for a match
	// before selecting another vacancy, and never creates empty probe holes.
	SIR_FORCEINLINE bool assign_matching_slot( uint64_t& rSlot, uint64_t nEntry ) noexcept
	{
		const uint32_t nNewSize = m_nSize + uint32_t( !( rSlot & LIVE ) );
		if ( nNewSize > m_nCapacity / 2 ) {
			return false;
		}
		rSlot = nEntry;
		m_nSize = nNewSize;
		return true;
	}

	SIR_NOINLINE bool grow_and_insert( Key iKey, Value iValue ) noexcept
	{
		const uint32_t nNew = SIRIntegerHashCapacity::growth_slots( m_nCapacity, m_nSize, 8 );
		if ( !nNew ) {
			return false;
		}
		const bool eRebuild = rebuild( nNew );
		return eRebuild ? try_insert_or_assign_prepared( iKey, iValue ) : eRebuild;
	}

	bool rebuild( uint32_t nSlots ) noexcept
	{
		SIRPackedIntegerHashMap staged( m_pAllocator );
		const bool eResult = staged.m_groups.resize( nSlots / GroupWidth );
		if ( !eResult ) {
			return eResult;
		}
		staged.m_nGroupMask = nSlots / GroupWidth - 1;
		staged.m_nCapacity = nSlots;
		for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
			const uint64_t nEntry = m_groups.data()[i / GroupWidth].slots[i % GroupWidth];
			if ( nEntry & LIVE ) {
				const bool eInsert = staged.try_insert_or_assign_prepared( Key( nEntry ), Value( nEntry >> 32 ) );
				if ( !eInsert ) {
					return eInsert;
				}
			}
		}
		m_groups = std::move( staged.m_groups );
		m_nCapacity = staged.m_nCapacity;
		m_nGroupMask = staged.m_nGroupMask;
		m_nUsed = staged.m_nUsed;
		return eResult;
	}

	const SIRContainerAllocator *m_pAllocator;

	struct alignas( GroupWidth * sizeof( uint64_t ) ) Group
	{
		uint64_t slots[GroupWidth];
	};

	SIRVector<Group, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT> m_groups;
	uint32_t m_nCapacity = 0;
	uint32_t m_nGroupMask = 0;
	uint32_t m_nSize = 0;
	uint32_t m_nUsed = 0;
};

#endif // __SIR_PACKEDINTEGERHASHMAP_H__
