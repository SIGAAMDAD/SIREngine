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

#ifndef __SIR_WORKSTEALINGDEQUE_H__
#define __SIR_WORKSTEALINGDEQUE_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


// Fixed-capacity Chase-Lev-style deque, one owner and many thieves. Atomic
// task IDs avoid races when losing thieves overlap slot reuse. No resize.
template <typename TaskID = uint32_t>
class SIRWorkStealingDeque
{
	static_assert( std::is_integral<TaskID>::value && std::is_unsigned<TaskID>::value && sizeof( TaskID ) <= 8, "Unsigned task ID required" );

public:
	explicit SIRWorkStealingDeque( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Slots( pAllocator )
	{
	}

	SIRWorkStealingDeque( const SIRWorkStealingDeque& ) = delete;
	SIRWorkStealingDeque& operator=( const SIRWorkStealingDeque& ) = delete;
	SIRWorkStealingDeque( SIRWorkStealingDeque&& ) = delete;
	SIRWorkStealingDeque& operator=( SIRWorkStealingDeque&& ) = delete;
	~SIRWorkStealingDeque( void ) = default;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
			return false;
		}
		return m_Slots.initialize( nCapacity );
	}

	// Advisory only: a concurrent producer or thief may change the result.
	bool may_have_work( void ) const noexcept
	{
		const uint64_t iTop = m_nTop.load( std::memory_order_acquire );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_acquire );
		return SIRConcurrentRingOps::before( iTop, iBottom );
	}

	bool try_push_owner( TaskID iTask ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_relaxed );
		if ( iBottom - m_nCachedTop >= nCapacity ) {
			m_nCachedTop = m_nTop.load( std::memory_order_acquire );
			if ( iBottom - m_nCachedTop >= nCapacity ) {
				return false;
			}
		}
		m_Slots[( uint32_t )iBottom & ( nCapacity - 1 )].nValue.store( iTask, std::memory_order_relaxed );
		m_nBottom.store( iBottom + 1, std::memory_order_release );
		return true;
	}

	bool try_pop_owner( TaskID& iTask ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_relaxed ) - 1;
		m_nBottom.store( iBottom, std::memory_order_relaxed );
		std::atomic_thread_fence( std::memory_order_seq_cst );
		uint64_t iTop = m_nTop.load( std::memory_order_relaxed );
		if ( SIRConcurrentRingOps::before( iBottom, iTop ) ) {
			m_nBottom.store( iBottom + 1, std::memory_order_relaxed );
			return false;
		}
		const TaskID iValue = m_Slots[( uint32_t )iBottom & ( nCapacity - 1 )].nValue.load( std::memory_order_relaxed );
		if ( iTop == iBottom ) {
			const bool bWon = m_nTop.compare_exchange_strong( iTop, iTop + 1, std::memory_order_seq_cst, std::memory_order_relaxed );
			m_nBottom.store( iBottom + 1, std::memory_order_relaxed );
			if ( !bWon ) {
				return false;
			}
		}
		iTask = iValue;
		return true;
	}

	// Owner-only quiescent phase. All thieves must have exited and no thief
	// may enter until this phase ends. Output order is identical to owner pops.
	bool try_pop_owner_batch_quiescent( SIRSpan<TaskID> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		if ( rOutput.empty() ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( rOutput.data() != nullptr, false );
		const uint64_t iTop = m_nTop.load( std::memory_order_acquire );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_relaxed );
		nTransferred = ( uint32_t )std::min( uint64_t( rOutput.size() ), iBottom - iTop );
		for ( uint32_t i = 0; i < nTransferred; ++i ) {
			rOutput[i] = m_Slots[( uint32_t )( iBottom - i - 1 ) & ( nCapacity - 1 )].nValue.load( std::memory_order_relaxed );
		}
		m_nBottom.store( iBottom - nTransferred, std::memory_order_release );
		m_nCachedTop = iTop;
		return nTransferred != 0;
	}

	bool try_steal( TaskID& iTask ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		uint64_t iTop = m_nTop.load( std::memory_order_acquire );
		std::atomic_thread_fence( std::memory_order_seq_cst );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_acquire );
		if ( !SIRConcurrentRingOps::before( iTop, iBottom ) ) {
			return false;
		}
		const TaskID iValue = m_Slots[( uint32_t )iTop & ( nCapacity - 1 )].nValue.load( std::memory_order_relaxed );
		if ( !m_nTop.compare_exchange_strong( iTop, iTop + 1, std::memory_order_seq_cst, std::memory_order_relaxed ) ) {
			return false;
		}
		iTask = iValue;
		return true;
	}

	// Owner-only batch publication. Preserve the order of the input, and
	// publish all new tasks with one release store. Thieves may take tasks
	// only after that publication. No changes to last-element arbitration.
	bool try_push_owner_batch( SIRSpan<const TaskID> rInput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		if ( rInput.empty() ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( rInput.data() != nullptr, false );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_relaxed );
		uint32_t nFree = nCapacity - ( uint32_t )( iBottom - m_nCachedTop );
		if ( nFree < rInput.size() ) {
			m_nCachedTop = m_nTop.load( std::memory_order_acquire );
			nFree = nCapacity - ( uint32_t )( iBottom - m_nCachedTop );
		}
		nTransferred = ( uint32_t )std::min( size_t( nFree ), rInput.size() );
		if ( nTransferred == 0 ) {
			return false;
		}
		for ( uint32_t i = 0; i < nTransferred; ++i ) {
			m_Slots[( uint32_t )( iBottom + i ) & ( nCapacity - 1 )].nValue.store( rInput[i], std::memory_order_relaxed );
		}
		m_nBottom.store( iBottom + nTransferred, std::memory_order_release );
		return true;
	}

	// Explicit producer-only phase: owner may push, never pop. No owner pop
	// until every batch thief has left this phase. Output is valid only on success.
	bool try_steal_batch_producer_phase( SIRSpan<TaskID> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		if ( rOutput.empty() ) {
			return true;
		}
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0 && rOutput.data() != nullptr, false );
		uint64_t iTop = m_nTop.load( std::memory_order_acquire );
		const uint64_t iBottom = m_nBottom.load( std::memory_order_acquire );
		if ( !SIRConcurrentRingOps::before( iTop, iBottom ) ) {
			return false;
		}
		if ( iBottom - iTop > nCapacity ) {
			return false;
		}
		const uint32_t nCount = ( uint32_t )std::min( uint64_t( rOutput.size() ), iBottom - iTop );
		for ( uint32_t i = 0; i < nCount; ++i ) {
			rOutput[i] = m_Slots[( uint32_t )( iTop + i ) & ( nCapacity - 1 )].nValue.load( std::memory_order_relaxed );
		}
		if ( !m_nTop.compare_exchange_strong( iTop, iTop + nCount, std::memory_order_seq_cst, std::memory_order_relaxed ) ) {
			return false;
		}
		nTransferred = nCount;
		return true;
	}

private:
	struct Slot
	{
		Slot( void ) noexcept = default;
		Slot( const Slot& ) = delete;
		Slot& operator=( const Slot& ) = delete;
		Slot( Slot&& ) = delete;
		Slot& operator=( Slot&& ) = delete;
		~Slot( void ) = default;

		std::atomic<TaskID> nValue{ 0 };
	};

	SIRConcurrentStorage<Slot> m_Slots;
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nTop{ 0 };
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint64_t> m_nBottom{ 0 };
	uint64_t m_nCachedTop = 0;
};

#endif // __SIR_WORKSTEALINGDEQUE_H__
