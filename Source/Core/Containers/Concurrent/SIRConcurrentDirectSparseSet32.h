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

#ifndef __SIR_CONCURRENT_DIRECT_SPARSE_SET_32_H__
#define __SIR_CONCURRENT_DIRECT_SPARSE_SET_32_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRConcurrentRingOps.h>

// Direct-index specialization: reserves one atomic 64-bit slot per possible
// key, with a 32-bit value and a presence bit. No dense iteration or smaller
// live-entry quota. Initialization/destruction require quiescence.
class SIRConcurrentDirectSparseSet32
{
public:
	explicit SIRConcurrentDirectSparseSet32( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Slots( pAllocator )
	{
	}

	SIRConcurrentDirectSparseSet32( const SIRConcurrentDirectSparseSet32& ) = delete;
	SIRConcurrentDirectSparseSet32& operator=( const SIRConcurrentDirectSparseSet32& ) = delete;

	bool initialize( uint32_t nKeys ) noexcept
	{
		return m_Slots.initialize( nKeys );
	}

	bool insert( uint32_t iKey, uint32_t nValue ) noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		uint64_t nExpected = 0;
		return m_Slots[iKey].nValue.compare_exchange_strong( nExpected, PRESENT | nValue, std::memory_order_acq_rel, std::memory_order_relaxed ) ? true : false;
	}

	bool try_find( uint32_t iKey, uint32_t& nOutput ) const noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		const uint64_t nEntry = m_Slots[iKey].nValue.load( std::memory_order_acquire );
		if ( nEntry == 0 ) {
			return false;
		}
		nOutput = ( uint32_t )nEntry;
		return true;
	}

	bool erase( uint32_t iKey ) noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		return m_Slots[iKey].nValue.exchange( 0, std::memory_order_acq_rel ) != 0;
	}

private:
	static constexpr uint64_t PRESENT = UINT64_C( 1 ) << 32;

	struct Slot
	{
		std::atomic<uint64_t> nValue{ 0 };
	};

	SIRConcurrentStorage<Slot> m_Slots;
};

#endif // __SIR_CONCURRENT_DIRECT_SPARSE_SET_32_H__
