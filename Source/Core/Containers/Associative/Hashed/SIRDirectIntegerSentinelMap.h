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

#ifndef __SIR_DIRECTINTEGERSENTINELMAP_H__
#define __SIR_DIRECTINTEGERSENTINELMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Algorithms/SIRMemoryOps.h>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Containers/Sequences/SIRVectorAppendWriter.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRContainerCount.h>
#include <type_traits>
#include <stdint.h>
#include <Core/Containers/Detail/SIRContiguousOps.h>

// Fixed, zero-based integer domain. EMPTY_VALUE is reserved for unmapped slots.
template <typename T, T EMPTY_VALUE = T( 0 ), typename Key = uint32_t, bool SentinelSlot = false, bool TrackCount = true, uint32_t CountShards = 1>
class SIRDirectIntegerSentinelMap
{
public:
	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_values.get_allocator();
	}

	static_assert( std::is_integral<T>::value, "Sentinel storage requires an integral value" );
	static_assert( std::is_integral<Key>::value && std::is_unsigned<Key>::value, "Keys must be unsigned integers" );

	explicit SIRDirectIntegerSentinelMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_values( pAllocator )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRDirectIntegerSentinelMap, CAN_FALLIBLE_COPY>::Type;

	SIRDirectIntegerSentinelMap( CopyArgument rOther )
		: SIRDirectIntegerSentinelMap( rOther.m_values.get_allocator() )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRDirectIntegerSentinelMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRDirectIntegerSentinelMap( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRDirectIntegerSentinelMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRDirectIntegerSentinelMap *pDestination, const SIRDirectIntegerSentinelMap& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRDirectIntegerSentinelMap( rSource.m_values.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRDirectIntegerSentinelMap();
		return false;
	}

	bool try_copy_from( const SIRDirectIntegerSentinelMap& rOther ) noexcept
	{
		if ( !m_values.try_copy_from( rOther.m_values ) ) {
			return false;
		}
		m_nCapacity = rOther.m_nCapacity;
		m_nSize = rOther.m_nSize;
		return true;
	}


	SIRDirectIntegerSentinelMap( SIRDirectIntegerSentinelMap&& rOther ) noexcept
		: m_values( std::move( rOther.m_values ) ),
		  m_nSize( rOther.m_nSize ),
		  m_nCapacity( rOther.m_nCapacity )
	{
		rOther.m_nSize.clear();
		rOther.m_nCapacity = 0;
	}

	SIRDirectIntegerSentinelMap& operator=( SIRDirectIntegerSentinelMap&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			m_values = std::move( rOther.m_values );
			m_nSize = rOther.m_nSize;
			m_nCapacity = rOther.m_nCapacity;
			rOther.m_nSize.clear();
			rOther.m_nCapacity = 0;
		}
		return *this;
	}

	~SIRDirectIntegerSentinelMap( void ) noexcept = default;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( m_nCapacity != 0 || nCapacity == 0 ) {
			return false;
		}
		if constexpr ( SentinelSlot ) {
			if ( nCapacity == UINT32_MAX ) {
				return false;
			}
		}
		const uint32_t nSlots = nCapacity + uint32_t( SentinelSlot );
		if constexpr ( EMPTY_VALUE == T( 0 ) ) {
			const bool eResult = m_values.resize( nSlots );
			if ( !eResult ) {
				return eResult;
			}
		} else {
			SIRVectorAppendWriter<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT> writer( m_values );
			const bool eResult = writer.try_begin_append( nSlots );
			if ( !eResult ) {
				return eResult;
			}
			for ( uint32_t iSlot = 0; iSlot < nSlots; ++iSlot ) {
				writer.emplace_next_reserved( EMPTY_VALUE );
			}
			const bool eCommit = writer.commit();
			if ( !eCommit ) {
				return eCommit;
			}
		}
		m_nCapacity = nCapacity;
		return true;
	}

	SIR_FORCEINLINE bool set( Key nKey, T nValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( nKey < m_nCapacity && nValue != EMPTY_VALUE, false );
		if constexpr ( TrackCount ) {
			exchange_unchecked( nKey, nValue );
		} else {
			m_values.data()[uint32_t( nKey )] = nValue;
		}
		return true;
	}

	SIR_FORCEINLINE constexpr bool erase( Key nKey ) noexcept
	{
		if ( nKey >= m_nCapacity ) {
			return false;
		}
		return exchange_unchecked( nKey, EMPTY_VALUE ) != EMPTY_VALUE;
	}

	// Caller proves the key is in range; sentinel is permitted for removal.
	SIR_FORCEINLINE constexpr T exchange_unchecked( Key nKey, T nValue ) noexcept
	{
		T& rSlot = m_values.data()[static_cast<uint32_t>( nKey )];
		const T nOld = rSlot;
		rSlot = nValue;
		if constexpr ( TrackCount ) {
			m_nSize.at( uint32_t( nKey ) ) += uint32_t( nOld == EMPTY_VALUE ) - uint32_t( nValue == EMPTY_VALUE );
		}
		return nOld;
	}

	// The caller establishes the previous state; no read of the old slot is required.
	SIR_FORCEINLINE constexpr void insert_unmapped_unchecked( Key nKey, T nValue )
	{
		SIR_ASSERT(
			( nKey < m_nCapacity && nValue != EMPTY_VALUE && get_unchecked( nKey ) == EMPTY_VALUE ) &&
			"SIRDirectIntegerSentinelMap::insert_unmapped_unchecked: contract precondition failed" );
		m_values.data()[uint32_t( nKey )] = nValue;
		if constexpr ( TrackCount ) {
			++m_nSize.at( uint32_t( nKey ) );
		}
	}

	SIR_FORCEINLINE constexpr void replace_mapped_unchecked( Key nKey, T nValue )
	{
		SIR_ASSERT(
			( nKey < m_nCapacity && nValue != EMPTY_VALUE && get_unchecked( nKey ) != EMPTY_VALUE ) &&
			"SIRDirectIntegerSentinelMap::replace_mapped_unchecked: contract precondition failed" );
		m_values.data()[uint32_t( nKey )] = nValue;
	}

	SIR_FORCEINLINE constexpr void erase_mapped_unchecked( Key nKey )
	{
		SIR_ASSERT(
			( nKey < m_nCapacity && get_unchecked( nKey ) != EMPTY_VALUE ) &&
			"SIRDirectIntegerSentinelMap::erase_mapped_unchecked: nKey < m_nCapacity && get_unchecked( nKey ) != EMPTY_VALUE" );
		m_values.data()[uint32_t( nKey )] = EMPTY_VALUE;
		if constexpr ( TrackCount ) {
			--m_nSize.at( uint32_t( nKey ) );
		}
	}

	// Contiguous range update. Sentinel values remove mappings. All metadata is
	// validated before any write; the input must not overlap owned storage.
	bool try_set_range( uint32_t iFirst, const SIRSpan<const T>& rValues ) noexcept
	{
		if ( iFirst > m_nCapacity || rValues.size() > m_nCapacity - iFirst ) {
			return false;
		}
		if ( rValues.empty() ) {
			return true;
		}
		if ( !rValues.data() ||
			 SIRMemoryOps::rangesOverlap( rValues.data(), rValues.size_bytes(), m_values.data(), size_t( m_values.size() ) * sizeof( T ) ) ) {
			return false;
		}
		T *pSlots = m_values.data() + iFirst;
		const T *pValues = rValues.data();
		if constexpr ( TrackCount && CountShards == 1 ) {
			m_nSize.at( 0 ) = SIRAlgorithms::replaceSentinelRange( pSlots, pValues, rValues.size(), EMPTY_VALUE, m_nSize.size() );
		} else if constexpr ( TrackCount ) {
			for ( uint32_t i = 0; i < rValues.size(); ++i ) {
				exchange_unchecked( Key( iFirst + i ), pValues[i] );
			}
		} else {
			memcpy( pSlots, pValues, rValues.size_bytes() );
		}
		return true;
	}

	SIR_FORCEINLINE constexpr T get_or_empty( Key nKey ) const noexcept
	{
		return m_nCapacity != 0 ? get_non_empty( m_values.data(), m_nCapacity, nKey ) : EMPTY_VALUE;
	}

	// Equal-length, disjoint spans. Every key is checked; misses yield EMPTY_VALUE.
	// Invalid span metadata leaves the output untouched.
	bool get_batch( const SIRSpan<const Key>& rKeys, const SIRSpan<T>& rValues ) const noexcept
	{
		const bool eResult = SIRContiguousOps::validate_lookup_batch( rKeys, rValues );
		if ( !eResult || rKeys.empty() ) {
			return eResult;
		}
		const size_t nCount = rKeys.size();
		const size_t nValueBytes = nCount * sizeof( T );
		const Key *pKeys = rKeys.data();
		T *pValues = rValues.data();
		const SIRSpan<const T> entries = this->entries();
		if ( SIRMemoryOps::rangesOverlap( entries.data(), size_t( m_values.size() ) * sizeof( T ), pValues, nValueBytes ) ) {
			return false;
		}
		const uint32_t nCapacity = capacity();
		const T *pEntries = entries.data();
		if ( nCapacity == 0 ) {
			SIRAlgorithms::fill( pValues, nCount, EMPTY_VALUE );
			return true;
		}
		// Clamp invalid keys to a readable slot before loading, then select the
		// sentinel. Independent iterations permit overlapping indexed loads.
		SIRContiguousOps::lookup_batch( BatchReader{ pEntries, nCapacity }, pKeys, pValues, nCount );
		return true;
	}

	// Caller proves the index is within the initialized domain.
	SIR_FORCEINLINE constexpr T get_unchecked( Key nKey ) const noexcept
	{
		return m_values.data()[static_cast<uint32_t>( nKey )];
	}

	constexpr T get_or( Key nKey, T nFallback ) const noexcept
	{
		const T nValue = get_or_empty( nKey );
		return nValue == EMPTY_VALUE ? nFallback : nValue;
	}

	constexpr uint32_t count( Key nKey ) const noexcept
	{
		return contains( nKey ) ? 1u : 0u;
	}

	bool insert_or_assign( Key nKey, T nValue ) noexcept
	{
		return set( nKey, nValue );
	}

	constexpr bool contains( Key nKey ) const noexcept
	{
		return get_or_empty( nKey ) != EMPTY_VALUE;
	}

	// Count-free variants retain an exact size query, but it scans the domain.
	constexpr uint32_t size( void ) const noexcept
	{
		if constexpr ( TrackCount ) {
			return m_nSize.size();
		}
		uint32_t nCount = 0;
		const T *pValues = m_values.data();
		for ( uint32_t i = 0; i < m_nCapacity; ++i ) {
			nCount += uint32_t( pValues[i] != EMPTY_VALUE );
		}
		return nCount;
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	constexpr SIRSpan<const T> entries( void ) const noexcept
	{
		return SIRSpan<const T>( m_values.data(), m_nCapacity );
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_values.footprint();
	}

	void clear( void ) noexcept
	{
		if constexpr ( TrackCount ) {
			if ( m_nSize.size() == 0 ) {
				return;
			}
		}
		fill_empty();
		m_nSize.clear();
	}

private:
	struct BatchReader
	{
		const T *pEntries;
		uint32_t nCapacity;

		SIR_FORCEINLINE constexpr T resolve( Key nKey ) const noexcept
		{
			return get_non_empty( pEntries, nCapacity, nKey );
		}
	};

	// The caller has established nonzero capacity. Mask the key before the
	// load to avoid a data-dependent bounds branch for all-ones sentinels.
	static SIR_FORCEINLINE constexpr T get_non_empty( const T *pEntries, uint32_t nCapacity, Key nKey ) noexcept
	{
		if constexpr ( SentinelSlot ) {
			const uint32_t nMask = 0u - uint32_t( nKey < nCapacity );
			return pEntries[( uint32_t( nKey ) & nMask ) | ( nCapacity & ~nMask )];
		}
		if constexpr ( std::is_unsigned<T>::value && !std::is_same<T, bool>::value && EMPTY_VALUE == static_cast<T>( -1 ) ) {
			const bool bValid = nKey < nCapacity;
			const uint32_t nMask = 0u - static_cast<uint32_t>( bValid );
			const T nValue = pEntries[static_cast<uint32_t>( nKey ) & nMask];
			if constexpr ( sizeof( T ) <= sizeof( uint32_t ) ) {
				return static_cast<T>( nValue | static_cast<T>( ~nMask ) );
			}
			return static_cast<T>( nValue | static_cast<T>( T( 0 ) - static_cast<T>( !bValid ) ) );
		}
		return nKey < nCapacity ? pEntries[static_cast<uint32_t>( nKey )] : EMPTY_VALUE;
	}

	void fill_empty( void ) noexcept
	{
		if ( m_nCapacity == 0 ) {
			return;
		}
		if constexpr ( std::is_unsigned<T>::value && !std::is_same<T, bool>::value && EMPTY_VALUE == static_cast<T>( -1 ) ) {
			memset( m_values.data(), 0xff, size_t( m_values.size() ) * sizeof( T ) );
		} else {
			SIRAlgorithms::fill( m_values.data(), m_values.size(), EMPTY_VALUE );
		}
	}

	SIRVector<T, SIRContainerGrowthPolicy::SIR_CONTAINER_GROWTH_EXACT> m_values;
	SIRContainerCount<CountShards> m_nSize;
	uint32_t m_nCapacity = 0;
};

#endif // __SIR_DIRECTINTEGERSENTINELMAP_H__
