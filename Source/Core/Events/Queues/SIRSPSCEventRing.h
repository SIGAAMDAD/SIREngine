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

#ifndef __SIR_SPSCEVENTRING_H__
#define __SIR_SPSCEVENTRING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Events/SIREventTypes.h>
#include <atomic>
#include <stdint.h>
#include <string.h>
#include <type_traits>
#include <Core/Base/SIRSpan.h>

template <typename TPayload>
struct SIREventReadSpan
{
	const TPayload *pData;
	uint32_t nCount;
};

struct SIRSPSCProducerState
{
	std::atomic<uint64_t> nTail{ 0 };
	uint64_t nHeadCache;
};

struct SIRSPSCConsumerState
{
	std::atomic<uint64_t> nHead{ 0 };
	uint64_t nTailCache;
	uint32_t nReserved;
	bool bDraining;
};

template <typename T, uint32_t N>
struct SIRSPSCStorage
{
	constexpr uint32_t capacity( void ) const noexcept
	{
		return N;
	}

	T m_Events[N];
};

template <typename T>
struct SIRSPSCStorage<T, 0>
{
	uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	T *m_Events{};
	uint32_t m_nCapacity{};
};

// Exactly one producer and one consumer. Publish producer/consumer cursors once
// per batch. The producer must not touch the consumer's local cursor or vice
// versa. Payloads remain reserved until a drain callback returns.
// stop() may race with an in-progress publish; join producers before destroy.
template <typename TPayload, uint32_t Capacity = 256>
class SIRSPSCEventRing
{
public:
	static_assert( Capacity == 0 || ( Capacity > 1 && ( Capacity & ( Capacity - 1 ) ) == 0 ), "Ring capacity must be a power of two" );
	static_assert( std::is_trivially_copyable<TPayload>::value, "Ring payload must be trivially copyable" );

	SIRSPSCEventRing( void ) noexcept
		: m_Producer{},
		  m_Consumer{},
		  m_bStopped( false )
	{
	}

	// External backing must outlive all producers/consumers. Bind once before publication.
	bool bindStorage( SIRSpan<TPayload> storage ) noexcept
	{
		if constexpr ( Capacity != 0 ) {
			return false;
		} else {
			if ( m_Storage.m_Events || storage.size() < 2 || storage.size() > UINT32_MAX || !storage.data() ) {
				return false;
			}
			if ( ( storage.size() & ( storage.size() - 1 ) ) != 0 ) {
				return false;
			}
			m_Storage.m_Events = storage.data();
			m_Storage.m_nCapacity = static_cast<uint32_t>( storage.size() );
			return true;
		}
	}

	SIRSPSCEventRing( const SIRSPSCEventRing& ) = delete;
	SIRSPSCEventRing& operator=( const SIRSPSCEventRing& ) = delete;

	SIREventEnqueueStatus tryEnqueue( const TPayload& payload ) noexcept
	{
		if ( m_bStopped.load( std::memory_order_acquire ) ) {
			return SIREventEnqueueStatus::EventEnqueueStopped;
		}
		return enqueueBatchUnchecked( &payload, 1 ) == 1 ? SIREventEnqueueStatus::EventEnqueueOk : SIREventEnqueueStatus::EventEnqueueFull;
	}

	// Returns the accepted prefix length. Zero can mean full, stopped or nCount=0.
	uint32_t enqueueBatch( const TPayload *pPayloads, uint32_t nCount ) noexcept
	{
		if ( pPayloads == nullptr || nCount == 0 || m_bStopped.load( std::memory_order_acquire ) ) {
			return 0;
		}
		return enqueueBatchUnchecked( pPayloads, nCount );
	}

	bool tryDequeue( TPayload& output ) noexcept
	{
		if ( m_Consumer.bDraining ) {
			return false;
		}
		return dequeueBatch( &output, 1 ) == 1;
	}

