// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_INDEXEDCONTAINERITERATOR_H__
#define __SIR_INDEXEDCONTAINERITERATOR_H__

#include <Core/Containers/Detail/SIRIndexViewOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/SIRPCH.h>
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

	SIRIndexedContainerIterator( void ) noexcept = default;

	SIRIndexedContainerIterator( owner_type *pOwner, uint32_t iIndex ) noexcept
		: m_pOwner( pOwner ),
		  m_iIndex( iIndex )
	{
	}

	template <bool OTHER_CONST, typename std::enable_if<IS_CONST && !OTHER_CONST, int>::type = 0>
	SIRIndexedContainerIterator( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) noexcept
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

	SIRIndexedContainerIterator& operator++( void ) noexcept
	{
		++m_iIndex;
		return *this;
	}

	SIRIndexedContainerIterator operator++( int ) noexcept
	{
		return SIRViewOps::post_increment( *this );
	}

	SIRIndexedContainerIterator& operator--( void ) noexcept
	{
		--m_iIndex;
		return *this;
	}

	SIRIndexedContainerIterator operator--( int ) noexcept
	{
		SIRIndexedContainerIterator previous( *this );
		--*this;
		return previous;
	}

	SIRIndexedContainerIterator& operator+=( difference_type nOffset ) noexcept
	{
		SIR_ASSERT( nOffset >= -static_cast<difference_type>( m_iIndex ) );
		SIR_ASSERT( nOffset <= static_cast<difference_type>( UINT32_MAX - m_iIndex ) );
		const difference_type nIndex = static_cast<difference_type>( m_iIndex ) + nOffset;
		SIR_ASSERT( nIndex >= 0 && nIndex <= UINT32_MAX );
		m_iIndex = static_cast<uint32_t>( nIndex );
		return *this;
	}

	SIRIndexedContainerIterator& operator-=( difference_type nOffset ) noexcept
	{
		SIR_ASSERT( nOffset != PTRDIFF_MIN );
		return *this += -nOffset;
	}

	SIRIndexedContainerIterator operator+( difference_type nOffset ) const noexcept
	{
		SIRIndexedContainerIterator result( *this );
		return result += nOffset;
	}

	friend SIRIndexedContainerIterator operator+( difference_type nOffset, const SIRIndexedContainerIterator& rIterator ) noexcept
	{
		return rIterator + nOffset;
	}

	SIRIndexedContainerIterator operator-( difference_type nOffset ) const noexcept
	{
		SIRIndexedContainerIterator result( *this );
		return result -= nOffset;
	}

	template <bool OTHER_CONST>
	difference_type operator-( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		SIR_ASSERT( m_pOwner == rOther.m_pOwner );
		return static_cast<difference_type>( m_iIndex ) - static_cast<difference_type>( rOther.m_iIndex );
	}

	reference operator[]( difference_type nOffset ) const noexcept
	{
		return *( *this + nOffset );
	}

	template <bool OTHER_CONST>
	bool operator==( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return m_pOwner == rOther.m_pOwner && m_iIndex == rOther.m_iIndex;
	}

	template <bool OTHER_CONST>
	bool operator!=( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return !( *this == rOther );
	}

	template <bool OTHER_CONST>
	bool operator<( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		SIR_ASSERT( m_pOwner == rOther.m_pOwner );
		return m_iIndex < rOther.m_iIndex;
	}

	template <bool OTHER_CONST>
	bool operator>( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return rOther < *this;
	}

	template <bool OTHER_CONST>
	bool operator<=( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return !( rOther < *this );
	}

	template <bool OTHER_CONST>
	bool operator>=( const SIRIndexedContainerIterator<Container, OTHER_CONST>& rOther ) const noexcept
	{
		return !( *this < rOther );
	}

private:
	owner_type *m_pOwner = nullptr;
	uint32_t m_iIndex = 0;
};

#endif // __SIR_INDEXEDCONTAINERITERATOR_H__
