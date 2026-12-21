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

#ifndef __SIR_CONCURRENTBITSET_H__
#define __SIR_CONCURRENTBITSET_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


// Atomic per-word flags; relaxed functions do not publish external data.
// Publication requires the release/acquire pair and an external lifecycle protocol.
class SIRConcurrentBitset
{
public:
	explicit SIRConcurrentBitset( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Words( pAllocator )
	{
	}

	SIRConcurrentBitset( const SIRConcurrentBitset& ) = delete;
	SIRConcurrentBitset& operator=( const SIRConcurrentBitset& ) = delete;
	SIRConcurrentBitset( SIRConcurrentBitset&& ) = delete;
	SIRConcurrentBitset& operator=( SIRConcurrentBitset&& ) = delete;
	~SIRConcurrentBitset( void ) = default;

	bool initialize( uint32_t nBits ) noexcept
	{
		if ( nBits == 0 ) {
			return false;
		}
		const bool eResult = m_Words.initialize( ( uint32_t )( ( uint64_t( nBits ) + 63 ) / 64 ) );
		if ( eResult ) {
			m_nBits = nBits;
		}
		return eResult;
	}

	bool operator[]( uint32_t iBit ) const noexcept
	{
		return test( iBit );
	}

	bool test( uint32_t iBit ) const noexcept
	{
		return load_bit( iBit, std::memory_order_relaxed );
	}

	bool test_acquire( uint32_t iBit ) const noexcept
	{
		return load_bit( iBit, std::memory_order_acquire );
	}

	bool test_and_set( uint32_t iBit ) noexcept
	{
		return set_bit( iBit, std::memory_order_relaxed );
	}

	bool test_and_set_release( uint32_t iBit ) noexcept
	{
		return set_bit( iBit, std::memory_order_release );
	}

	bool test_and_clear( uint32_t iBit ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iBit < m_nBits, false );
		const uint64_t nMask = uint64_t( 1 ) << ( iBit & 63 );
		return ( m_Words[iBit / 64].nValue.fetch_and( ~nMask, std::memory_order_relaxed ) & nMask ) != 0;
	}

	// Coalesced relaxed word update. Set wins if masks overlap; unused
	// tail bits are masked off. One RMW for a complete word mutation.
	uint64_t update_word( uint32_t iWord, uint64_t nSet, uint64_t nClear ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iWord < m_Words.size(), uint64_t( 0 ) );
		const uint32_t nRemaining = m_nBits - iWord * 64;
		const uint64_t nValid = nRemaining >= 64 ? UINT64_MAX : ( uint64_t( 1 ) << nRemaining ) - 1;
		nSet &= nValid;
		nClear &= nValid;
		std::atomic<uint64_t>& rWord = m_Words[iWord].nValue;
		if ( nClear == 0 ) {
			return rWord.fetch_or( nSet, std::memory_order_relaxed );
		}
		if ( nSet == 0 ) {
			return rWord.fetch_and( ~nClear, std::memory_order_relaxed );
		}
		uint64_t nPrevious = rWord.load( std::memory_order_relaxed );
		while ( !rWord.compare_exchange_weak( nPrevious, ( nPrevious & ~nClear ) | nSet, std::memory_order_relaxed ) ) {
		}
		return nPrevious;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nBits;
	}

private:
	struct Word
	{
		Word( void ) noexcept = default;
		Word( const Word& ) = delete;
		Word& operator=( const Word& ) = delete;
		Word( Word&& ) = delete;
		Word& operator=( Word&& ) = delete;
		~Word( void ) = default;

		std::atomic<uint64_t> nValue{ 0 };
	};

	bool load_bit( uint32_t iBit, std::memory_order eOrder ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iBit < m_nBits, false );
		return ( m_Words[iBit / 64].nValue.load( eOrder ) & ( uint64_t( 1 ) << ( iBit & 63 ) ) ) != 0;
	}

	bool set_bit( uint32_t iBit, std::memory_order eOrder ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iBit < m_nBits, false );
		const uint64_t nMask = uint64_t( 1 ) << ( iBit & 63 );
		return ( m_Words[iBit / 64].nValue.fetch_or( nMask, eOrder ) & nMask ) != 0;
	}

	SIRConcurrentStorage<Word> m_Words;
	uint32_t m_nBits = 0;
};

#endif // __SIR_CONCURRENTBITSET_H__
