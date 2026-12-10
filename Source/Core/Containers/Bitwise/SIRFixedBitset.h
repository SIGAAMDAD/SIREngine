// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_FIXEDBITSET_H__
#define __SIR_FIXEDBITSET_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRBitWords.h>
#include <stdint.h>

template <auto nExtent>
class SIRFixedBitset
{
	static constexpr uint32_t N = SIRTemplateExtent<nExtent>::template as<uint32_t>();
	static constexpr uint32_t WORD_COUNT = SIRBitWords::word_count( N );

public:
	using size_type = uint32_t;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return N;
	}

	bool test( uint32_t iBit ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iBit < N, false );
		return SIRBitWords::test_bit( m_szWords, iBit );
	}

	bool set( uint32_t iBit, bool bValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iBit >= N ), false );
		SIRBitWords::set_bit( m_szWords, iBit, bValue );
		return true;
	}

	// Use for unpredictable mixed Boolean values; ordinary trySet is unchanged.
	bool try_set_unpredictable( uint32_t iBit, bool bValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iBit >= N ), false );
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

	bool contains( uint32_t iBit ) const noexcept
	{
		return iBit < N && test( iBit );
	}

	bool reset( uint32_t iBit ) noexcept
	{
		return set( iBit, false );
	}

	bool flip( uint32_t iBit ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iBit >= N ), false );
		SIRBitWords::flip_bit( m_szWords, iBit );
		return true;
	}

	// Flip [iFirstBit, iFirstBit + nCount); no allocation or per-bit loop.
	bool try_flip_range( uint32_t iFirstBit, uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iFirstBit > N || nCount > N - iFirstBit ), false );

		SIRBitWords::flip_range( m_szWords, iFirstBit, nCount );
		return true;
	}

	bool try_set_range( uint32_t iFirstBit, uint32_t nCount, bool bValue = true ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iFirstBit > N || nCount > N - iFirstBit ), false );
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
