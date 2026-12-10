// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_BITVECTOR_H__
#define __SIR_BITVECTOR_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRBitWords.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRVector.h>

class SIRBitVector
{
public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	explicit SIRBitVector( const SIRContainerAllocator *pAllocator ) noexcept
		: m_words( pAllocator )
	{
	}

	uint32_t size( void ) const noexcept
	{
		return m_nBits;
	}

	uint32_t word_count( void ) const noexcept
	{
		return m_words.size();
	}

	bool resize( uint32_t nBits )
	{
		const uint32_t nWords = SIRBitWords::word_count( nBits );
		if ( nWords != m_words.size() ) {
			const bool eResult = m_words.resize( nWords );
			if ( !eResult ) {
				return eResult;
			}
		}
		m_nBits = nBits;
		SIRBitWords::mask_unused_bits( m_words.data(), nBits );
		return true;
	}

	bool test( uint32_t iBit ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iBit < m_nBits, false );
		return test_unchecked( iBit );
	}

	// Unchecked access requires iBit < getSize(); checked operations retain their contract.
	bool test_unchecked( uint32_t iBit ) const noexcept
	{
		return SIRBitWords::test_bit( m_words.data(), iBit );
	}

	void set_unchecked( uint32_t iBit ) noexcept
	{
		SIRBitWords::set_bit( m_words.data(), iBit, true );
	}

	void reset_unchecked( uint32_t iBit ) noexcept
	{
		SIRBitWords::set_bit( m_words.data(), iBit, false );
	}

	void flip_unchecked( uint32_t iBit ) noexcept
	{
		SIRBitWords::flip_bit( m_words.data(), iBit );
	}

	bool set( uint32_t iBit, bool bValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iBit >= m_nBits ), false );
		SIRBitWords::set_bit( m_words.data(), iBit, bValue );
		return true;
	}

	// Use for unpredictable mixed Boolean values; ordinary trySet is unchanged.
	bool try_set_unpredictable( uint32_t iBit, bool bValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iBit >= m_nBits ), false );
		SIRBitWords::set_bit_unpredictable( m_words.data(), iBit, bValue );
		return true;
	}

	// Coalesce several bit assignments into one word update. Masks must be
	// disjoint and may address only logical bits, including the final word.
	bool try_apply_word_masks( uint32_t iWord, uint64_t nSet, uint64_t nClear ) noexcept
	{
		if ( iWord >= m_words.size() || ( nSet & nClear ) != 0 ) {
			return false;
		}
		if ( iWord + 1 == m_words.size() && ( ( nSet | nClear ) & ~SIRBitWords::mask_tail( m_nBits % 64 ) ) != 0 ) {
			return false;
		}
		SIRBitWords::apply_word_masks( m_words.data()[iWord], nSet, nClear );
		return true;
	}

	using value_type = bool;

	bool any( void ) const noexcept
	{
		return SIRBitWords::any_words( m_words.data(), m_words.size() );
	}

	bool none( void ) const noexcept
	{
		return !any();
	}

	bool all( void ) const noexcept
	{
		return SIRBitWords::all_bits( m_words.data(), m_nBits );
	}

	bool contains( uint32_t iBit ) const noexcept
	{
		return iBit < m_nBits && test( iBit );
	}

	bool reset( uint32_t iBit ) noexcept
	{
		return set( iBit, false );
	}

	bool flip( uint32_t iBit ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iBit >= m_nBits ), false );
		flip_unchecked( iBit );
		return true;
	}

	// Flip [iFirstBit, iFirstBit + nCount); no allocation or per-bit loop.
	bool try_flip_range( uint32_t iFirstBit, uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iFirstBit > m_nBits || nCount > m_nBits - iFirstBit ), false );

		SIRBitWords::flip_range( m_words.data(), iFirstBit, nCount );
		return true;
	}

	bool try_set_range( uint32_t iFirstBit, uint32_t nCount, bool bValue = true ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( iFirstBit > m_nBits || nCount > m_nBits - iFirstBit ), false );
		SIRBitWords::assign_range( m_words.data(), iFirstBit, nCount, bValue );
		return true;
	}

	bool try_reset_range( uint32_t iFirstBit, uint32_t nCount ) noexcept
	{
		return try_set_range( iFirstBit, nCount, false );
	}

	void set_all( void ) noexcept
	{
		SIRBitWords::set_all_bits( m_words.data(), m_nBits );
	}

	void flip_all( void ) noexcept
	{
		SIRBitWords::flip_all_bits( m_words.data(), m_nBits );
	}

	void reset( void ) noexcept
	{
		clear();
	}

	// Apply the requested word-wise operation without changing size or allocation.
	// Exact aliases (including this == &rOther) are supported.
	bool try_bitwise( const SIRBitVector& rOther, SIRSIMDBitwiseOp eOp ) noexcept
	{
		if ( m_nBits != rOther.m_nBits || static_cast<uint32_t>( eOp ) > 3 ) {
			return false;
		}

		const uint32_t nWords = m_words.size();
		SIRBitWords::bitwise( m_words.data(), rOther.m_words.data(), nWords, eOp );
		return true;
	}

	bool try_count_intersection( const SIRBitVector& rOther, uint64_t *pCount ) const noexcept
	{
		if ( pCount == nullptr || m_nBits != rOther.m_nBits ) {
			return false;
		}
		*pCount = SIRBitWords::count_intersection( m_words.data(), rOther.m_words.data(), m_words.size() );
		return true;
	}

	bool try_count_intersection_and_not( const SIRBitVector& rOther, const SIRBitVector& rExcluded, uint64_t *pCount ) const noexcept
	{
		if ( pCount == nullptr || m_nBits != rOther.m_nBits || m_nBits != rExcluded.m_nBits ) {
			return false;
		}
		*pCount = SIRBitWords::count_intersection_and_not( m_words.data(), rOther.m_words.data(), rExcluded.m_words.data(), m_words.size() );
		return true;
	}

	uint32_t count( void ) const noexcept
	{
		return SIRBitWords::count_bits( m_words.data(), m_words.size() );
	}

	uint32_t find_first_set( void ) const noexcept
	{
		return SIRBitWords::find_first_set( m_words.data(), m_nBits );
	}

	// Enumerate only populated bit positions, in ascending order. The callback
	// may read this bitset but must not structurally modify it during traversal.
	template <typename Visitor>
	void for_each_set_bit( Visitor&& visitor ) const
	{
		SIRBitWords::visit_set_bits( m_words.data(), m_words.size(), visitor );
	}

	bool shrink_to_fit( void )
	{
		return m_words.shrink_to_fit();
	}

	void clear_and_release( void ) noexcept
	{
		m_words.clear();
		m_nBits = 0;
		m_words.shrink_to_fit();
	}

	void clear( void ) noexcept
	{
		if ( !m_words.empty() ) {
			memset( m_words.data(), 0, static_cast<size_t>( m_words.size() ) * sizeof( uint64_t ) );
		}
	}

private:
	SIRVector<uint64_t> m_words;
	uint32_t m_nBits = 0;
};

#endif // __SIR_BITVECTOR_H__
