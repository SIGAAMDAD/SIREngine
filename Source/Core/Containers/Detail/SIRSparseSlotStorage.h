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

#ifndef __SIR_SPARSESLOTSTORAGE_H__
#define __SIR_SPARSESLOTSTORAGE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRBitWords.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Sequences/SIRVector.h>

// Raw sparse object storage. Occupancy is the single lifetime authority.
template <typename Entry>
class SIRSparseSlotStorage
{
public:
	explicit SIRSparseSlotStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator ),
		  m_occupied( pAllocator ),
		  m_summary( pAllocator )
	{
	}

	~SIRSparseSlotStorage( void ) noexcept
	{
		clear();
	}

	SIRSparseSlotStorage( SIRSparseSlotStorage&& rOther ) noexcept
		: m_pAllocator( rOther.m_pAllocator ),
		  m_pData( rOther.m_pData ),
		  m_nCapacity( rOther.m_nCapacity ),
		  m_occupied( std::move( rOther.m_occupied ) ),
		  m_summary( std::move( rOther.m_summary ) )
	{
		rOther.m_pData = nullptr;
		rOther.m_nCapacity = 0;
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRLifetimeCopyTraits<Entry>::CAN_COPY;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRSparseSlotStorage, CAN_FALLIBLE_COPY>::Type;

	SIRSparseSlotStorage( CopyArgument rOther )
		: SIRSparseSlotStorage( rOther.m_pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRSparseSlotStorage( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRSparseSlotStorage( pAllocator )
	{
		SIR_CHECK( try_copy_from( rOther ) );
	}

	SIRSparseSlotStorage& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	static bool try_clone_construct( SIRSparseSlotStorage *pDestination, const SIRSparseSlotStorage& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRSparseSlotStorage( rSource.m_pAllocator );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRSparseSlotStorage();
		return false;
	}

	bool try_copy_from( const SIRSparseSlotStorage& rOther ) noexcept
	{
		if ( this == &rOther ) {
			return true;
		}
		SIRSparseSlotStorage replacement( m_pAllocator );
		if ( rOther.m_nCapacity != 0 && !replacement.resize( rOther.m_nCapacity ) ) {
			return false;
		}
		for ( uint32_t i = 0; i < rOther.m_nCapacity; ++i ) {
			if ( rOther.has_value( i ) ) {
				if ( !SIRLifetimeCopyTraits<Entry>::try_construct( replacement.m_pData + i, rOther[i] ) ) {
					return false;
				}
				replacement.mark_occupied( i );
			}
		}
		*this = std::move( replacement );
		return true;
	}


	SIRSparseSlotStorage& operator=( SIRSparseSlotStorage&& rOther ) noexcept
	{
		if ( this == &rOther ) {
			return *this;
		}
		clear();
		m_pAllocator = rOther.m_pAllocator;
		m_pData = rOther.m_pData;
		m_nCapacity = rOther.m_nCapacity;
		m_occupied = std::move( rOther.m_occupied );
		m_summary = std::move( rOther.m_summary );
		rOther.m_pData = nullptr;
		rOther.m_nCapacity = 0;
		return *this;
	}

	bool resize( uint32_t nCapacity )
	{
		SIR_ASSERT( ( m_pData == nullptr ) && "SIRPackedStorageOps::resize: m_pData == nullptr" );
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( Entry ), &nBytes ) ) {
			return false;
		}
		bool eResult = m_occupied.resize( word_count( nCapacity ) );
		if ( !eResult ) {
			return eResult;
		}
		void *pMemory = nullptr;
		eResult = m_summary.resize( word_count( word_count( nCapacity ) ) );
		if ( !eResult ) {
			return eResult;
		}
		eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( Entry ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		m_pData = static_cast<Entry *>( pMemory );
		m_nCapacity = nCapacity;
		return true;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nCapacity;
	}

	constexpr Entry *data( void ) noexcept
	{
		return m_pData;
	}

	constexpr const Entry *data( void ) const noexcept
	{
		return m_pData;
	}

	constexpr uint64_t *occupied( void ) noexcept
	{
		return m_occupied.data();
	}

	constexpr const uint64_t *occupied( void ) const noexcept
	{
		return m_occupied.data();
	}

	constexpr const uint64_t *summary( void ) const noexcept
	{
		return m_summary.data();
	}

	void mark_occupied( uint32_t iSlot ) noexcept
	{
		const uint32_t iWord = iSlot / 64;
		SIRBitWords::mark( m_occupied.data(), iSlot );
		SIRBitWords::mark( m_summary.data(), iWord );
	}

	void construct_range( uint32_t iSlot, const Entry *pEntries, uint32_t nCount )
	{
		SIR_ASSERT( ( iSlot <= m_nCapacity && nCount <= m_nCapacity - iSlot ) && "SIRPackedStorageOps::construct_range: iSlot <= m_nCapacity && nCount <= m_nCapacity - iSlot" );
		if ( nCount == 0 ) {
			return;
		}
		if constexpr ( std::is_nothrow_copy_constructible<Entry>::value ) {
			SIRLifetimeOps<Entry>::copy_construct_range( m_pData + iSlot, pEntries, nCount );
			mark_range( iSlot, nCount );
		} else {
			for ( uint32_t i = 0; i < nCount; ++i ) {
				construct_at( iSlot + i, pEntries[i] );
				mark_occupied( iSlot + i );
			}
		}
	}

	void mark_range( uint32_t iSlot, uint32_t nCount ) noexcept
	{
		SIRBitWords::mark_range( m_occupied.data(), m_summary.data(), iSlot, nCount );
	}

	uint32_t next_occupied( uint32_t iStart ) const noexcept
	{
		if ( iStart >= m_nCapacity ) {
			return m_nCapacity;
		}
		const uint32_t iWord = iStart / 64;
		const uint64_t nMask = m_occupied[iWord] & ( UINT64_MAX << ( iStart % 64 ) );
		if ( nMask != 0 ) {
			return iWord * 64 + SIRBitWords::first_occupied( nMask );
		}
		const uint32_t iNext = SIRBitWords::find_next( summary(), iWord + 1, m_occupied.size(), true );
		return iNext == m_occupied.size() ? m_nCapacity : iNext * 64 + SIRBitWords::first_occupied( m_occupied[iNext] );
	}

	uint32_t last_occupied( void ) const noexcept
	{
		const uint32_t iWord = SIRBitWords::find_previous( summary(), 0, m_occupied.size(), true );
		return iWord == UINT32_MAX ? UINT32_MAX : iWord * 64 + SIRBitOps::lastBit( m_occupied[iWord] );
	}

	bool has_value( uint32_t iSlot ) const noexcept
	{
		return SIRBitWords::is_occupied( m_occupied.data(), iSlot );
	}

	constexpr Entry& operator[]( uint32_t iSlot ) noexcept
	{
		return *std::launder( m_pData + iSlot );
	}

	constexpr const Entry& operator[]( uint32_t iSlot ) const noexcept
	{
		return *std::launder( m_pData + iSlot );
	}

	template <typename Arg>
	void construct_at( uint32_t iSlot, Arg&& rEntry )
	{
		SIRLifetimeOps<Entry>::construct( m_pData + iSlot, std::forward<Arg>( rEntry ) );
	}

	void destroy_at( uint32_t iSlot ) noexcept
	{
		SIRLifetimeOps<Entry>::destroy_one( &( *this )[iSlot] );
	}

	void clear_occupied( uint32_t iSlot ) noexcept
	{
		const uint32_t iWord = iSlot / 64;
		SIRBitWords::clear( m_occupied.data(), iSlot );
		const uint64_t nKeep = uint64_t( 0 ) - uint64_t( m_occupied[iWord] != 0 );
		m_summary[iWord / 64] &= nKeep | ~( uint64_t( 1 ) << ( iWord % 64 ) );
	}

	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<Entry>::value ) {
			for ( uint32_t i = next_occupied( 0 ); i < m_nCapacity; ) {
				const uint32_t iEnd = SIRBitWords::find_next( occupied(), i, m_nCapacity, false );
				SIRLifetimeOps<Entry>::destroy( m_pData + i, iEnd - i );
				i = next_occupied( iEnd );
			}
		}
		SIRRawStorage::deallocate( m_pAllocator, m_pData, static_cast<size_t>( m_nCapacity ) * sizeof( Entry ), alignof( Entry ) );
		m_pData = nullptr;
		m_nCapacity = 0;
		m_occupied.clear();
		m_summary.clear();
	}

	void shift_left( uint32_t iVacant, uint32_t iLast ) noexcept
	{
		if ( iVacant == iLast ) {
			return;
		}
		if constexpr ( std::is_trivially_copyable<Entry>::value ) {
			construct_at( iVacant, std::move( ( *this )[iVacant + 1] ) );
			SIRMemoryOps::moveBytes( data() + iVacant + 1, data() + iVacant + 2, static_cast<size_t>( iLast - iVacant - 1 ) * sizeof( Entry ) );
			destroy_at( iLast );
		} else {
			for ( uint32_t i = iVacant; i < iLast; ++i ) {
				construct_at( i, std::move( ( *this )[i + 1] ) );
				destroy_at( i + 1 );
			}
		}
	}

	void shift_right( uint32_t iFirst, uint32_t iVacant ) noexcept
	{
		if ( iFirst == iVacant ) {
			return;
		}
		if constexpr ( std::is_trivially_copyable<Entry>::value ) {
			construct_at( iVacant, std::move( ( *this )[iVacant - 1] ) );
			SIRMemoryOps::moveBytes( data() + iFirst + 1, data() + iFirst, static_cast<size_t>( iVacant - iFirst - 1 ) * sizeof( Entry ) );
			destroy_at( iFirst );
		} else {
			for ( uint32_t i = iVacant; i > iFirst; --i ) {
				construct_at( i, std::move( ( *this )[i - 1] ) );
				destroy_at( i - 1 );
			}
		}
	}

private:
	static constexpr uint32_t word_count( uint32_t nCapacity ) noexcept
	{
		return SIRBitWords::word_count( nCapacity );
	}

	const SIRContainerAllocator *m_pAllocator;
	Entry *m_pData = nullptr;
	uint32_t m_nCapacity = 0;
	SIRVector<uint64_t> m_occupied;
	SIRVector<uint64_t> m_summary;
};

#endif // __SIR_SPARSESLOTSTORAGE_H__
