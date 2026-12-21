/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/
#ifndef __SIR_LOCKEDWORKSTEALINGDEQUE_H__
#define __SIR_LOCKEDWORKSTEALINGDEQUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRConcurrentCompactRWLock.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// Serialized arbitration for batch theft concurrent with owner pops. No
// resizing; one owner pushes/pops, any thief may steal. Lock may block/spin.
template <typename TaskID, typename Lock = SIRConcurrentCompactRWLock>
class SIRLockedWorkStealingDeque
{
	static_assert( std::is_integral<TaskID>::value && std::is_unsigned<TaskID>::value, "Unsigned task identifiers required" );

public:
	explicit SIRLockedWorkStealingDeque( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Slots( pAllocator )
	{
	}

	SIRLockedWorkStealingDeque( const SIRLockedWorkStealingDeque& ) = delete;
	SIRLockedWorkStealingDeque& operator=( const SIRLockedWorkStealingDeque& ) = delete;
	SIRLockedWorkStealingDeque( SIRLockedWorkStealingDeque&& ) = delete;
	SIRLockedWorkStealingDeque& operator=( SIRLockedWorkStealingDeque&& ) = delete;
	~SIRLockedWorkStealingDeque( void ) = default;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
			return false;
		}
		return m_Slots.initialize( nCapacity );
	}

	bool try_push_owner( TaskID iTask ) noexcept
	{
		uint32_t nTransferred = 0;
		return try_push_owner_batch( SIRSpan<const TaskID>( &iTask, 1 ), nTransferred );
	}

	bool try_push_owner_batch( SIRSpan<const TaskID> rInput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		if ( rInput.empty() ) {
			return true;
		}
		SIRScopedLock<Lock> lock( m_Lock );
		nTransferred = ( uint32_t )std::min( size_t( nCapacity - m_nSize ), rInput.size() );
		if ( nTransferred == 0 ) {
			return false;
		}
		SIRConcurrentRingOps::write_batch(
			m_Slots.data(), nCapacity, ( m_iHead + m_nSize ) & ( nCapacity - 1 ), SIRSpan<const TaskID>( rInput.data(), nTransferred ) );
		m_nSize += nTransferred;
		return true;
	}

	bool try_pop_owner( TaskID& iTask ) noexcept
	{
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		SIRScopedLock<Lock> lock( m_Lock );
		if ( m_nSize == 0 ) {
			return false;
		}
		iTask = m_Slots[( m_iHead + --m_nSize ) & ( nCapacity - 1 )];
		return true;
	}

	// Owner pops in LIFO order; thieves may run concurrently.
	bool try_pop_owner_batch( SIRSpan<TaskID> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		if ( rOutput.empty() ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( rOutput.data() != nullptr, false );
		SIRScopedLock<Lock> lock( m_Lock );
		nTransferred = ( uint32_t )std::min( size_t( m_nSize ), rOutput.size() );
		for ( uint32_t i = 0; i < nTransferred; ++i ) {
			rOutput[i] = m_Slots[( m_iHead + m_nSize - i - 1 ) & ( nCapacity - 1 )];
		}
		m_nSize -= nTransferred;
		return nTransferred != 0;
	}

	bool try_steal( TaskID& iTask ) noexcept
	{
		uint32_t nTransferred = 0;
		return try_steal_batch( SIRSpan<TaskID>( &iTask, 1 ), nTransferred );
	}

	bool try_steal_batch( SIRSpan<TaskID> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Slots.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0, false );
		if ( rOutput.empty() ) {
			return true;
		}
		SIRScopedLock<Lock> lock( m_Lock );
		nTransferred = ( uint32_t )std::min( size_t( m_nSize ), rOutput.size() );
		if ( nTransferred == 0 ) {
			return false;
		}
		SIRConcurrentRingOps::read_batch( m_Slots.data(), nCapacity, m_iHead, SIRSpan<TaskID>( rOutput.data(), nTransferred ) );
		m_iHead = ( m_iHead + nTransferred ) & ( nCapacity - 1 );
		m_nSize -= nTransferred;
		return true;
	}

private:
	SIRConcurrentStorage<TaskID> m_Slots;
	Lock m_Lock;
	uint32_t m_iHead = 0;
	uint32_t m_nSize = 0;
};
#endif // __SIR_LOCKEDWORKSTEALINGDEQUE_H__
