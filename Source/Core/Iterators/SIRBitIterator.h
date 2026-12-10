// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_BIT_ITERATOR_H__
#define __SIR_BIT_ITERATOR_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Detail/SIRBitWords.h>
class SIRBitReference
{
public:
	SIRBitReference( uint64_t *pWords, uint32_t iBit ) noexcept : m_pWords( pWords ), m_iBit( iBit ) {}
	operator bool( void ) const noexcept { return SIRBitWords::test_bit( m_pWords, m_iBit ); }
	SIRBitReference& operator=( bool bValue ) noexcept { SIRBitWords::set_bit( m_pWords, m_iBit, bValue ); return *this; }
	SIRBitReference& operator=( const SIRBitReference& rOther ) noexcept { return *this = static_cast<bool>( rOther ); }
	void flip( void ) noexcept { SIRBitWords::flip_bit( m_pWords, m_iBit ); }
	bool operator~( void ) const noexcept { return !static_cast<bool>( *this ); }
	friend void swap( SIRBitReference left, SIRBitReference right ) noexcept
	{
		const bool bValue = left;
		left = right;
		right = bValue;
	}
private:
	uint64_t *m_pWords;
	uint32_t m_iBit;
};

template <bool bConst>
class SIRBitIterator
{
	template <bool> friend class SIRBitIterator;
	using Word = typename std::conditional<bConst, const uint64_t, uint64_t>::type;
public:
	using iterator_category = std::random_access_iterator_tag;
	using value_type = bool;
	using difference_type = ptrdiff_t;
	using pointer = void;
	using reference = typename std::conditional<bConst, bool, SIRBitReference>::type;
	SIRBitIterator( void ) noexcept = default;
	SIRBitIterator( Word *pWords, uint32_t iBit ) noexcept : m_pWords( pWords ), m_iBit( iBit ) {}
	template <bool bOther, typename std::enable_if<bConst && !bOther, int>::type = 0>
	SIRBitIterator( const SIRBitIterator<bOther>& rOther ) noexcept : m_pWords( rOther.m_pWords ), m_iBit( rOther.m_iBit ) {}
	reference operator*( void ) const noexcept
	{
		if constexpr ( bConst ) { return SIRBitWords::test_bit( m_pWords, m_iBit ); }
		else { return SIRBitReference( m_pWords, m_iBit ); }
	}
	SIRBitIterator& operator++( void ) noexcept { ++m_iBit; return *this; }
	SIRBitIterator operator++( int ) noexcept { SIRBitIterator previous( *this ); ++*this; return previous; }
	SIRBitIterator& operator--( void ) noexcept { --m_iBit; return *this; }
	SIRBitIterator operator--( int ) noexcept { SIRBitIterator previous( *this ); --*this; return previous; }
	SIRBitIterator& operator+=( difference_type nOffset ) noexcept { m_iBit = static_cast<uint32_t>( static_cast<int64_t>( m_iBit ) + nOffset ); return *this; }
	SIRBitIterator& operator-=( difference_type nOffset ) noexcept { return *this += -nOffset; }
	SIRBitIterator operator+( difference_type nOffset ) const noexcept { SIRBitIterator result( *this ); return result += nOffset; }
	SIRBitIterator operator-( difference_type nOffset ) const noexcept { SIRBitIterator result( *this ); return result -= nOffset; }
	friend SIRBitIterator operator+( difference_type nOffset, SIRBitIterator iterator ) noexcept { return iterator += nOffset; }
	reference operator[]( difference_type nOffset ) const noexcept { return *( *this + nOffset ); }
	template <bool bOther> difference_type operator-( const SIRBitIterator<bOther>& rOther ) const noexcept { return static_cast<difference_type>( static_cast<int64_t>( m_iBit ) - rOther.m_iBit ); }
	template <bool bOther> bool operator==( const SIRBitIterator<bOther>& rOther ) const noexcept { return m_pWords == rOther.m_pWords && m_iBit == rOther.m_iBit; }
	template <bool bOther> bool operator!=( const SIRBitIterator<bOther>& rOther ) const noexcept { return !( *this == rOther ); }
	template <bool bOther> bool operator<( const SIRBitIterator<bOther>& rOther ) const noexcept { return m_iBit < rOther.m_iBit; }
	template <bool bOther> bool operator>( const SIRBitIterator<bOther>& rOther ) const noexcept { return rOther < *this; }
	template <bool bOther> bool operator<=( const SIRBitIterator<bOther>& rOther ) const noexcept { return !( rOther < *this ); }
	template <bool bOther> bool operator>=( const SIRBitIterator<bOther>& rOther ) const noexcept { return !( *this < rOther ); }
private:
	Word *m_pWords = nullptr;
	uint32_t m_iBit = 0;
};
#endif // __SIR_BIT_ITERATOR_H__
