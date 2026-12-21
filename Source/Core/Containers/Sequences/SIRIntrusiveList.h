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

#ifndef __SIR_INTRUSIVELIST_H__
#define __SIR_INTRUSIVELIST_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRContainerValidation.h>

#include <iterator>
#include <type_traits>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <stdint.h>

// Link lifetime is owned by the containing object, never by this list.
struct SIRIntrusiveLink
{
	SIRIntrusiveLink *pPrevious;
	SIRIntrusiveLink *pNext;
	const void *pOwner;
};

class SIRIntrusiveList
{
public:
	using size_type = uint32_t;

	using value_type = SIRIntrusiveLink;
	using difference_type = ptrdiff_t;

	template <bool IS_CONST>
	class IteratorBase
	{
		template <bool>
		friend class IteratorBase;

	public:
		using value_type = SIRIntrusiveLink;
		using difference_type = ptrdiff_t;
		using iterator_category = std::forward_iterator_tag;
		using pointer = typename std::conditional<IS_CONST, const value_type *, value_type *>::type;
		using reference = typename std::conditional<IS_CONST, const value_type&, value_type&>::type;

		constexpr IteratorBase( void ) noexcept = default;

		constexpr IteratorBase( const IteratorBase& ) noexcept = default;
		constexpr IteratorBase( IteratorBase&& ) noexcept = default;
		constexpr IteratorBase& operator=( const IteratorBase& ) noexcept = default;
		constexpr IteratorBase& operator=( IteratorBase&& ) noexcept = default;
		~IteratorBase( void ) = default;

		explicit constexpr IteratorBase( pointer pLink ) noexcept
			: m_pLink( pLink )
		{
		}

		template <bool OTHER_CONST, typename std::enable_if<IS_CONST && !OTHER_CONST, int>::type = 0>
		constexpr IteratorBase( const IteratorBase<OTHER_CONST>& rOther ) noexcept
			: m_pLink( rOther.m_pLink )
		{
		}

		constexpr reference operator*( void ) const
		{
			SIR_ASSERT( ( m_pLink != nullptr ) && "SIRIntrusiveList::operator*: m_pLink != nullptr" );
			return *m_pLink;
		}

		constexpr pointer operator->( void ) const noexcept
		{
			return m_pLink;
		}

		constexpr IteratorBase& operator++( void )
		{
			SIR_ASSERT( ( m_pLink != nullptr ) && "SIRIntrusiveList::operator++: m_pLink != nullptr" );
			m_pLink = m_pLink->pNext;
			return *this;
		}

		constexpr IteratorBase operator++( int )
		{
			IteratorBase old( *this );
			++*this;
			return old;
		}

		constexpr bool operator==( const IteratorBase& rOther ) const noexcept
		{
			return m_pLink == rOther.m_pLink;
		}

		constexpr bool operator!=( const IteratorBase& rOther ) const noexcept
		{
			return !( *this == rOther );
		}

	private:
		pointer m_pLink = nullptr;
	};

	using iterator = IteratorBase<false>;
	using const_iterator = IteratorBase<true>;

	explicit SIRIntrusiveList( void ) noexcept = default;

	~SIRIntrusiveList() noexcept
	{
		clear();
	}

	SIRIntrusiveList( const SIRIntrusiveList& ) = delete;
	SIRIntrusiveList& operator=( const SIRIntrusiveList& ) = delete;
	SIRIntrusiveList( SIRIntrusiveList&& ) = delete;
	SIRIntrusiveList& operator=( SIRIntrusiveList&& ) = delete;


	constexpr iterator begin( void ) noexcept
	{
		return iterator( m_pHead );
	}

	constexpr iterator end( void ) noexcept
	{
		return iterator();
	}

	constexpr const_iterator begin( void ) const noexcept
	{
		return const_iterator( m_pHead );
	}

	constexpr const_iterator end( void ) const noexcept
	{
		return const_iterator();
	}

	constexpr const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const_iterator cend( void ) const noexcept
	{
		return end();
	}

