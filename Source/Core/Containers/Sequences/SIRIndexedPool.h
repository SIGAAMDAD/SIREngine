/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_INDEXEDPOOL_H__
#define __SIR_INDEXEDPOOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <cstdlib>

#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Algorithms/SIRBitOps.h>

// Page storage policy. Specialized pools may keep stable object identities
// together with dense execution-field planes in the same allocation.
template <typename T>
struct SIRIndexedPoolPageStorage
{
	static constexpr uint32_t PAGE_SIZE = 256;
	static constexpr size_t PAGE_BYTES = PAGE_SIZE * sizeof( T );
	static T *allocate( const SIRContainerAllocator *pAllocator ) noexcept
	{
		void *pStorage = nullptr;
		if ( !SIRRawStorage::tryAllocate( pAllocator, PAGE_BYTES, alignof( T ), &pStorage ) ) {
			return nullptr;
		}
		T *pData = static_cast<T *>( pStorage );
		for ( uint32_t i = 0; i < PAGE_SIZE; ++i ) {
			new ( pData + i ) T{};
		}
		return pData;
	}
	static void reset( T& rObject ) noexcept
	{
		rObject.~T();
		new ( &rObject ) T{};
	}
	static void deallocate( const SIRContainerAllocator *pAllocator, T *pData ) noexcept
	{
		for ( uint32_t i = 0; i < PAGE_SIZE; ++i ) {
			pData[i].~T();
		}
		SIRRawStorage::deallocate( pAllocator, pData, PAGE_BYTES, alignof( T ) );
	}
};

// Stable sparse indexed storage with generation tracking and incremental page reclamation.
// The caller serializes mutations. Live entries never relocate.
template <typename T, typename PageStorage = SIRIndexedPoolPageStorage<T>>
class SIRIndexedPool
{
public:
	explicit SIRIndexedPool( const SIRContainerAllocator *pAllocator ) noexcept : m_pages( pAllocator )
	{
	}
	SIRIndexedPool( const SIRIndexedPool& ) = delete;
	SIRIndexedPool& operator=( const SIRIndexedPool& ) = delete;
	SIRIndexedPool( SIRIndexedPool&& rOther ) noexcept
		: SIRIndexedPool( rOther.m_pages.get_allocator() )
	{
		*this = std::move( rOther );
	}

