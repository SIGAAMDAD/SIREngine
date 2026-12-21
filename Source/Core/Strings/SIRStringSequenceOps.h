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

#ifndef __SIR_STRINGSEQUENCEOPS_H__
#define __SIR_STRINGSEQUENCEOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRStringView.h>
#include <Core/Base/SIRAssertCore.h>
#include <iterator>

// Value-returning input iterator. Lookup cost is the sequence's byte lookup cost.
// No contiguous or random-access guarantee. Mutation invalidates iterators.
template <typename TSequence>
class SIRStringByteIterator final
{
public:
	using iterator_category = std::input_iterator_tag;
	using value_type = char;
	using difference_type = ptrdiff_t;
	using reference = char;
	using pointer = void;
	SIRStringByteIterator( void ) noexcept = default;
	SIRStringByteIterator( const SIRStringByteIterator& rOther ) noexcept = default;
	SIRStringByteIterator( SIRStringByteIterator&& rOther ) noexcept = default;
	SIRStringByteIterator& operator=( const SIRStringByteIterator& rOther ) noexcept = default;
	SIRStringByteIterator& operator=( SIRStringByteIterator&& rOther ) noexcept = default;
	~SIRStringByteIterator( void ) noexcept = default;

	SIRStringByteIterator( const TSequence *pOwner, uint32_t iByte ) noexcept
		: m_pOwner( pOwner ),
		  m_iByte( iByte )
	{
	}

	char operator*( void ) const noexcept
	{
		char nByte = 0;
		SIR_CHECK( m_pOwner != nullptr && m_pOwner->tryGetByte( m_iByte, nByte ) );
		return nByte;
	}

	SIRStringByteIterator& operator++( void ) noexcept
	{
		++m_iByte;
		return *this;
	}

	SIRStringByteIterator operator++( int ) noexcept
	{
		SIRStringByteIterator old = *this;
		++*this;
		return old;
	}

	bool operator==( const SIRStringByteIterator& other ) const noexcept
	{
		return m_pOwner == other.m_pOwner && m_iByte == other.m_iByte;
	}

	bool operator!=( const SIRStringByteIterator& other ) const noexcept
	{
		return !( *this == other );
	}

private:
	const TSequence *m_pOwner{};
	uint32_t m_iByte{};
};

// Logical operations do not flatten or allocate. Substring search is O(n*m)
// iterator steps in the worst case; use native contiguous kernels when possible.
class SIRStringSequenceOps final
{
public:
	template <typename TSequence>
	static int compare( const TSequence& text, SIRStringView other ) noexcept
	{
		typename TSequence::const_iterator iter = text.begin();
		const uint32_t nShared = text.size() < other.size() ? text.size() : other.size();
		for ( uint32_t i = 0; i < nShared; ++i, ++iter ) {
			const uint8_t nLeft = static_cast<uint8_t>( *iter );
			const uint8_t nRight = static_cast<uint8_t>( other[i] );
			if ( nLeft != nRight ) {
				return nLeft < nRight ? -1 : 1;
			}
		}
		return text.size() == other.size() ? 0 : ( text.size() < other.size() ? -1 : 1 );
	}

	template <typename TIterator>
	static bool matches( TIterator iter, SIRStringView needle ) noexcept
	{
		for ( uint32_t i = 0; i < needle.size(); ++i, ++iter ) {
			if ( *iter != needle[i] ) {
				return false;
			}
		}
		return true;
	}

	template <typename TSequence>
	static uint32_t find( const TSequence& text, SIRStringView needle, uint32_t iStart, bool bReverse = false ) noexcept
	{
		if ( needle.size() > text.size() ) {
			return UINT32_MAX;
		}
		const uint32_t iLast = text.size() - needle.size();
		if ( !bReverse && iStart > iLast ) {
			return UINT32_MAX;
		}
		const uint32_t iEnd = bReverse && iStart < iLast ? iStart : iLast;
		if ( needle.empty() ) {
			return bReverse ? iEnd : iStart;
		}
		typename TSequence::const_iterator iter = text.begin();
		uint32_t i = 0;
		if ( !bReverse ) {
			for ( ; i < iStart; ++i, ++iter ) {
			}
		}
		uint32_t iFound = UINT32_MAX;
		for ( ; i <= iEnd; ++i, ++iter ) {
			if ( matches( iter, needle ) ) {
				if ( !bReverse ) {
					return i;
				}
				iFound = i;
			}
		}
		return iFound;
	}

	template <typename TSequence>
	static uint32_t copy( const TSequence& text, char *pOutput, uint32_t nCount, uint32_t iStart ) noexcept
	{
		SIR_CHECK( iStart <= text.size() );
		const uint32_t nBytes = nCount < text.size() - iStart ? nCount : text.size() - iStart;
		typename TSequence::const_iterator iter = text.begin();
		for ( uint32_t i = 0; i < iStart; ++i ) {
			++iter;
		}
		for ( uint32_t i = 0; i < nBytes; ++i, ++iter ) {
			pOutput[i] = *iter;
		}
		return nBytes;
	}
};
#endif // __SIR_STRINGSEQUENCEOPS_H__
