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

#ifndef __SIR_EVENT_SCHEDULER_H__
#define __SIR_EVENT_SCHEDULER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Events/SIREventTypes.h>
#include <Core/Containers/Sequences/SIRStaticVector.h>
#include <stdint.h>
#include <type_traits>

enum class SIREventTimerState : uint8_t
{
	EventTimerFree = 0,
	EventTimerQueued = 1,
	EventTimerInvoking = 2,
	EventTimerCancelled = 3
};

template <typename TPayload>
struct SIREventSchedulerSlot
{
	TPayload payload;
	void *pContext = nullptr;
	void ( *pCallback )( void *, const TPayload& ) noexcept = nullptr;
	uint64_t nDue = 0;
	uint64_t nInterval = 0;
	uint64_t nOrder = 0;
	uint32_t nGeneration = 0;
	uint32_t nHeapIndex = 0;
	uint32_t nNextFree = 0;
	SIREventTimerState nState = SIREventTimerState::EventTimerFree;
};

// Owner-thread min-heap, O(1) free-list allocation, O(log N) cancellation.
// Time is supplied by the caller; no wall-clock assumption or scheduler thread.
template <typename TPayload, uint32_t Capacity = 128>
class SIREventScheduler
{
public:
	typedef void ( *callback_t )( void *pContext, const TPayload& payload ) noexcept;
	static_assert( Capacity > 0, "Scheduler needs slots" );
	static_assert( std::is_trivially_copyable<TPayload>::value, "Scheduler payloads must be POD" );

	SIREventScheduler( void ) noexcept
		: m_nFreeHead( 1 ),
		  m_nSequence( 1 ),
		  m_bPumping( false )
	{
		for ( uint32_t i = 1; i <= Capacity; ++i ) {
			m_Slots[i].nNextFree = i == Capacity ? 0 : i + 1;
			m_Slots[i].nGeneration = 1;
		}
	}

	SIREventScheduler( const SIREventScheduler& ) = delete;
	SIREventScheduler& operator=( const SIREventScheduler& ) = delete;

	bool schedule(
		void *pContext,
		callback_t pCallback,
		const TPayload& payload,
		uint64_t nNow,
		uint64_t nDelay,
		uint64_t nInterval,
		SIREventScheduleHandle& handle
	) noexcept
	{
		handle = {};
		if ( pCallback == nullptr || m_nFreeHead == 0 || !SIREventTimerOps::validTiming( nNow, nDelay, nInterval ) ) {
			return false;
		}
		const uint32_t nIndex = m_nFreeHead;
		SIREventSchedulerSlot<TPayload>& slot = m_Slots[nIndex];
		m_nFreeHead = slot.nNextFree;
		SIREventTimerOps::assign( slot, payload, pCallback, pContext );
		slot.nDue = nNow + nDelay;
		slot.nInterval = nInterval;
		slot.nOrder = m_nSequence++;
		slot.nState = SIREventTimerState::EventTimerQueued;
		handle = { this, nIndex, slot.nGeneration };
		if ( nDelay == 0 ) {
			// Preserve NomadFramework's immediate, nonrecurring schedule semantics.
			slot.nState = SIREventTimerState::EventTimerInvoking;
			slot.pCallback( slot.pContext, slot.payload );
			release( nIndex );
			return true;
		}
		heapPush( nIndex );
		return true;
	}

	bool cancel( SIREventScheduleHandle handle ) noexcept
	{
		if ( handle.pOwner != this || handle.nSlot == 0 || handle.nSlot > Capacity ) {
			return false;
		}
		SIREventSchedulerSlot<TPayload>& slot = m_Slots[handle.nSlot];
		if ( slot.nGeneration != handle.nGeneration || slot.nState == SIREventTimerState::EventTimerFree ||
			 slot.nState == SIREventTimerState::EventTimerCancelled ) {
			return false;
		}
		if ( slot.nState == SIREventTimerState::EventTimerInvoking ) {
			slot.nState = SIREventTimerState::EventTimerCancelled;
		} else {
			heapRemove( slot.nHeapIndex );
			release( handle.nSlot );
		}
		return true;
	}

	uint32_t pump( uint64_t nNow, uint32_t nBudget = UINT32_MAX ) noexcept
	{
		if ( m_bPumping ) {
			return 0;
		}
		m_bPumping = true;
		uint32_t nDelivered = 0;
		while ( m_Heap.size() != 0 && nDelivered < nBudget ) {
			const uint32_t nIndex = m_Heap[0];
			SIREventSchedulerSlot<TPayload>& slot = m_Slots[nIndex];
			if ( slot.nDue > nNow ) {
				break;
			}
			heapRemove( 0 );
			const uint64_t nPreviousDue = slot.nDue;
			slot.nState = SIREventTimerState::EventTimerInvoking;
			slot.pCallback( slot.pContext, slot.payload );
			++nDelivered;
			if ( slot.nState == SIREventTimerState::EventTimerInvoking && slot.nInterval != 0 && nPreviousDue < UINT64_MAX ) {
				const uint64_t nInterval = slot.nInterval;
				slot.nDue = nPreviousDue > UINT64_MAX - nInterval ? UINT64_MAX : nPreviousDue + nInterval;
				if ( slot.nDue <= nNow ) {
					slot.nDue = nNow > UINT64_MAX - nInterval ? UINT64_MAX : nNow + nInterval;
				}
				if ( slot.nDue <= nNow ) {
					release( nIndex );
				} else {
					slot.nOrder = m_nSequence++;
					slot.nState = SIREventTimerState::EventTimerQueued;
					heapPush( nIndex );
				}
			} else {
				release( nIndex );
			}
		}
		m_bPumping = false;
		return nDelivered;
	}

