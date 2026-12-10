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

#ifndef __SIR_CONCURRENT_RING_OPS_H__
#define __SIR_CONCURRENT_RING_OPS_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Views/SIRSpan.h>

// Fixed, allocator-owned arrays for nonmovable atomic slots and shard objects.
// Initialize and destroy only while all participants are quiescent.
template <typename T>
class SIRConcurrentStorage
{
public:
	explicit SIRConcurrentStorage( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator )
	{
	}

	SIRConcurrentStorage( const SIRConcurrentStorage& ) = delete;
	SIRConcurrentStorage& operator=( const SIRConcurrentStorage& ) = delete;

	~SIRConcurrentStorage() noexcept
	{
		clear();
	}

	template <typename... Args>
	bool initialize( uint32_t nCount, const Args&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<T, const Args&...>::value, "Concurrent storage construction must not throw" );
		static_assert( std::is_nothrow_destructible<T>::value, "Concurrent storage destruction must not throw" );
		if ( m_pData != nullptr || nCount == 0 ) {
			return false;
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCount, sizeof( T ), &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		m_pData = ( T * )pMemory;
		for ( uint32_t i = 0; i < nCount; ++i ) {
			new ( m_pData + i ) T( args... );
		}
		m_nCount = nCount;
		return true;
	}

	void clear( void ) noexcept
	{
		for ( uint32_t i = m_nCount; i != 0; --i ) {
			m_pData[i - 1].~T();
		}
		SIRRawStorage::deallocate( m_pAllocator, m_pData, size_t( m_nCount ) * sizeof( T ), alignof( T ) );
		m_pData = nullptr;
		m_nCount = 0;
	}

	uint32_t size( void ) const noexcept
	{
		return m_nCount;
	}

	T *data( void ) noexcept
	{
		return m_pData;
	}

	const T *data( void ) const noexcept
	{
		return m_pData;
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		SIR_ASSERT( iIndex < m_nCount );
		return m_pData[iIndex];
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < m_nCount );
		return m_pData[iIndex];
	}

	const SIRContainerAllocator *get_allocator( void ) const noexcept
	{
		return m_pAllocator;
	}

private:
	const SIRContainerAllocator *m_pAllocator;
	T *m_pData = nullptr;
	uint32_t m_nCount = 0;
};

class SIRConcurrentRingOps
{
public:
	static constexpr uint32_t CACHE_LINE = 64;
	static constexpr uint32_t MAX_CAPACITY = uint32_t( 1 ) << 30;
	static constexpr uint32_t RETRY_LIMIT = 32;
	static constexpr uint64_t HALF_RANGE = uint64_t( 1 ) << 63;

	static bool valid_capacity( uint32_t nCapacity ) noexcept
	{
		return nCapacity >= 2 && nCapacity <= MAX_CAPACITY && ( nCapacity & ( nCapacity - 1 ) ) == 0;
	}

	// Unsigned modular comparison, valid when observed positions differ by less
	// than half a counter range; no operation may span an entire counter epoch.
	static bool before( uint64_t iLeft, uint64_t iRight ) noexcept
	{
		return iLeft - iRight >= HALF_RANGE;
	}

	template <typename T>
	static void write_batch( T *pRing, uint32_t nCapacity, uint32_t iStart, SIRSpan<const T> rInput ) noexcept
	{
		const size_t nFirst = std::min( size_t( nCapacity - iStart ), rInput.size() );
		memcpy( pRing + iStart, rInput.data(), nFirst * sizeof( T ) );
		if ( nFirst != rInput.size() ) {
			memcpy( pRing, rInput.data() + nFirst, ( rInput.size() - nFirst ) * sizeof( T ) );
		}
	}

	template <typename T>
	static void read_batch( const T *pRing, uint32_t nCapacity, uint32_t iStart, SIRSpan<T> rOutput ) noexcept
	{
		const size_t nFirst = std::min( size_t( nCapacity - iStart ), rOutput.size() );
		memcpy( rOutput.data(), pRing + iStart, nFirst * sizeof( T ) );
		if ( nFirst != rOutput.size() ) {
			memcpy( rOutput.data() + nFirst, pRing, ( rOutput.size() - nFirst ) * sizeof( T ) );
		}
	}
};

