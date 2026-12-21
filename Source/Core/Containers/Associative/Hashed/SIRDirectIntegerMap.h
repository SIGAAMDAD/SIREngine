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

#ifndef __SIR_DIRECTINTEGERMAP_H__
#define __SIR_DIRECTINTEGERMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>
#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Algorithms/SIRBitWords.h>
#include <Core/Base/SIRIndexViewOps.h>

#include <limits.h>
#include <new>
#include <stdint.h>
#include <type_traits>
#include <utility>
#include <Core/Containers/Detail/SIRLifetimeOps.h>

// Direct-address storage for a bounded, unsigned integer key domain.
// One allocation contains a compact live-bit plane followed by raw value slots.
// Values are constructed only for occupied slots; no sentinel value is reserved.
template <typename T, typename Key = uint32_t>
class SIRDirectIntegerMap
{
	static_assert( std::is_integral<Key>::value && std::is_unsigned<Key>::value && !std::is_same<Key, bool>::value,
		"SIRDirectIntegerMap keys must be unsigned integers" );
	static_assert( std::is_nothrow_destructible<T>::value, "Container values must have noexcept destruction" );

public:
	explicit SIRDirectIntegerMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator )
	{
	}

	~SIRDirectIntegerMap( void ) noexcept
	{
		reset();
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<T>::CAN_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRDirectIntegerMap, CAN_FALLIBLE_COPY>::Type;

	SIRDirectIntegerMap( CopyArgument rOther )
		: SIRDirectIntegerMap( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRDirectIntegerMap( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRDirectIntegerMap( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRDirectIntegerMap& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRDirectIntegerMap *pDestination, const SIRDirectIntegerMap& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRDirectIntegerMap( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRDirectIntegerMap();
		return false;
	}

	constexpr const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

	bool try_copy_from( const SIRDirectIntegerMap& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Element cannot be copied" );
		if ( this == &rOther ) {
			return true;
		}
		SIRDirectIntegerMap replacement( m_pAllocator );
		if ( rOther.m_nCapacity != 0 && !replacement.initialize( rOther.m_nFirstKey, rOther.m_nCapacity ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < rOther.m_nCapacity; ++i ) {
			if ( rOther.is_occupied( i ) ) {
				const T *pValue = rOther.find( Key( rOther.m_nFirstKey + i ) );
				if ( !SIRLifetimeCopyTraits<T>::try_construct( static_cast<T *>( replacement.get_raw_slot( i ) ), *pValue ) ) {
					return false;
				}
				replacement.m_pWords[i >> 6] |= uint64_t( 1 ) << ( i & 63u );
				++replacement.m_nSize;
			}
		}
		*this = std::move( replacement );
		return true;
	}


	SIRDirectIntegerMap( SIRDirectIntegerMap&& rOther ) noexcept
	{
		move_from( rOther );
	}

	SIRDirectIntegerMap& operator=( SIRDirectIntegerMap&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			reset();
			move_from( rOther );
		}
		return *this;
	}

	bool initialize( Key nFirstKey, uint32_t nCapacity ) noexcept
	{
		if ( m_pMemory != nullptr || nCapacity == 0 ) {
			return false;
		}
		if ( static_cast<uint64_t>( nCapacity - 1u ) > static_cast<uint64_t>( static_cast<Key>( ~Key( 0 ) ) ) - nFirstKey ) {
			return false;
		}
		const size_t nWords = ( static_cast<size_t>( nCapacity ) + 63u ) / 64u;
		size_t nWordBytes = 0;
		SIRRawStorage::Layout layout;
		if ( !SIRArithmeticOps::checkedMultiply( nWords, sizeof( uint64_t ), &nWordBytes ) ||
			 !SIRRawStorage::appendPlane<T>( nWordBytes, nCapacity, layout ) ) {
			return false;
		}
		constexpr size_t ALIGNMENT = alignof( T ) > alignof( uint64_t ) ? alignof( T ) : alignof( uint64_t );
		const size_t nOffset = layout.nOffset;
		const size_t nBytes = layout.nBytes;
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, ALIGNMENT, &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		memset( pMemory, 0, nWordBytes );
		m_pMemory = pMemory;
		m_pWords = static_cast<uint64_t *>( pMemory );
		m_pValueBytes = static_cast<unsigned char *>( pMemory ) + nOffset;
		m_nAllocationBytes = nBytes;
		m_nCapacity = nCapacity;
		m_nFirstKey = nFirstKey;
		return true;
	}

	template <typename... Args>
	bool emplace( Key nKey, Args&&...rArgs ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, Args...>::value, "Values must construct without throwing" );
		const uint32_t iIndex = index( nKey );
		if ( iIndex == UINT32_MAX ) {
			return false;
		}
		const uint64_t nMask = uint64_t( 1 ) << ( iIndex & 63u );
		uint64_t& rWord = m_pWords[iIndex >> 6];
		if ( ( rWord & nMask ) != 0 ) {
			return false;
		}
		SIRLifetimeOps<T>::construct( get_raw_slot( iIndex ), std::forward<Args>( rArgs )... );
		rWord |= nMask;
		++m_nSize;
		return true;
	}

	bool insert( Key nKey, const T& rValue ) noexcept
	{
		return emplace( nKey, rValue );
	}

	bool insert( Key nKey, T&& rValue ) noexcept
	{
		return emplace( nKey, std::move( rValue ) );
	}

	T *find( Key nKey ) noexcept
	{
		return find_slot( nKey );
	}

	const T *find( Key nKey ) const noexcept
	{
		return find_slot( nKey );
	}

	bool contains( Key nKey ) const noexcept
	{
		return is_occupied( index( nKey ) );
	}

	T& at( Key nKey )
	{
		T *pValue = find( nKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRDirectIntegerMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	const T& at( Key nKey ) const
	{
		const T *pValue = find( nKey );
		if ( pValue == nullptr ) {
			SIR_ASSERT( pValue != nullptr && "SIRDirectIntegerMap::at: key not found" );
			std::abort();
		}
		return *pValue;
	}

	using key_type = Key;
	using mapped_type = T;
	using size_type = uint32_t;

	uint32_t count( Key nKey ) const noexcept
	{
		return contains( nKey ) ? 1u : 0u;
	}

	T get_or( Key nKey, const T& rFallback ) const
	{
		const T *pValue = find( nKey );
		return pValue != nullptr ? *pValue : rFallback;
	}

	template <typename... Args>
	bool try_emplace( Key nKey, Args&&...rArgs ) noexcept
	{
		return emplace( nKey, std::forward<Args>( rArgs )... );
	}

	bool try_get_or_insert( Key nKey, T **ppValue ) noexcept
	{
		if ( ppValue == nullptr ) {
			return false;
		}
		*ppValue = find( nKey );
		if ( *ppValue != nullptr ) {
			return true;
		}
		if ( !emplace( nKey ) ) {
			return false;
		}
		*ppValue = find( nKey );
		return true;
	}

	T& operator[]( Key nKey )
	{
		T *pValue = nullptr;
		const bool bReady = try_get_or_insert( nKey, &pValue );
		if ( !bReady ) {
			SIR_ASSERT( bReady && "SIRDirectIntegerMap::operator[]: invalid key or uninitialized domain" );
			std::abort();
		}
		return *pValue;
	}

	bool insert_or_assign( Key nKey, const T& rValue )
	{
		T *pValue = find( nKey );
		if ( pValue != nullptr ) {
			*pValue = rValue;
			return true;
		}
		return insert( nKey, rValue );
	}

	bool erase( Key nKey ) noexcept
	{
		const uint32_t iIndex = index( nKey );
		if ( !is_occupied( iIndex ) ) {
			return false;
		}
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			SIRLifetimeOps<T>::destroy_one( reinterpret_cast<T *>( get_raw_slot( iIndex ) ) );
		}
		SIRBitWords::clear( m_pWords, iIndex );
		--m_nSize;
		return true;
	}

	void clear( void ) noexcept
	{
		if ( m_nSize == 0 ) {
			return;
		}
		const size_t nWords = ( static_cast<size_t>( m_nCapacity ) + 63u ) / 64u;
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			for ( size_t iWord = 0; iWord < nWords; ++iWord ) {
				uint64_t nOccupied = m_pWords[iWord];
				while ( nOccupied != 0 ) {
					const uint32_t iSlot = static_cast<uint32_t>( iWord * 64u + SIRBitOps::firstBit( nOccupied ) );
					SIRLifetimeOps<T>::destroy_one( reinterpret_cast<T *>( get_raw_slot( iSlot ) ) );
					nOccupied &= nOccupied - 1u;
				}
			}
		}
		memset( m_pWords, 0, nWords * sizeof( uint64_t ) );
		m_nSize = 0;
	}

	void reset( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			clear();
		}
		m_nSize = 0;
		if ( m_pMemory != nullptr ) {
			constexpr size_t ALIGNMENT = alignof( T ) > alignof( uint64_t ) ? alignof( T ) : alignof( uint64_t );
			SIRRawStorage::deallocate( m_pAllocator, m_pMemory, m_nAllocationBytes, ALIGNMENT );
		}
		m_pMemory = nullptr;
		m_pValueBytes = nullptr;
		m_pWords = nullptr;
		m_nCapacity = 0;
		m_nAllocationBytes = 0;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	constexpr Key first_key( void ) const noexcept
	{
		return m_nFirstKey;
	}

	constexpr size_t retained_bytes( void ) const noexcept
	{
		return m_nAllocationBytes;
	}

private:
	SIR_FORCEINLINE T *find_slot( Key nKey ) const noexcept
	{
		if constexpr ( sizeof( Key ) > sizeof( uint32_t ) ) {
			if ( nKey < m_nFirstKey ) {
				return nullptr;
			}
		}
		const uint64_t nOffset = static_cast<uint64_t>( nKey ) - static_cast<uint64_t>( m_nFirstKey );
		if ( nOffset >= m_nCapacity ) {
			return nullptr;
		}
		const uint32_t iIndex = static_cast<uint32_t>( nOffset );
		return SIRBitWords::test_bit( m_pWords, iIndex ) ? std::launder( reinterpret_cast<T *>( get_raw_slot( iIndex ) ) ) : nullptr;
	}

	constexpr uint32_t index( Key nKey ) const noexcept
	{
		return SIRIndexOps::bounded_index( nKey, m_nFirstKey, m_nCapacity );
	}

	bool is_occupied( uint32_t iIndex ) const noexcept
	{
		return iIndex != UINT32_MAX && SIRBitWords::is_occupied( m_pWords, iIndex );
	}

	constexpr void *get_raw_slot( uint32_t iIndex ) const noexcept
	{
		return m_pValueBytes + static_cast<size_t>( iIndex ) * sizeof( T );
	}

	void move_from( SIRDirectIntegerMap& rOther ) noexcept
	{
		m_pAllocator = rOther.m_pAllocator;
		m_pMemory = rOther.m_pMemory;
		m_pWords = rOther.m_pWords;
		m_pValueBytes = rOther.m_pValueBytes;
		m_nFirstKey = rOther.m_nFirstKey;
		m_nCapacity = rOther.m_nCapacity;
		m_nSize = rOther.m_nSize;
		m_nAllocationBytes = rOther.m_nAllocationBytes;
		rOther.m_pMemory = nullptr;
		rOther.m_pWords = nullptr;
		rOther.m_pValueBytes = nullptr;
		rOther.m_nCapacity = 0;
		rOther.m_nSize = 0;
		rOther.m_nAllocationBytes = 0;
	}

	const SIRContainerAllocator *m_pAllocator = nullptr;
	void *m_pMemory = nullptr;
	uint64_t *m_pWords = nullptr;
	unsigned char *m_pValueBytes = nullptr;
	Key m_nFirstKey = 0;
	uint32_t m_nCapacity = 0;
	uint32_t m_nSize = 0;
	size_t m_nAllocationBytes = 0;
};

#endif // __SIR_DIRECTINTEGERMAP_H__