	uint32_t dequeueBatch( TPayload *pOutput, uint32_t nCount ) noexcept
	{
		if ( pOutput == nullptr || nCount == 0 || m_Consumer.bDraining ) {
			return 0;
		}
		const uint64_t nHead = m_Consumer.nHead.load( std::memory_order_relaxed );
		const uint32_t nAvailable = availableForConsumer( nHead, nCount );
		if ( nAvailable == 0 ) {
			return 0;
		}
		const uint32_t nStart = static_cast<uint32_t>( nHead & ( capacity() - 1 ) );
		const uint32_t nFirst = nAvailable < capacity() - nStart ? nAvailable : capacity() - nStart;
		memcpy( pOutput, &m_Storage.m_Events[nStart], nFirst * sizeof( TPayload ) );
		if ( nFirst < nAvailable ) {
			memcpy( pOutput + nFirst, m_Storage.m_Events, ( nAvailable - nFirst ) * sizeof( TPayload ) );
		}
		m_Consumer.nHead.store( nHead + nAvailable, std::memory_order_release );
		return nAvailable;
	}

	template <typename TCallback>
	uint32_t drainBatch( TCallback callback, uint32_t nBudget = UINT32_MAX ) noexcept
	{
		if ( m_Consumer.bDraining || nBudget == 0 ) {
			return 0;
		}
		m_Consumer.bDraining = true;
		const uint64_t nHead = m_Consumer.nHead.load( std::memory_order_relaxed );
		const uint32_t nAvailable = availableForConsumer( nHead, nBudget );
		for ( uint32_t i = 0; i < nAvailable; ++i ) {
			callback( m_Storage.m_Events[( nHead + i ) & ( capacity() - 1 )] );
		}
		if ( nAvailable != 0 ) {
			m_Consumer.nHead.store( nHead + nAvailable, std::memory_order_release );
		}
		m_Consumer.bDraining = false;
		return nAvailable;
	}

	// Acquire up to two zero-copy contiguous spans. The data remain reserved
	// until commitRead(). A partial commit releases only the consumed prefix.
	// Only the consumer thread may hold a read lease.
	uint32_t acquireReadSpans( SIREventReadSpan<TPayload>& first, SIREventReadSpan<TPayload>& second, uint32_t nBudget = UINT32_MAX ) noexcept
	{
		first = { nullptr, 0 };
		second = { nullptr, 0 };
		if ( m_Consumer.bDraining || nBudget == 0 ) {
			return 0;
		}
		const uint64_t nHead = m_Consumer.nHead.load( std::memory_order_relaxed );
		const uint32_t nAvailable = availableForConsumer( nHead, nBudget );
		if ( nAvailable == 0 ) {
			return 0;
		}
		const uint32_t nStart = static_cast<uint32_t>( nHead & ( capacity() - 1 ) );
		const uint32_t nFirst = nAvailable < capacity() - nStart ? nAvailable : capacity() - nStart;
		first = { &m_Storage.m_Events[nStart], nFirst };
		if ( nFirst != nAvailable ) {
			second = { m_Storage.m_Events, nAvailable - nFirst };
		}
		m_Consumer.nReserved = nAvailable;
		m_Consumer.bDraining = true;
		return nAvailable;
	}

	bool commitRead( uint32_t nConsumed ) noexcept
	{
		if ( !m_Consumer.bDraining || nConsumed > m_Consumer.nReserved ) {
			return false;
		}
		if ( nConsumed != 0 ) {
			const uint64_t nHead = m_Consumer.nHead.load( std::memory_order_relaxed );
			m_Consumer.nHead.store( nHead + nConsumed, std::memory_order_release );
		}
		m_Consumer.nReserved = 0;
		m_Consumer.bDraining = false;
		return true;
	}

	// Contiguous batch callback without copying or per-element dispatch.
	template <typename TCallback>
	uint32_t drainSpans( TCallback callback, uint32_t nBudget = UINT32_MAX ) noexcept
	{
		SIREventReadSpan<TPayload> first{};
		SIREventReadSpan<TPayload> second{};
		const uint32_t nCount = acquireReadSpans( first, second, nBudget );
		if ( nCount != 0 ) {
			callback( first.pData, first.nCount );
			if ( second.nCount != 0 ) {
				callback( second.pData, second.nCount );
			}
			commitRead( nCount );
		}
		return nCount;
	}

	template <typename TCallback>
	uint32_t drain( TCallback callback, uint32_t nBudget = UINT32_MAX ) noexcept
	{
		return drainBatch( callback, nBudget );
	}

