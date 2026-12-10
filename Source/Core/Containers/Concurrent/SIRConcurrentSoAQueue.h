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

#ifndef __SIR_CONCURRENT_SOA_QUEUE_H__
#define __SIR_CONCURRENT_SOA_QUEUE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>

template <typename T, bool bMultipleConsumers>
class SIRConcurrentSoAQueue
{
	static_assert(
		std::is_trivially_copyable<T>::value && std::is_nothrow_default_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value,
		"Initial concurrent queue payload must be trivial and nonthrowing"
	);

public:
	explicit SIRConcurrentSoAQueue( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Slots( pAllocator ),
		  m_Values( pAllocator )
	{
	}

	SIRConcurrentSoAQueue( const SIRConcurrentSoAQueue& ) = delete;
	SIRConcurrentSoAQueue& operator=( const SIRConcurrentSoAQueue& ) = delete;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
			return false;
		}
		bool eResult = m_Slots.initialize( nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		eResult = m_Values.initialize( nCapacity );
		if ( !eResult ) {
			m_Slots.clear();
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
					m_Values[( uint32_t )iWrite & ( nCapacity - 1 )] = rValue;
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
				rValue = m_Values[( uint32_t )iRead & ( nCapacity - 1 )];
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
				m_Values[( uint32_t )iSlot & ( nCapacity - 1 )] = rInput[j];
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
				rOutput[j] = m_Values[( uint32_t )iSlot & ( nCapacity - 1 )];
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
	};

	SIRConcurrentStorage<Slot> m_Slots;
	SIRConcurrentStorage<T> m_Values;
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nWrite{ 0 };
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nRead{ 0 };
};

#endif // __SIR_CONCURRENT_SOA_QUEUE_H__