	SIRIndexedPool& operator=( SIRIndexedPool&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			clear();
			m_pages = std::move( rOther.m_pages );
			m_iAvailable = std::exchange( rOther.m_iAvailable, INVALID_INDEX );
			m_iEmpty = std::exchange( rOther.m_iEmpty, INVALID_INDEX );
			m_iEmptyTail = std::exchange( rOther.m_iEmptyTail, INVALID_INDEX );
			m_iTombstone = std::exchange( rOther.m_iTombstone, INVALID_INDEX );
			m_nEpoch = std::exchange( rOther.m_nEpoch, uint64_t( 0 ) );
			m_nResident = std::exchange( rOther.m_nResident, 0u );
			m_nEmptyCount = std::exchange( rOther.m_nEmptyCount, 0u );
			m_nSize = std::exchange( rOther.m_nSize, 0u );
			m_nLimit = std::exchange( rOther.m_nLimit, 0u );
		}
		return *this;
	}

	~SIRIndexedPool( void ) noexcept
	{
		clear();
	}
	SIR_FORCEINLINE T& operator[]( uint32_t i ) noexcept
	{
		return m_pages[i / PAGE_SIZE].m_pData[i % PAGE_SIZE];
	}
	SIR_FORCEINLINE const T& operator[]( uint32_t i ) const noexcept
	{
		return m_pages[i / PAGE_SIZE].m_pData[i % PAGE_SIZE];
	}
	SIR_FORCEINLINE bool contains( uint32_t i ) const noexcept
	{
		if ( i / PAGE_SIZE >= m_pages.size() ) {
			return false;
		}
		const Page& p = m_pages[i / PAGE_SIZE];
		return p.m_pData && !( p.m_szFreeBits[( i % PAGE_SIZE ) / 64] & ( UINT64_C( 1 ) << ( i % 64 ) ) );
	}
	bool try_at( uint32_t iIndex, T *& rpValue ) noexcept
	{
		rpValue = contains( iIndex ) ? m_pages.data()[iIndex / PAGE_SIZE].m_pData + iIndex % PAGE_SIZE : nullptr;
		return rpValue != nullptr;
	}

	T& at( uint32_t iIndex )
	{
		T *pValue = nullptr;
		const bool bFound = try_at( iIndex, pValue );
		if ( !bFound ) {
			SIR_ASSERT( bFound && "SIRIndexedPool::at: slot is not occupied" );
			std::abort();
		}
		return *pValue;
	}

	bool try_at( uint32_t iIndex, const T *& rpValue ) const noexcept
	{
		rpValue = contains( iIndex ) ? m_pages.data()[iIndex / PAGE_SIZE].m_pData + iIndex % PAGE_SIZE : nullptr;
		return rpValue != nullptr;
	}

	const T& at( uint32_t iIndex ) const
	{
		const T *pValue = nullptr;
		const bool bFound = try_at( iIndex, pValue );
		if ( !bFound ) {
			SIR_ASSERT( bFound && "SIRIndexedPool::at: slot is not occupied" );
			std::abort();
		}
		return *pValue;
	}

	// Empty pool only. Exact logical capacity, with all physical pages allocated
	// up front. Failed initialization leaves the pool empty and unbounded.
	bool reserve_bounded( uint32_t nCapacity ) noexcept
	{
		if ( !nCapacity || !m_pages.empty() ) {
			return false;
		}
		const uint32_t nPages = 1 + ( nCapacity - 1 ) / PAGE_SIZE;
		if ( nPages > ( UINT32_MAX - 1 ) / PAGE_SIZE ) {
			return false;
		}
		for ( uint32_t i = 0; i < nPages; ++i ) {
			if ( !grow() ) {
				clear();
				return false;
			}
		}
		// Unused tail slots remain free bits. The page is removed from
		// availability as soon as its logical capacity is occupied.
		m_nLimit = nCapacity;
		return true;
	}

	uint32_t size( void ) const noexcept { return m_nSize; }

	// First occupied index at or after iFirst, or INVALID_INDEX. Empty pages
	// and availability words are skipped without inspecting individual slots.
	uint32_t next_occupied( uint32_t iFirst ) const noexcept
	{
		for ( uint32_t iPage = iFirst / PAGE_SIZE; iPage < m_pages.size(); ++iPage ) {
			const Page& rPage = m_pages[iPage];
			if ( !rPage.m_pData || !rPage.m_nCount ) {
				continue;
			}
			const uint32_t iLocal = iPage == iFirst / PAGE_SIZE ? iFirst % PAGE_SIZE : 0;
			for ( uint32_t iWord = iLocal / 64; iWord < PAGE_SIZE / 64; ++iWord ) {
				uint64_t nBits = ~rPage.m_szFreeBits[iWord];
				if ( iWord == iLocal / 64 ) {
					nBits &= UINT64_MAX << ( iLocal % 64 );
				}
				if ( nBits ) {
					const uint32_t iSlot = iPage * PAGE_SIZE + iWord * 64 + SIRBitOps::firstBit( nBits );
					return iSlot;
				}
			}
		}
		return INVALID_INDEX;
	}

	uint32_t take( uint32_t *pGeneration = nullptr ) noexcept
	{
		if ( m_iAvailable == INVALID_INDEX && ( m_nLimit || !grow() ) ) {
			return INVALID_INDEX;
		}
		const uint32_t iPage = m_iAvailable;
		Page& p = m_pages[iPage];
		if ( !p.m_nCount ) {
			unlinkEmpty( iPage );
		}
		uint32_t iWord = 0;
		while ( !p.m_szFreeBits[iWord] ) {
			++iWord;
		}
		const uint32_t iBit = SIRBitOps::firstBit( p.m_szFreeBits[iWord] );
		p.m_szFreeBits[iWord] &= ~( UINT64_C( 1 ) << iBit );
		++p.m_nCount;
		++m_nSize;
		if ( pGeneration ) {
			*pGeneration = ++p.m_nGeneration;
		}
		if ( p.m_nCount == pageCapacity( iPage ) || p.m_nGeneration == UINT32_MAX ) {
			unlinkAvailable( iPage );
		}
		return iPage * PAGE_SIZE + iWord * 64 + iBit;
	}
	void release( uint32_t i ) noexcept
	{
		const uint32_t iPage = i / PAGE_SIZE;
		Page& p = m_pages[iPage];
		T& r = p.m_pData[i % PAGE_SIZE];
		PageStorage::reset( r );
		p.m_szFreeBits[( i % PAGE_SIZE ) / 64] |= UINT64_C( 1 ) << ( i % 64 );
		if ( p.m_nCount == pageCapacity( iPage ) && p.m_nGeneration != UINT32_MAX ) {
			linkAvailable( iPage );
		}
		--m_nSize;
		if ( !--p.m_nCount ) {
			linkEmpty( iPage );
		}
	}
	bool trim( void ) noexcept
	{
		if ( m_nLimit || m_iEmpty == INVALID_INDEX ) {
			return false;
		}
		const uint32_t i = m_iEmptyTail;
		Page& p = m_pages[i];
		if ( p.m_nGeneration != UINT32_MAX && ( m_nEmptyCount <= 1 || m_nEpoch - p.m_nEmptyEpoch < EMPTY_PAGE_GRACE ) ) {
			return false;
		}
		unlinkEmpty( i );
		if ( p.m_nGeneration != UINT32_MAX ) {
			unlinkAvailable( i );
		}
		freePage( p );
		if ( p.m_nGeneration != UINT32_MAX ) {
			p.m_iNext = m_iTombstone;
			m_iTombstone = i;
		}
		return true;
	}
	void clear( void ) noexcept
	{
		for ( Page& p : m_pages ) {
			if ( p.m_pData ) {
				freePage( p );
			}
		}
		m_pages.clear();
		m_pages.shrink_to_fit();
		m_iAvailable = INVALID_INDEX;
		m_iEmpty = INVALID_INDEX;
		m_iEmptyTail = INVALID_INDEX;
		m_iTombstone = INVALID_INDEX;
		m_nEmptyCount = 0;
		m_nSize = 0;
		m_nLimit = 0;
	}
	// A short idle grace period avoids freeing pages between repeated frame batches.
	void advanceMaintenance( void ) noexcept
	{
		if ( m_nEpoch != UINT64_MAX ) {
			++m_nEpoch;
		}
	}
	uint64_t bytes( void ) const noexcept
	{
		return uint64_t( m_pages.capacity() ) * sizeof( Page ) + uint64_t( m_nResident ) * PageStorage::PAGE_BYTES;
	}