	void stop( void ) noexcept
	{
		m_bStopped.store( true, std::memory_order_release );
	}

	bool isStopped( void ) const noexcept
	{
		return m_bStopped.load( std::memory_order_acquire );
	}

	uint64_t approximateCount( void ) const noexcept
	{
		const uint64_t nTail = m_Producer.nTail.load( std::memory_order_acquire );
		const uint64_t nHead = m_Consumer.nHead.load( std::memory_order_acquire );
		return nTail - nHead;
	}

	// Producer-side observation only. A read lease or drain callback keeps the
	// consumer cursor unchanged until all borrowed payload use is complete.
	[[nodiscard]] uint64_t getPublishedSequence( void ) const noexcept;
	[[nodiscard]] uint64_t getConsumedSequence( void ) const noexcept;
	[[nodiscard]] bool hasWriteCapacity( void ) const noexcept;

private:
	uint32_t enqueueBatchUnchecked( const TPayload *pPayloads, uint32_t nCount ) noexcept
	{
		const uint64_t nTail = m_Producer.nTail.load( std::memory_order_relaxed );
		uint64_t nUsed = nTail - m_Producer.nHeadCache;
		if ( nUsed >= capacity() || nCount > capacity() - nUsed ) {
			m_Producer.nHeadCache = m_Consumer.nHead.load( std::memory_order_acquire );
			nUsed = nTail - m_Producer.nHeadCache;
		}
		if ( nUsed >= capacity() ) {
			return 0;
		}
		const uint32_t nRoom = capacity() - static_cast<uint32_t>( nUsed );
		const uint32_t nWritten = nCount < nRoom ? nCount : nRoom;
		const uint32_t nStart = static_cast<uint32_t>( nTail & ( capacity() - 1 ) );
		const uint32_t nFirst = nWritten < capacity() - nStart ? nWritten : capacity() - nStart;
		memcpy( &m_Storage.m_Events[nStart], pPayloads, nFirst * sizeof( TPayload ) );
		if ( nFirst < nWritten ) {
			memcpy( m_Storage.m_Events, pPayloads + nFirst, ( nWritten - nFirst ) * sizeof( TPayload ) );
		}
		m_Producer.nTail.store( nTail + nWritten, std::memory_order_release );
		return nWritten;
	}

	uint32_t availableForConsumer( uint64_t nHead, uint32_t nLimit ) noexcept
	{
		uint64_t nAvailable = m_Consumer.nTailCache - nHead;
		if ( nAvailable < nLimit ) {
			m_Consumer.nTailCache = m_Producer.nTail.load( std::memory_order_acquire );
			nAvailable = m_Consumer.nTailCache - nHead;
		}
		return nAvailable < nLimit ? static_cast<uint32_t>( nAvailable ) : nLimit;
	}

	alignas( 64 ) SIRSPSCProducerState m_Producer;
	alignas( 64 ) SIRSPSCConsumerState m_Consumer;
	std::atomic<bool> m_bStopped;
	// Slots are initialized only when published; skip eager payload zeroing.
	SIRSPSCStorage<TPayload, Capacity> m_Storage;

	uint32_t capacity( void ) const noexcept
	{
		return m_Storage.capacity();
	}
};

template <typename TPayload, uint32_t Capacity>
SIR_FORCEINLINE uint64_t SIRSPSCEventRing<TPayload, Capacity>::getPublishedSequence( void ) const noexcept
{
	return m_Producer.nTail.load( std::memory_order_relaxed );
}

template <typename TPayload, uint32_t Capacity>
SIR_FORCEINLINE uint64_t SIRSPSCEventRing<TPayload, Capacity>::getConsumedSequence( void ) const noexcept
{
	return m_Consumer.nHead.load( std::memory_order_acquire );
}

template <typename TPayload, uint32_t Capacity>
SIR_FORCEINLINE bool SIRSPSCEventRing<TPayload, Capacity>::hasWriteCapacity( void ) const noexcept
{
	return !isStopped() && getPublishedSequence() - getConsumedSequence() < capacity();
}

#endif // __SIR_SPSCEVENTRING_H__