// Shared MPSC/MPMC sequence-slot storage. Claims are not publication.
// A paused participant can delay progress; BUSY is retryable. No mutex or
// dynamic growth, but no formal lock-free claim is made.
template <typename T, bool bMultipleConsumers>
class SIRConcurrentSequenceQueue
{
	static_assert(
		std::is_trivially_copyable<T>::value && std::is_nothrow_default_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value,
		"Initial concurrent queue payload must be trivial and nonthrowing"
	);

public:
	explicit SIRConcurrentSequenceQueue( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Slots( pAllocator )
	{
	}

	SIRConcurrentSequenceQueue( const SIRConcurrentSequenceQueue& ) = delete;
	SIRConcurrentSequenceQueue& operator=( const SIRConcurrentSequenceQueue& ) = delete;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
			return false;
		}
		const bool eResult = m_Slots.initialize( nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nCapacity; ++i ) {
			m_Slots[i].nSequence.store( i, std::memory_order_relaxed );
		}
		return true;
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_Slots.size();
	}

	bool push( const T& rValue ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_REQUIRE( nCapacity != 0, false );
		uint64_t iWrite = m_nWrite.load( std::memory_order_relaxed );
		for ( uint32_t i = 0; i < SIRConcurrentRingOps::RETRY_LIMIT; ++i ) {
			Slot& rSlot = m_Slots[( uint32_t )iWrite & ( nCapacity - 1 )];
			const uint64_t nSequence = rSlot.nSequence.load( std::memory_order_acquire );
			if ( nSequence == iWrite ) {
				if ( m_nWrite.compare_exchange_weak( iWrite, iWrite + 1, std::memory_order_relaxed ) ) {
					rSlot.value = rValue;
					rSlot.nSequence.store( iWrite + 1, std::memory_order_release );
					return true;
				}
			} else if ( SIRConcurrentRingOps::before( nSequence, iWrite ) ) {
				return false;
			} else {
				iWrite = m_nWrite.load( std::memory_order_relaxed );
			}
		}
		return false;
	}

	bool pop( T& rValue ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_REQUIRE( nCapacity != 0, false );
		uint64_t iRead = m_nRead.load( std::memory_order_relaxed );
		for ( uint32_t i = 0; i < SIRConcurrentRingOps::RETRY_LIMIT; ++i ) {
			Slot& rSlot = m_Slots[( uint32_t )iRead & ( nCapacity - 1 )];
			const uint64_t nExpected = iRead + 1;
			const uint64_t nSequence = rSlot.nSequence.load( std::memory_order_acquire );
			if ( nSequence == nExpected ) {
				if constexpr ( bMultipleConsumers ) {
					if ( !m_nRead.compare_exchange_weak( iRead, iRead + 1, std::memory_order_relaxed ) ) {
						continue;
					}
				} else {
					m_nRead.store( iRead + 1, std::memory_order_relaxed );
				}
				rValue = rSlot.value;
				rSlot.nSequence.store( iRead + nCapacity, std::memory_order_release );
				return true;
			}
			if ( SIRConcurrentRingOps::before( nSequence, nExpected ) ) {
				return false;
			}
			iRead = m_nRead.load( std::memory_order_relaxed );
		}
		return false;
	}

	// Partial batch transfer. Claims a ready consecutive prefix once, then
	// publishes individual sequence slots. A stalled claimant can delay peers.
	bool try_push_batch( SIRSpan<const T> rInput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_REQUIRE( nCapacity != 0, false );
		if ( rInput.empty() ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( rInput.data() != nullptr, false );
		const uint32_t nLimit = ( uint32_t )std::min( size_t( nCapacity ), rInput.size() );
		uint64_t iWrite = m_nWrite.load( std::memory_order_relaxed );
		for ( uint32_t i = 0; i < SIRConcurrentRingOps::RETRY_LIMIT; ++i ) {
			uint32_t nCount = 0;
			while ( nCount < nLimit ) {
				const uint64_t iSlot = iWrite + nCount;
				if ( m_Slots[( uint32_t )iSlot & ( nCapacity - 1 )].nSequence.load( std::memory_order_acquire ) != iSlot ) {
					break;
				}
				++nCount;
			}
			if ( nCount == 0 ) {
				return false;
			}
			if ( !m_nWrite.compare_exchange_weak( iWrite, iWrite + nCount, std::memory_order_relaxed ) ) {
				continue;
			}
			for ( uint32_t j = 0; j < nCount; ++j ) {
				const uint64_t iSlot = iWrite + j;
				Slot& rSlot = m_Slots[( uint32_t )iSlot & ( nCapacity - 1 )];
				rSlot.value = rInput[j];
				rSlot.nSequence.store( iSlot + 1, std::memory_order_release );
			}
			nTransferred = nCount;
			return true;
		}
		return false;
	}

	bool try_pop_batch( SIRSpan<T> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_REQUIRE( nCapacity != 0, false );
		if ( rOutput.empty() ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( rOutput.data() != nullptr, false );
		const uint32_t nLimit = ( uint32_t )std::min( size_t( nCapacity ), rOutput.size() );
		uint64_t iRead = m_nRead.load( std::memory_order_relaxed );
		for ( uint32_t i = 0; i < SIRConcurrentRingOps::RETRY_LIMIT; ++i ) {
			uint32_t nCount = 0;
			while ( nCount < nLimit ) {
				const uint64_t iSlot = iRead + nCount;
				if ( m_Slots[( uint32_t )iSlot & ( nCapacity - 1 )].nSequence.load( std::memory_order_acquire ) != iSlot + 1 ) {
					break;
				}
				++nCount;
			}
			if ( nCount == 0 ) {
				return false;
			}
			if constexpr ( bMultipleConsumers ) {
				if ( !m_nRead.compare_exchange_weak( iRead, iRead + nCount, std::memory_order_relaxed ) ) {
					continue;
				}
			} else {
				m_nRead.store( iRead + nCount, std::memory_order_relaxed );
			}
			for ( uint32_t j = 0; j < nCount; ++j ) {
				const uint64_t iSlot = iRead + j;
				Slot& rSlot = m_Slots[( uint32_t )iSlot & ( nCapacity - 1 )];
				rOutput[j] = rSlot.value;
				rSlot.nSequence.store( iSlot + nCapacity, std::memory_order_release );
			}
			nTransferred = nCount;
			return true;
		}
		return false;
	}

private:
	struct Slot
	{
		std::atomic<uint64_t> nSequence{ 0 };
		T value{};
	};

	SIRConcurrentStorage<Slot> m_Slots;
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nWrite{ 0 };
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nRead{ 0 };
};

#endif // __SIR_CONCURRENT_RING_OPS_H__