private:
	static constexpr uint32_t INVALID_INDEX = UINT32_MAX;
	static constexpr uint32_t PAGE_SIZE = PageStorage::PAGE_SIZE;
	static_assert( PAGE_SIZE == 256, "Indexed pool uses four availability words" );
	static constexpr uint64_t EMPTY_PAGE_GRACE = 3;
	struct Page
	{
		T *m_pData = nullptr;
		uint64_t m_szFreeBits[4] = { UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX };
		uint32_t m_nGeneration = 0;
		uint32_t m_nCount = 0;
		uint32_t m_iNext = INVALID_INDEX;
		uint32_t m_iPrevious = INVALID_INDEX;
		uint32_t m_iEmptyNext = INVALID_INDEX;
		uint32_t m_iEmptyPrevious = INVALID_INDEX;
		uint64_t m_nEmptyEpoch = 0;
	};
	uint32_t pageCapacity( uint32_t iPage ) const noexcept
	{
		if ( m_nLimit && iPage == ( m_nLimit - 1 ) / PAGE_SIZE ) {
			return 1 + ( m_nLimit - 1 ) % PAGE_SIZE;
		}
		return PAGE_SIZE;
	}
	void linkAvailable( uint32_t i ) noexcept
	{
		Page& p = m_pages[i];
		p.m_iPrevious = INVALID_INDEX;
		p.m_iNext = m_iAvailable;
		if ( m_iAvailable != INVALID_INDEX ) {
			m_pages[m_iAvailable].m_iPrevious = i;
		}
		m_iAvailable = i;
	}
	void unlinkAvailable( uint32_t i ) noexcept
	{
		Page& p = m_pages[i];
		if ( p.m_iPrevious != INVALID_INDEX ) {
			m_pages[p.m_iPrevious].m_iNext = p.m_iNext;
		} else {
			m_iAvailable = p.m_iNext;
		}
		if ( p.m_iNext != INVALID_INDEX ) {
			m_pages[p.m_iNext].m_iPrevious = p.m_iPrevious;
		}
		p.m_iNext = INVALID_INDEX;
		p.m_iPrevious = INVALID_INDEX;
	}
	void linkEmpty( uint32_t i ) noexcept
	{
		Page& p = m_pages[i];
		p.m_iEmptyPrevious = INVALID_INDEX;
		p.m_iEmptyNext = m_iEmpty;
		if ( m_iEmpty != INVALID_INDEX ) {
			m_pages[m_iEmpty].m_iEmptyPrevious = i;
		} else {
			m_iEmptyTail = i;
		}
		m_iEmpty = i;
		p.m_nEmptyEpoch = m_nEpoch;
		++m_nEmptyCount;
	}
	void unlinkEmpty( uint32_t i ) noexcept
	{
		Page& p = m_pages[i];
		if ( p.m_iEmptyPrevious != INVALID_INDEX ) {
			m_pages[p.m_iEmptyPrevious].m_iEmptyNext = p.m_iEmptyNext;
		} else {
			m_iEmpty = p.m_iEmptyNext;
		}
		if ( p.m_iEmptyNext != INVALID_INDEX ) {
			m_pages[p.m_iEmptyNext].m_iEmptyPrevious = p.m_iEmptyPrevious;
		} else {
			m_iEmptyTail = p.m_iEmptyPrevious;
		}
		p.m_iEmptyNext = INVALID_INDEX;
		p.m_iEmptyPrevious = INVALID_INDEX;
		--m_nEmptyCount;
	}
	bool grow( void ) noexcept
	{
		uint32_t i = m_iTombstone;
		if ( i == INVALID_INDEX ) {
			if ( m_pages.size() >= ( UINT32_MAX - 1 ) / PAGE_SIZE || !m_pages.push_back( Page{} ) ) {
				return false;
			}
			i = m_pages.size() - 1;
			m_iTombstone = i;
		}
		Page& p = m_pages[i];
		T *pData = PageStorage::allocate( m_pages.get_allocator() );
		if ( !pData ) {
			return false;
		}
		m_iTombstone = p.m_iNext;
		p.m_pData = pData;
		++m_nResident;
		linkAvailable( i );
		linkEmpty( i );
		return true;
	}
	void freePage( Page& p ) noexcept
	{
		PageStorage::deallocate( m_pages.get_allocator(), p.m_pData );
		p.m_pData = nullptr;
		--m_nResident;
	}
	SIRVector<Page> m_pages;
	uint32_t m_iAvailable = INVALID_INDEX;
	uint32_t m_iEmpty = INVALID_INDEX;
	uint32_t m_iEmptyTail = INVALID_INDEX;
	uint32_t m_iTombstone = INVALID_INDEX;
	uint64_t m_nEpoch = 0;
	uint32_t m_nResident = 0;
	uint32_t m_nEmptyCount = 0;
	uint32_t m_nSize = 0;
	uint32_t m_nLimit = 0;
};

#endif // __SIR_INDEXEDPOOL_H__
