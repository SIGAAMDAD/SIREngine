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

#ifndef __SIR_INDEXEDCONTAINERITERATOR_H__
#define __SIR_INDEXEDCONTAINERITERATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRIndexViewOps.h>

#include <Core/Base/SIRAssertCore.h>

#include <assert.h>
#include <iterator>
#include <stddef.h>
#include <stdint.h>
#include <type_traits>

// Logical-index iterator for noncontiguous containers with O(1) operator[].
// Invalidate on structural mutation; never assume contiguous underlying storage.
template <typename Container, bool IS_CONST>
class SIRIndexedContainerIterator
{
	template <typename, bool>
	friend class SIRIndexedContainerIterator;

public:
	using value_type = typename Container::value_type;
	using difference_type = ptrdiff_t;
	using iterator_category = std::random_access_iterator_tag;
	using reference = typename std::conditional<IS_CONST, const value_type&, value_type&>::type;
	using pointer = typename std::conditional<IS_CONST, const value_type *, value_type *>::type;
	using owner_type = typename std::conditional<IS_CONST, const Container, Container>::type;

	constexpr SIRIndexedContainerIterator( void ) noexcept = default;

	constexpr SIRIndexedContainerIterator( const SIRIndexedContainerIterator& ) noexcept = default;
	constexpr SIRIndexedContainerIterator( SIRIndexedContainerIterator&& ) noexcept = default;
	constexpr SIRIndexedContainerIterator& operator=( const SIRIndexedContainerIterator& ) noexcept = default;
	constexpr SIRIndexedContainerIterator& operator=( SIRIndexedContainerIterator&& ) noexcept = default;
	~SIRIndexedContainerIterator( void ) = default;

	constexpr SIRIndexedContainerIterator( owner_type *pOwner, uint32_t iIndex ) noexcept
		: m_pOwner( pOwner ),
		  m_iIndex( iIndex )
	{
	}

	template <bool OTHER_CONST, typename std::enable_if<IS_CONST && !OTHER_CONST, int>::type = 0>
	constexpr SIRIndexedContainerIterator( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) noexcept
		: m_pOwner( rOther.m_pOwner ),
		  m_iIndex( rOther.m_iIndex )
	{
	}

	reference operator*( void ) const noexcept
	{
		return SIRViewOps::indexed_value<reference>( m_pOwner, m_iIndex );
	}

	pointer operator->( void ) const noexcept
	{
		return &operator*();
	}

	constexpr SIRIndexedContainerIterator& operator++( void ) noexcept
	{
		++m_iIndex;
		return *this;
	}

	constexpr SIRIndexedContainerIterator operator++( int ) noexcept
	{
		SIRIndexedContainerIterator previous( *this );
		++*this;
		return previous;
	}

	constexpr SIRIndexedContainerIterator& operator--( void ) noexcept
	{
		--m_iIndex;
		return *this;
	}

	constexpr SIRIndexedContainerIterator operator--( int ) noexcept
	{
		SIRIndexedContainerIterator previous( *this );
		--*this;
		return previous;
	}

	constexpr SIRIndexedContainerIterator& operator+=( difference_type nOffset )
	{
		SIR_ASSERT( ( nOffset >= -static_cast<difference_type>( m_iIndex ) ) && "SIRIndexedContainerIterator::operator+=: nOffset >= -static_cast<difference_type>( m_iIndex )" );
		SIR_ASSERT(
			( nOffset <= static_cast<difference_type>( UINT32_MAX - m_iIndex ) ) &&
			"SIRIndexedContainerIterator::operator+=: nOffset <= static_cast<difference_type>( UINT32_MAX - m_iIndex )" );
		const difference_type nIndex = static_cast<difference_type>( m_iIndex ) + nOffset;
		SIR_ASSERT( ( nIndex >= 0 && nIndex <= UINT32_MAX ) && "SIRIndexedContainerIterator::operator+=: nIndex >= 0 && nIndex <= UINT32_MAX" );
		m_iIndex = static_cast<uint32_t>( nIndex );
		return *this;
	}

	constexpr SIRIndexedContainerIterator& operator-=( difference_type nOffset )
	{
		SIR_ASSERT( ( nOffset != PTRDIFF_MIN ) && "SIRIndexedContainerIterator::operator-=: nOffset != PTRDIFF_MIN" );
		return *this += -nOffset;
	}

	constexpr SIRIndexedContainerIterator operator+( difference_type nOffset ) const
	{
		SIRIndexedContainerIterator result( *this );
		return result += nOffset;
	}

	friend constexpr SIRIndexedContainerIterator operator+( difference_type nOffset, const SIRIndexedContainerIterator& rIterator )
	{
		return rIterator + nOffset;
	}

	constexpr SIRIndexedContainerIterator operator-( difference_type nOffset ) const
	{
		SIRIndexedContainerIterator result( *this );
		return result -= nOffset;
	}

	template <bool OTHER_CONST>
	constexpr difference_type operator-( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const
	{
		SIR_ASSERT( ( m_pOwner == rOther.m_pOwner ) && "SIRIndexedContainerIterator::operator-: m_pOwner == rOther.m_pOwner" );
		return static_cast<difference_type>( m_iIndex ) - static_cast<difference_type>( rOther.m_iIndex );
	}

	reference operator[]( difference_type nOffset ) const
	{
		return *( *this + nOffset );
	}

	template <bool OTHER_CONST>
	constexpr bool operator==( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return m_pOwner == rOther.m_pOwner && m_iIndex == rOther.m_iIndex;
	}

	template <bool OTHER_CONST>
	constexpr bool operator!=( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return !( *this == rOther );
	}

	template <bool OTHER_CONST>
	constexpr bool operator<( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const
	{
		SIR_ASSERT( ( m_pOwner == rOther.m_pOwner ) && "SIRIndexedContainerIterator::operator<: m_pOwner == rOther.m_pOwner" );
		return m_iIndex < rOther.m_iIndex;
	}

	template <bool OTHER_CONST>
	constexpr bool operator>( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const
	{
		return rOther < *this;
	}

	template <bool OTHER_CONST>
	constexpr bool operator<=( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const
	{
		return !( rOther < *this );
	}

	template <bool OTHER_CONST>
	constexpr bool operator>=( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const
	{
		return !( *this < rOther );
	}

private:
	owner_type *m_pOwner = nullptr;
	uint32_t m_iIndex = 0;
};

#endif // __SIR_INDEXEDCONTAINERITERATOR_H__
