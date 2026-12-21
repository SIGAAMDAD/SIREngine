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

#ifndef __SIR_SPLITINTEGERHASHMAP_H__
#define __SIR_SPLITINTEGERHASHMAP_H__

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

// Split SIMD key/value buckets with key-retaining tombstones. Present bits
// are monotonic until rebuild, preserving probe termination after erasure.
template <typename Key, typename Value, uint32_t Width>
class SIRSplitIntegerHashMap
{
public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	static_assert( sizeof( Key ) <= 4 && sizeof( Value ) <= 2 && std::is_unsigned<Key>::value && std::is_unsigned<Value>::value,
		"Narrow unsigned integers required" );
	static_assert( Width == 8 || Width == 16, "Unsupported group width" );
	static constexpr Value INVALID = Value( -1 );

	explicit SIRSplitIntegerHashMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator ),
		  m_groups( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = true;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRSplitIntegerHashMap, CAN_FALLIBLE_COPY>::Type;

	SIRSplitIntegerHashMap( CopyArgument rOther )
		: SIRSplitIntegerHashMap( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRSplitIntegerHashMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRSplitIntegerHashMap( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRSplitIntegerHashMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRSplitIntegerHashMap *pDestination, const SIRSplitIntegerHashMap& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRSplitIntegerHashMap( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRSplitIntegerHashMap();
		return false;
	}

	bool try_copy_from( const SIRSplitIntegerHashMap& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Storage cannot be cloned" );
		if ( this == &rOther ) {
			return true;
		}
		SIRSplitIntegerHashMap replacement( m_pAllocator );
		if ( !replacement.m_groups.try_copy_from( rOther.m_groups ) ) {
			return false;
		}
		replacement.m_nMask = rOther.m_nMask;
		replacement.m_nSize = rOther.m_nSize;
		replacement.m_nUsed = rOther.m_nUsed;
		*this = std::move( replacement );
		return true;
	}
	SIRSplitIntegerHashMap( SIRSplitIntegerHashMap&& rOther ) noexcept
		: SIRSplitIntegerHashMap( rOther.m_pAllocator )
	{
		*this = std::move( rOther );
	}

	SIRSplitIntegerHashMap& operator=( SIRSplitIntegerHashMap&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_groups = std::move( rOther.m_groups );
			m_nMask = std::exchange( rOther.m_nMask, 0u );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_nUsed = std::exchange( rOther.m_nUsed, 0u );
			m_pAllocator = rOther.m_pAllocator;
		}
		return *this;
	}

	~SIRSplitIntegerHashMap( void ) noexcept = default;


	static size_t mixed_hash( Key iKey ) noexcept
	{
		return SIRHashMix::narrowInteger( iKey );
	}

	bool reserve( uint32_t nCount ) noexcept
	{
		const uint32_t nSlots = SIRIntegerHashCapacity::reserve_slots( nCount, Width * 2 );
		if ( !nSlots ) {
			return false;
		}
		return nSlots > capacity() ? rebuild( nSlots ) : true;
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
		if ( m_groups.empty() ) {
			return INVALID;
		}
		const Group *pGroups = m_groups.data();
		const uint32_t iHome = uint32_t( nMixed ) & m_nMask;
		const Group& rFirst = pGroups[iHome];
		const uint32_t nMatch = match( rFirst, iKey );
		if ( ( nMatch | ( FULL ^ rFirst.nPresent ) ) != 0 ) {
			return rFirst.values[SIRBitOps::firstBit( nMatch | ( 1u << Width ) )];
		}
		const Search r = search<false>( pGroups, iKey, nMixed );
		return r.iSlot == UINT32_MAX ? INVALID : pGroups[r.iGroup].values[r.iSlot];
	}

	SIR_FORCEINLINE bool try_insert_or_assign_prepared( Key iKey, Value iValue ) noexcept
	{
		if ( iValue == INVALID ) {
			return false;
		}
		if ( m_groups.empty() ) {
			return false;
		}
		const Search r = search<true>( m_groups.data(), iKey, mixed_hash( iKey ) );
		if ( r.iSlot != UINT32_MAX ) {
			Group& rGroup = m_groups.data()[r.iGroup];
			const uint32_t nBit = 1u << r.iSlot;
			if ( rGroup.nLive & nBit ) {
				rGroup.values[r.iSlot] = iValue;
				return true;
			}
			if ( m_nSize >= capacity() / 2 ) {
				return false;
			}
			rGroup.values[r.iSlot] = iValue;
			rGroup.nLive |= nBit;
			++m_nSize;
			return true;
		}
		if ( r.iFree == UINT32_MAX ) {
			return false;
		}
		Group& rGroup = m_groups.data()[r.iFree];
		const uint32_t iSlot = SIRBitOps::firstBit( FULL & ~rGroup.nLive );
		const uint32_t nBit = 1u << iSlot;
		const uint32_t nNew = m_nSize + 1;
		const uint32_t nUsed = m_nUsed + uint32_t( !( rGroup.nPresent & nBit ) );
		if ( nNew > capacity() / 2 || nUsed > capacity() - capacity() / 8 ) {
			return false;
		}
		rGroup.keys[iSlot] = uint32_t( iKey );
		rGroup.values[iSlot] = iValue;
		rGroup.nPresent |= nBit;
		rGroup.nLive |= nBit;
		m_nSize = nNew;
		m_nUsed = nUsed;
		return true;
	}

	bool insert_or_assign( Key iKey, Value iValue ) noexcept
	{
		if ( iValue == INVALID ) {
			return false;
		}
		if ( try_insert_or_assign_prepared( iKey, iValue ) ) {
			return true;
		}
		const uint32_t nNew = SIRIntegerHashCapacity::growth_slots( capacity(), m_nSize, Width * 2 );
		if ( !nNew ) {
			return false;
		}
		const bool eRebuild = rebuild( nNew );
		return eRebuild ? try_insert_or_assign_prepared( iKey, iValue ) : eRebuild;
	}

	SIR_FORCEINLINE bool erase( Key iKey ) noexcept
	{
		if ( m_groups.empty() ) {
			return false;
		}
		const Search r = search<false>( m_groups.data(), iKey, mixed_hash( iKey ) );
		if ( r.iSlot == UINT32_MAX ) {
			return false;
		}
		Group& rGroup = m_groups.data()[r.iGroup];
		const uint32_t nBit = 1u << r.iSlot;
		const bool bLive = ( rGroup.nLive & nBit ) != 0;
		rGroup.nLive &= ~nBit;
		rGroup.values[r.iSlot] = INVALID;
		m_nSize -= uint32_t( bLive );
		return bLive;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	uint32_t capacity( void ) const noexcept
	{
		return uint32_t( m_groups.size() ) * Width;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return { 0, uint64_t( m_groups.capacity() ) * sizeof( Group ), 0, 0, uint64_t( m_nSize ) * ( sizeof( Key ) + sizeof( Value ) ) };
	}

	void clear( void ) noexcept
	{
		if ( !m_groups.empty() ) {
			memset( m_groups.data(), 0, size_t( m_groups.size() ) * sizeof( Group ) );
		}
		for ( uint32_t i = 0; i < m_groups.size(); ++i ) {
			m_groups.data()[i].values[Width] = INVALID;
		}
		m_nSize = 0;
		m_nUsed = 0;
	}

private:
	static constexpr uint32_t FULL = ( 1u << Width ) - 1;

	struct alignas( Width * sizeof( uint32_t ) ) Group
	{
		uint32_t keys[Width];
		Value values[Width + 1];
		uint32_t nPresent;
		uint32_t nLive;
	};

	struct Search
	{
		uint32_t iGroup;
		uint32_t iSlot;
		uint32_t iFree;
	};

	static SIR_FORCEINLINE uint32_t match( const Group& rGroup, Key iKey ) noexcept
	{
		return SIRSIMD::getKernels().matchU32Mask( rGroup.keys, Width, uint32_t( iKey ) ) & rGroup.nPresent;
	}

	template <bool Insert>
	SIR_FORCEINLINE Search search( const Group *pGroups, Key iKey, size_t nHash ) const noexcept
	{
		const uint32_t iHome = uint32_t( nHash ) & m_nMask;
		uint32_t iFree = UINT32_MAX;
		const Group& rFirst = pGroups[iHome];
		uint32_t nMatch = match( rFirst, iKey );
		if ( nMatch ) {
			return { iHome, SIRBitOps::firstBit( nMatch ), iFree };
		}
		if constexpr ( Insert ) {
			if ( rFirst.nLive != FULL ) {
				iFree = iHome;
			}
		}
		const bool bStop = rFirst.nPresent != FULL;
		if ( !bStop ) {
			for ( uint32_t i = 1; i <= m_nMask; ++i ) {
				const uint32_t iGroup = ( iHome + i ) & m_nMask;
				const Group& rGroup = pGroups[iGroup];
				nMatch = match( rGroup, iKey );
				if ( nMatch ) {
					return { iGroup, SIRBitOps::firstBit( nMatch ), iFree };
				}
				if constexpr ( Insert ) {
					if ( iFree == UINT32_MAX && rGroup.nLive != FULL ) {
						iFree = iGroup;
					}
				}
				if ( rGroup.nPresent != FULL ) {
					break;
				}
			}
		}
		return { UINT32_MAX, UINT32_MAX, iFree };
	}

	bool rebuild( uint32_t nSlots ) noexcept
	{
		SIRSplitIntegerHashMap staged( m_pAllocator );
		const bool eResult = staged.m_groups.resize( nSlots / Width );
		if ( !eResult ) {
			return eResult;
		}
		staged.m_nMask = nSlots / Width - 1;
		for ( uint32_t i = 0; i < staged.m_groups.size(); ++i ) {
			staged.m_groups.data()[i].values[Width] = INVALID;
		}
		for ( uint32_t i = 0; i < m_groups.size(); ++i ) {
			const Group& rGroup = m_groups.data()[i];
			for ( uint32_t nLive = rGroup.nLive; nLive; nLive &= nLive - 1 ) {
				const uint32_t j = SIRBitOps::firstBit( nLive );
				const bool eInsert = staged.try_insert_or_assign_prepared( Key( rGroup.keys[j] ), rGroup.values[j] );
				if ( !eInsert ) {
					return eInsert;
				}
			}
		}
		m_groups = std::move( staged.m_groups );
		m_nMask = staged.m_nMask;
		m_nUsed = staged.m_nUsed;
		return eResult;
	}

	const SIRContainerAllocator *m_pAllocator;
	SIRVector<Group, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT> m_groups;
	uint32_t m_nMask = 0;
	uint32_t m_nSize = 0;
	uint32_t m_nUsed = 0;
};
#endif // __SIR_SPLITINTEGERHASHMAP_H__
