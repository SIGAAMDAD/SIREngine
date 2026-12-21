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

#ifndef __SIR_FIXEDBITSET_H__
#define __SIR_FIXEDBITSET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Detail/SIRContainerValidation.h>

#include <Core/Base/SIRIndexViewOps.h>


#include <Core/Algorithms/SIRBitWords.h>
#include <stdint.h>

template <auto nExtent>
class SIRFixedBitset
{
	static constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();
	static constexpr uint32_t WORD_COUNT = SIRBitWords::word_count( N );

public:
	using size_type = uint32_t;

	constexpr SIRFixedBitset( void ) noexcept = default;
	constexpr SIRFixedBitset( const SIRFixedBitset& rOther ) noexcept = default;
	constexpr SIRFixedBitset( SIRFixedBitset&& rOther ) noexcept = default;
	constexpr SIRFixedBitset& operator=( const SIRFixedBitset& rOther ) noexcept = default;
	constexpr SIRFixedBitset& operator=( SIRFixedBitset&& rOther ) noexcept = default;
	~SIRFixedBitset( void ) noexcept = default;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return N;
	}

	constexpr bool operator[]( uint32_t iBit ) const
	{
		return test( iBit );
	}

	constexpr bool set( uint32_t iBit )
	{
		return set( iBit, true );
	}

	constexpr bool test( uint32_t iBit ) const
	{
		if ( iBit >= N ) {
			SIR_ASSERT( iBit < N && "SIRFixedBitset::test: bit index out of range" );
			return false;
		}
		return ( m_szWords[iBit >> 6] & ( UINT64_C( 1 ) << ( iBit & 63u ) ) ) != 0;
	}

	constexpr bool try_test( uint32_t iBit, bool& rbValue ) const noexcept
	{
		if ( iBit >= N ) {
			rbValue = false;
			return false;
		}
		rbValue = ( m_szWords[iBit >> 6] & ( UINT64_C( 1 ) << ( iBit & 63u ) ) ) != 0;
		return true;
	}

	constexpr bool set( uint32_t iBit, bool bValue )
	{
		const bool bResult = try_set( iBit, bValue );
		SIR_ASSERT( bResult && "SIRFixedBitset::set: bit index out of range" );
		return bResult;
	}

	constexpr bool try_set( uint32_t iBit, bool bValue = true ) noexcept
	{
		if ( iBit >= N ) {
			return false;
		}
		const uint64_t nMask = UINT64_C( 1 ) << ( iBit & 63u );
		uint64_t& rWord = m_szWords[iBit >> 6];
		rWord = bValue ? rWord | nMask : rWord & ~nMask;
		return true;
	}

	// Use for unpredictable mixed Boolean values; ordinary trySet is unchanged.
	bool try_set_unpredictable( uint32_t iBit, bool bValue ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( iBit >= N ), false );
		SIRBitWords::set_bit_unpredictable( m_szWords, iBit, bValue );
		return true;
	}

	// Coalesce several bit assignments into one word update. Masks must be
	// disjoint and may address only logical bits, including the final word.
	bool try_apply_word_masks( uint32_t iWord, uint64_t nSet, uint64_t nClear ) noexcept
	{
		if ( iWord >= WORD_COUNT || ( nSet & nClear ) != 0 ) {
			return false;
		}
		if ( iWord + 1 == WORD_COUNT && ( ( nSet | nClear ) & ~SIRBitWords::mask_tail( N % 64 ) ) != 0 ) {
			return false;
		}
		SIRBitWords::apply_word_masks( m_szWords[iWord], nSet, nClear );
		return true;
	}

	using value_type = bool;

	bool any( void ) const noexcept
	{
		return SIRBitWords::any_words( m_szWords, WORD_COUNT );
	}

	bool none( void ) const noexcept
	{
		return !any();
	}

	bool all( void ) const noexcept
	{
		return SIRBitWords::all_bits( m_szWords, N );
	}

	constexpr bool contains( uint32_t iBit ) const noexcept
	{
		return iBit < N && ( ( m_szWords[iBit >> 6] & ( UINT64_C( 1 ) << ( iBit & 63u ) ) ) != 0 );
	}

	constexpr bool reset( uint32_t iBit )
	{
		return set( iBit, false );
	}

	constexpr bool flip( uint32_t iBit )
	{
		const bool bResult = try_flip( iBit );
		SIR_ASSERT( bResult && "SIRFixedBitset::flip: bit index out of range" );
		return bResult;
	}

	constexpr bool try_flip( uint32_t iBit ) noexcept
	{
		if ( iBit >= N ) {
			return false;
		}
		m_szWords[iBit >> 6] ^= UINT64_C( 1 ) << ( iBit & 63u );
		return true;
	}

	// Flip [iFirstBit, iFirstBit + nCount); no allocation or per-bit loop.
	bool try_flip_range( uint32_t iFirstBit, uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( iFirstBit > N || nCount > N - iFirstBit ), false );

		SIRBitWords::flip_range( m_szWords, iFirstBit, nCount );
		return true;
	}

	bool try_set_range( uint32_t iFirstBit, uint32_t nCount, bool bValue = true ) noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( !( iFirstBit > N || nCount > N - iFirstBit ), false );
		SIRBitWords::assign_range( m_szWords, iFirstBit, nCount, bValue );
		return true;
	}

	bool try_reset_range( uint32_t iFirstBit, uint32_t nCount ) noexcept
	{
		return try_set_range( iFirstBit, nCount, false );
	}

	void set_all( void ) noexcept
	{
		SIRBitWords::set_all_bits( m_szWords, N );
	}

	void flip_all( void ) noexcept
	{
		SIRBitWords::flip_all_bits( m_szWords, N );
	}

	void reset( void ) noexcept
	{
		clear();
	}

	void bitwise( const SIRFixedBitset& rOther, SIRSIMDBitwiseOp eOp ) noexcept
	{
		if ( static_cast<uint32_t>( eOp ) > 3 ) {
			return;
		}
		SIRBitWords::bitwise( m_szWords, rOther.m_szWords, WORD_COUNT, eOp );
		SIRBitWords::mask_unused_bits( m_szWords, N );
	}

	uint64_t count_intersection( const SIRFixedBitset& rOther ) const noexcept
	{
		return SIRBitWords::count_intersection( m_szWords, rOther.m_szWords, WORD_COUNT );
	}

	uint64_t count_intersection_and_not( const SIRFixedBitset& rOther, const SIRFixedBitset& rExcluded ) const noexcept
	{
		return SIRBitWords::count_intersection_and_not( m_szWords, rOther.m_szWords, rExcluded.m_szWords, WORD_COUNT );
	}

	uint32_t count( void ) const noexcept
	{
		return SIRBitWords::count_bits( m_szWords, WORD_COUNT );
	}

	uint32_t find_first_set( void ) const noexcept
	{
		return SIRBitWords::find_first_set( m_szWords, N );
	}

	// Enumerate only populated bit positions, in ascending order. The callback
	// may read this bitset but must not structurally modify it during traversal.
	template <typename Visitor>
	void for_each_set_bit( Visitor&& visitor ) const
	{
		SIRBitWords::visit_set_bits<( WORD_COUNT >= 16 )>( m_szWords, WORD_COUNT, visitor );
	}

	void clear( void ) noexcept
	{
		memset( m_szWords, 0, sizeof( m_szWords ) );
	}

private:
	static_assert( N > 0, "Fixed bitset requires nonzero bit capacity" );
	uint64_t m_szWords[WORD_COUNT] = {};
};

#endif // __SIR_FIXEDBITSET_H__
