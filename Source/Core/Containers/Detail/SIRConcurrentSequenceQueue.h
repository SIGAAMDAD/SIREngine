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

#ifndef __SIR_CONCURRENTSEQUENCEQUEUE_H__
#define __SIR_CONCURRENTSEQUENCEQUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Base/SIRSpan.h>

// Shared MPSC/MPMC sequence-slot storage. Claims are not publication.
// A paused participant can delay progress; BUSY is retryable. No mutex or
// dynamic growth, but no formal lock-free claim is made.
template <typename T, bool bMultipleConsumers, bool bSeparateValues = false>
class SIRConcurrentSequenceQueue
{
	static_assert( std::is_trivially_copyable<T>::value && std::is_nothrow_default_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value,
		"Initial concurrent queue payload must be trivial and nonthrowing" );

public:
	explicit SIRConcurrentSequenceQueue( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Slots( pAllocator ),
		  m_Values( pAllocator )
	{
	}

	SIRConcurrentSequenceQueue( const SIRConcurrentSequenceQueue& ) = delete;
	SIRConcurrentSequenceQueue& operator=( const SIRConcurrentSequenceQueue& ) = delete;
	SIRConcurrentSequenceQueue( SIRConcurrentSequenceQueue&& ) = delete;
	SIRConcurrentSequenceQueue& operator=( SIRConcurrentSequenceQueue&& ) = delete;
	~SIRConcurrentSequenceQueue( void ) = default;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
			return false;
		}
		const bool eResult = m_Slots.initialize( nCapacity );
		if ( !eResult ) {
			return eResult;
		}
		if constexpr ( bSeparateValues ) {
			if ( !m_Values.initialize( nCapacity ) ) {
				m_Slots.clear();
				return false;
			}
		}
		for ( uint32_t i = 0; i < nCapacity; ++i ) {
			m_Slots[i].nSequence.store( i, std::memory_order_relaxed );
		}
		return true;
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_Slots.size();
	}

	bool try_push( const T& rValue ) noexcept
	{
		return push( rValue );
	}

	bool try_pop( T& rValue ) noexcept
	{
		return pop( rValue );
	}

	bool push( const T& rValue ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		if ( nCapacity == 0 ) {
			return false;
		}
		uint64_t iWrite = m_nWrite.load( std::memory_order_relaxed );
		for ( uint32_t i = 0; i < SIRConcurrentRingOps::RETRY_LIMIT; ++i ) {
			Slot& rSlot = m_Slots[( uint32_t )iWrite & ( nCapacity - 1 )];
			const uint64_t nSequence = rSlot.nSequence.load( std::memory_order_acquire );
			if ( nSequence == iWrite ) {
				if ( m_nWrite.compare_exchange_weak( iWrite, iWrite + 1, std::memory_order_relaxed ) ) {
					value_at( rSlot, ( uint32_t )iWrite & ( nCapacity - 1 ) ) = rValue;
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
		if ( nCapacity == 0 ) {
			return false;
		}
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
				rValue = value_at( rSlot, ( uint32_t )iRead & ( nCapacity - 1 ) );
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
		if ( nCapacity == 0 ) {
			return false;
		}
		if ( rInput.empty() ) {
			return true;
		}
		if ( rInput.data() == nullptr ) {
			return false;
		}
		if ( rInput.size() == 1 ) {
			const bool bSuccess = push( rInput[0] );
			nTransferred = bSuccess ? 1U : 0U;
			return bSuccess;
		}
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
				value_at( rSlot, ( uint32_t )iSlot & ( nCapacity - 1 ) ) = rInput[j];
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
		if ( nCapacity == 0 ) {
			return false;
		}
		if ( rOutput.empty() ) {
			return true;
		}
		if ( rOutput.data() == nullptr ) {
			return false;
		}
		if ( rOutput.size() == 1 ) {
			const bool bSuccess = pop( rOutput[0] );
			nTransferred = bSuccess ? 1U : 0U;
			return bSuccess;
		}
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
				rOutput[j] = value_at( rSlot, ( uint32_t )iSlot & ( nCapacity - 1 ) );
				rSlot.nSequence.store( iSlot + nCapacity, std::memory_order_release );
			}
			nTransferred = nCount;
			return true;
		}
		return false;
	}

private:
	struct InlineSlot
	{
		InlineSlot( void ) noexcept = default;
		InlineSlot( const InlineSlot& ) = delete;
		InlineSlot& operator=( const InlineSlot& ) = delete;
		InlineSlot( InlineSlot&& ) = delete;
		InlineSlot& operator=( InlineSlot&& ) = delete;
		~InlineSlot( void ) = default;

		std::atomic<uint64_t> nSequence{ 0 };
		T value{};
	};

	struct SeparateSlot
	{
		SeparateSlot( void ) noexcept = default;
		SeparateSlot( const SeparateSlot& ) = delete;
		SeparateSlot& operator=( const SeparateSlot& ) = delete;
		SeparateSlot( SeparateSlot&& ) = delete;
		SeparateSlot& operator=( SeparateSlot&& ) = delete;
		~SeparateSlot( void ) = default;

		std::atomic<uint64_t> nSequence{ 0 };
	};

	struct NoValueStorage
	{
		explicit constexpr NoValueStorage( const SIRContainerAllocator * ) noexcept
		{
		}
	};

	using Slot = typename std::conditional<bSeparateValues, SeparateSlot, InlineSlot>::type;
	using ValueStorage = typename std::conditional<bSeparateValues, SIRConcurrentStorage<T>, NoValueStorage>::type;

	SIR_FORCEINLINE constexpr T& value_at( Slot& rSlot, uint32_t iSlot ) noexcept
	{
		if constexpr ( bSeparateValues ) {
			return m_Values[iSlot];
		} else {
			return rSlot.value;
		}
	}

	SIRConcurrentStorage<Slot> m_Slots;
	ValueStorage m_Values;
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nWrite{ 0 };
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nRead{ 0 };
};

#endif // __SIR_CONCURRENTSEQUENCEQUEUE_H__
