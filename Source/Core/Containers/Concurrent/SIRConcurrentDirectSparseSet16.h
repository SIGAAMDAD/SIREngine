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

#ifndef __SIR_CONCURRENT_DIRECT_SPARSE_SET_16_H__
#define __SIR_CONCURRENT_DIRECT_SPARSE_SET_16_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRConcurrentRingOps.h>

// One atomic 32-bit slot per key; 16-bit value + presence. No dense index.
class SIRConcurrentDirectSparseSet16
{
public:
	explicit SIRConcurrentDirectSparseSet16( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Slots( pAllocator )
	{
	}

	bool initialize( uint32_t nKeys ) noexcept
	{
		return m_Slots.initialize( nKeys );
	}

	bool insert( uint32_t iKey, uint16_t nValue ) noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		uint32_t nExpected = 0;
		return m_Slots[iKey].nValue.compare_exchange_strong( nExpected, PRESENT | nValue, std::memory_order_acq_rel, std::memory_order_relaxed ) ? true : false;
	}

	bool try_find( uint32_t iKey, uint16_t& nValue ) const noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		const uint32_t nEntry = m_Slots[iKey].nValue.load( std::memory_order_acquire );
		if ( nEntry == 0 ) {
			return false;
		}
		nValue = ( uint16_t )nEntry;
		return true;
	}

	bool erase( uint32_t iKey ) noexcept
	{
		return iKey < m_Slots.size() && m_Slots[iKey].nValue.exchange( 0, std::memory_order_acq_rel ) != 0;
	}

private:
	static constexpr uint32_t PRESENT = UINT32_C( 1 ) << 16;

	struct Slot
	{
		std::atomic<uint32_t> nValue{ 0 };
	};

	SIRConcurrentStorage<Slot> m_Slots;
};

#endif // __SIR_CONCURRENT_DIRECT_SPARSE_SET_16_H__