	bool pop_front( SIRIntrusiveLink **ppLink ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( ppLink == nullptr ), false );
		*ppLink = nullptr;
		if ( m_pHead == nullptr ) {
			return false;
		}
		*ppLink = m_pHead;
		return try_remove( m_pHead );
	}

	bool pop_back( SIRIntrusiveLink **ppLink ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( ppLink == nullptr ), false );
		*ppLink = nullptr;
		if ( m_pTail == nullptr ) {
			return false;
		}
		*ppLink = m_pTail;
		return try_remove( m_pTail );
	}

	constexpr uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	constexpr bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	constexpr SIRIntrusiveLink *front( void ) noexcept
	{
		return m_pHead;
	}

	constexpr const SIRIntrusiveLink *front( void ) const noexcept
	{
		return m_pHead;
	}

	constexpr SIRIntrusiveLink *back( void ) noexcept
	{
		return m_pTail;
	}

	constexpr const SIRIntrusiveLink *back( void ) const noexcept
	{
		return m_pTail;
	}

	bool push_back( SIRIntrusiveLink *pLink ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( pLink == nullptr || pLink->pOwner != nullptr ), false );
		if ( m_nSize == UINT32_MAX ) {
			return false;
		}
		pLink->pPrevious = m_pTail;
		pLink->pNext = nullptr;
		pLink->pOwner = this;
		if ( m_pTail != nullptr ) {
			m_pTail->pNext = pLink;
		} else {
			m_pHead = pLink;
		}
		m_pTail = pLink;
		++m_nSize;
		return true;
	}

	bool push_front( SIRIntrusiveLink *pLink ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( pLink == nullptr || pLink->pOwner != nullptr ), false );
		if ( m_nSize == UINT32_MAX ) {
			return false;
		}
		pLink->pPrevious = nullptr;
		pLink->pNext = m_pHead;
		pLink->pOwner = this;
		if ( m_pHead != nullptr ) {
			m_pHead->pPrevious = pLink;
		} else {
			m_pTail = pLink;
		}
		m_pHead = pLink;
		++m_nSize;
		return true;
	}

	bool try_remove( SIRIntrusiveLink *pLink ) noexcept
	{
		if ( pLink == nullptr || pLink->pOwner != this ) {
			return false;
		}
		if ( pLink->pPrevious != nullptr ) {
			pLink->pPrevious->pNext = pLink->pNext;
		} else {
			m_pHead = pLink->pNext;
		}
		if ( pLink->pNext != nullptr ) {
			pLink->pNext->pPrevious = pLink->pPrevious;
		} else {
			m_pTail = pLink->pPrevious;
		}
		pLink->pPrevious = nullptr;
		pLink->pNext = nullptr;
		pLink->pOwner = nullptr;
		--m_nSize;
		return true;
	}

	bool try_erase( iterator position, iterator& rNext ) noexcept
	{
		SIRIntrusiveLink *pLink = position.operator->();
		if ( pLink == nullptr || pLink->pOwner != this ) {
			rNext = end();
			return false;
		}
		rNext = iterator( pLink->pNext );
		return try_remove( pLink );
	}

	iterator erase( iterator position )
	{
		iterator next;
		const bool bRemoved = try_erase( position, next );
		SIR_ASSERT( bRemoved && "SIRIntrusiveList::erase: iterator does not belong to this list" );
		return next;
	}

	void clear( void ) noexcept
	{
		SIRIntrusiveLink *pLink = m_pHead;
		while ( pLink != nullptr ) {
			SIRIntrusiveLink *pNext = pLink->pNext;
			pLink->pPrevious = nullptr;
			pLink->pNext = nullptr;
			pLink->pOwner = nullptr;
			pLink = pNext;
		}
		m_pHead = nullptr;
		m_pTail = nullptr;
		m_nSize = 0;
	}

private:
	SIRIntrusiveLink *m_pHead = nullptr;
	SIRIntrusiveLink *m_pTail = nullptr;
	uint32_t m_nSize = 0;
};

#endif // __SIR_INTRUSIVELIST_H__
