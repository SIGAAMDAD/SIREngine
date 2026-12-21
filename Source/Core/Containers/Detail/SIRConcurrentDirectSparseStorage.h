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

#ifndef __SIR_CONCURRENTDIRECTSPARSESTORAGE_H__
#define __SIR_CONCURRENTDIRECTSPARSESTORAGE_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


// One atomic word per key; value and presence are published together.
// Initialization and destruction require quiescence.
template <typename Value, typename Word>
class SIRConcurrentDirectSparseStorage
{
public:
	explicit SIRConcurrentDirectSparseStorage( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Slots( pAllocator )
	{
	}
	SIRConcurrentDirectSparseStorage( const SIRConcurrentDirectSparseStorage& ) = delete;
	SIRConcurrentDirectSparseStorage& operator=( const SIRConcurrentDirectSparseStorage& ) = delete;
	SIRConcurrentDirectSparseStorage( SIRConcurrentDirectSparseStorage&& ) = delete;
	SIRConcurrentDirectSparseStorage& operator=( SIRConcurrentDirectSparseStorage&& ) = delete;
	~SIRConcurrentDirectSparseStorage( void ) = default;

	bool initialize( uint32_t nKeys ) noexcept
	{
		return m_Slots.initialize( nKeys );
	}

	bool insert( uint32_t iKey, Value nValue ) noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		Word nExpected = 0;
		return m_Slots[iKey].nValue.compare_exchange_strong( nExpected, PRESENT | nValue, std::memory_order_acq_rel, std::memory_order_relaxed );
	}

	bool contains( uint32_t iKey ) const noexcept
	{
		Value value{};
		return try_find( iKey, value );
	}

	uint32_t count( uint32_t iKey ) const noexcept
	{
		return contains( iKey ) ? 1u : 0u;
	}

	Value get_or( uint32_t iKey, const Value& rFallback ) const noexcept
	{
		Value value{};
		return try_find( iKey, value ) ? value : rFallback;
	}

	bool try_find( uint32_t iKey, Value& nValue ) const noexcept
	{
		if ( iKey >= m_Slots.size() ) {
			return false;
		}
		const Word nEntry = m_Slots[iKey].nValue.load( std::memory_order_acquire );
		if ( nEntry == 0 ) {
			return false;
		}
		nValue = ( Value )nEntry;
		return true;
	}

	bool erase( uint32_t iKey ) noexcept
	{
		return iKey < m_Slots.size() && m_Slots[iKey].nValue.exchange( 0, std::memory_order_acq_rel ) != 0;
	}

private:
	static_assert( std::is_unsigned<Value>::value && std::is_unsigned<Word>::value && sizeof( Word ) > sizeof( Value ),
		"Presence requires a wider unsigned word" );
	static constexpr Word PRESENT = Word( 1 ) << ( sizeof( Value ) * CHAR_BIT );

	struct Slot
	{
		Slot( void ) noexcept = default;
		Slot( const Slot& ) = delete;
		Slot& operator=( const Slot& ) = delete;
		Slot( Slot&& ) = delete;
		Slot& operator=( Slot&& ) = delete;
		~Slot( void ) = default;

		std::atomic<Word> nValue{ 0 };
	};

	SIRConcurrentStorage<Slot> m_Slots;
};

#endif // __SIR_CONCURRENTDIRECTSPARSESTORAGE_H__