	void clear( void ) noexcept
	{
		// Cannot reclaim an in-flight callback's slot until it returns.
		for ( uint32_t i = 1; i <= Capacity; ++i ) {
			if ( m_Slots[i].nState == SIREventTimerState::EventTimerQueued ) {
				m_Slots[i].nState = SIREventTimerState::EventTimerFree;
				SIREventTimerOps::advanceGeneration( m_Slots[i].nGeneration );
			} else if ( m_Slots[i].nState == SIREventTimerState::EventTimerInvoking ) {
				m_Slots[i].nState = SIREventTimerState::EventTimerCancelled;
			}
		}
		m_Heap.clear();
		m_nFreeHead = 0;
		for ( uint32_t i = Capacity; i > 0; --i ) {
			if ( m_Slots[i].nState == SIREventTimerState::EventTimerFree ) {
				m_Slots[i].nNextFree = m_nFreeHead;
				m_nFreeHead = i;
			}
		}
	}

	uint32_t pendingCount( void ) const noexcept
	{
		return m_Heap.size();
	}

private:
	bool less( uint32_t nA, uint32_t nB ) const noexcept
	{
		const SIREventSchedulerSlot<TPayload>& a = m_Slots[nA];
		const SIREventSchedulerSlot<TPayload>& b = m_Slots[nB];
		return a.nDue < b.nDue || ( a.nDue == b.nDue && a.nOrder < b.nOrder );
	}

	void swapHeap( uint32_t nA, uint32_t nB ) noexcept
	{
		const uint32_t nX = m_Heap[nA];
		const uint32_t nY = m_Heap[nB];
		m_Heap[nA] = nY;
		m_Heap[nB] = nX;
		m_Slots[nX].nHeapIndex = nB;
		m_Slots[nY].nHeapIndex = nA;
	}

	void siftUp( uint32_t nPosition ) noexcept
	{
		while ( nPosition != 0 ) {
			const uint32_t nParent = ( nPosition - 1 ) / 2;
			if ( !less( m_Heap[nPosition], m_Heap[nParent] ) ) {
				break;
			}
			swapHeap( nPosition, nParent );
			nPosition = nParent;
		}
	}

	void siftDown( uint32_t nPosition ) noexcept
	{
		for ( ;; ) {
			const uint32_t nLeft = nPosition * 2 + 1;
			if ( nLeft >= m_Heap.size() ) {
				break;
			}
			const uint32_t nRight = nLeft + 1;
			const uint32_t nMin = nRight < m_Heap.size() && less( m_Heap[nRight], m_Heap[nLeft] ) ? nRight : nLeft;
			if ( !less( m_Heap[nMin], m_Heap[nPosition] ) ) {
				break;
			}
			swapHeap( nPosition, nMin );
			nPosition = nMin;
		}
	}

	void heapPush( uint32_t nIndex ) noexcept
	{
		// Free-list admission guarantees that the bounded heap has space.
		const uint32_t nPosition = m_Heap.size();
		const bool eResult = m_Heap.push_back( nIndex );
		SIR_ASSERT( eResult );
		static_cast<void>( eResult );
		m_Slots[nIndex].nHeapIndex = nPosition;
		siftUp( nPosition );
	}

	void heapRemove( uint32_t nPosition ) noexcept
	{
		const uint32_t nLast = m_Heap[m_Heap.size() - 1];
		static_cast<void>( m_Heap.pop_back() );
		if ( nPosition != m_Heap.size() ) {
			m_Heap[nPosition] = nLast;
			m_Slots[nLast].nHeapIndex = nPosition;
			if ( nPosition != 0 && less( m_Heap[nPosition], m_Heap[( nPosition - 1 ) / 2] ) ) {
				siftUp( nPosition );
			} else {
				siftDown( nPosition );
			}
		}
	}

	void release( uint32_t nIndex ) noexcept
	{
		SIREventSchedulerSlot<TPayload>& slot = m_Slots[nIndex];
		slot.nState = SIREventTimerState::EventTimerFree;
		SIREventTimerOps::advanceGeneration( slot.nGeneration );
		slot.nNextFree = m_nFreeHead;
		m_nFreeHead = nIndex;
	}

	SIREventSchedulerSlot<TPayload> m_Slots[Capacity + 1];
	// Packed heap positions; slot IDs remain stable in m_Slots.
	SIRStaticVector<uint32_t, Capacity> m_Heap;
	uint32_t m_nFreeHead;
	uint64_t m_nSequence;
	bool m_bPumping;
};

#endif // __SIR_EVENT_SCHEDULER_H__
