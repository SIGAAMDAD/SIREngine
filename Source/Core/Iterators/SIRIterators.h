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

#ifndef __SIR_ITERATORS_H__
#define __SIR_ITERATORS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

template <typename I>
using SIRIteratorTraits = std::iterator_traits<I>;

template <typename I>
class SIRReverseIterator
{
public:
	using iterator_type = I;
	using iterator_category = typename SIRIteratorTraits<I>::iterator_category;
	using value_type = typename SIRIteratorTraits<I>::value_type;
	using difference_type = typename SIRIteratorTraits<I>::difference_type;
	using pointer = typename SIRIteratorTraits<I>::pointer;
	using reference = typename SIRIteratorTraits<I>::reference;
	constexpr SIRReverseIterator( void ) = default;

	explicit constexpr SIRReverseIterator( I position )
		: m_position( position )
	{
	}

	template <typename J, typename std::enable_if<std::is_convertible<J, I>::value, int>::type = 0>
	constexpr SIRReverseIterator( const SIRReverseIterator<J>& rOther )
		: m_position( rOther.base() )
	{
	}

	constexpr I base( void ) const
	{
		return m_position;
	}

	constexpr reference operator*( void ) const
	{
		I position = m_position;
		return *--position;
	}

	constexpr pointer operator->( void ) const
	{
		return std::addressof( operator*() );
	}

	constexpr SIRReverseIterator& operator++( void )
	{
		--m_position;
		return *this;
	}

	constexpr SIRReverseIterator operator++( int )
	{
		SIRReverseIterator old( *this );
		++*this;
		return old;
	}

	constexpr SIRReverseIterator& operator--( void )
	{
		++m_position;
		return *this;
	}

	constexpr SIRReverseIterator operator--( int )
	{
		SIRReverseIterator old( *this );
		--*this;
		return old;
	}

	constexpr SIRReverseIterator& operator+=( difference_type n )
	{
		if ( n != 0 ) {
			m_position -= n;
		}
		return *this;
	}

	constexpr SIRReverseIterator& operator-=( difference_type n )
	{
		if ( n != 0 ) {
			m_position += n;
		}
		return *this;
	}

	constexpr SIRReverseIterator operator+( difference_type n ) const
	{
		SIRReverseIterator result( *this );
		return result += n;
	}

	constexpr SIRReverseIterator operator-( difference_type n ) const
	{
		SIRReverseIterator result( *this );
		return result -= n;
	}

	constexpr reference operator[]( difference_type n ) const
	{
		return *( *this + n );
	}

	friend constexpr SIRReverseIterator operator+( difference_type n, SIRReverseIterator position )
	{
		return position + n;
	}

	template <typename J>
	constexpr difference_type operator-( const SIRReverseIterator<J>& rOther ) const
	{
		return m_position == rOther.base() ? 0 : rOther.base() - m_position;
	}

	template <typename J>
	constexpr bool operator==( const SIRReverseIterator<J>& rOther ) const
	{
		return m_position == rOther.base();
	}

	template <typename J>
	constexpr bool operator!=( const SIRReverseIterator<J>& rOther ) const
	{
		return !( *this == rOther );
	}

	template <typename J>
	constexpr bool operator<( const SIRReverseIterator<J>& rOther ) const
	{
		return rOther.base() < m_position;
	}

	template <typename J>
	constexpr bool operator>( const SIRReverseIterator<J>& rOther ) const
	{
		return rOther < *this;
	}

	template <typename J>
	constexpr bool operator<=( const SIRReverseIterator<J>& rOther ) const
	{
		return !( rOther < *this );
	}

	template <typename J>
	constexpr bool operator>=( const SIRReverseIterator<J>& rOther ) const
	{
		return !( *this < rOther );
	}

private:
	I m_position{};
};

template <typename I>
class SIRMoveIterator
{
public:
	using iterator_type = I;
	using iterator_category = typename SIRIteratorTraits<I>::iterator_category;
	using value_type = typename SIRIteratorTraits<I>::value_type;
	using difference_type = typename SIRIteratorTraits<I>::difference_type;
	using pointer = I;
	using BaseReference = typename SIRIteratorTraits<I>::reference;
	using reference =
		typename std::conditional<std::is_reference<BaseReference>::value, typename std::remove_reference<BaseReference>::type&&, BaseReference>::type;
	constexpr SIRMoveIterator( void ) = default;

	explicit constexpr SIRMoveIterator( I position )
		: m_position( position )
	{
	}

	template <typename J, typename std::enable_if<std::is_convertible<J, I>::value, int>::type = 0>
	constexpr SIRMoveIterator( const SIRMoveIterator<J>& rOther )
		: m_position( rOther.base() )
	{
	}

	constexpr I base( void ) const
	{
		return m_position;
	}

	constexpr reference operator*( void ) const
	{
		return static_cast<reference>( *m_position );
	}

	constexpr pointer operator->( void ) const
	{
		return m_position;
	}

	constexpr SIRMoveIterator& operator++( void )
	{
		++m_position;
		return *this;
	}

	constexpr SIRMoveIterator operator++( int )
	{
		SIRMoveIterator old( *this );
		++*this;
		return old;
	}

	constexpr SIRMoveIterator& operator--( void )
	{
		--m_position;
		return *this;
	}

	constexpr SIRMoveIterator operator--( int )
	{
		SIRMoveIterator old( *this );
		--*this;
		return old;
	}

	constexpr SIRMoveIterator& operator+=( difference_type n )
	{
		if ( n != 0 ) {
			m_position += n;
		}
		return *this;
	}

	constexpr SIRMoveIterator& operator-=( difference_type n )
	{
		if ( n != 0 ) {
			m_position -= n;
		}
		return *this;
	}

	constexpr SIRMoveIterator operator+( difference_type n ) const
	{
		SIRMoveIterator result( *this );
		return result += n;
	}

	constexpr SIRMoveIterator operator-( difference_type n ) const
	{
		SIRMoveIterator result( *this );
		return result -= n;
	}

	constexpr reference operator[]( difference_type n ) const
	{
		return *( *this + n );
	}

	friend constexpr SIRMoveIterator operator+( difference_type n, SIRMoveIterator position )
	{
		return position + n;
	}

	template <typename J>
	constexpr difference_type operator-( const SIRMoveIterator<J>& rOther ) const
	{
		return m_position == rOther.base() ? 0 : m_position - rOther.base();
	}

	template <typename J>
	constexpr bool operator==( const SIRMoveIterator<J>& rOther ) const
	{
		return m_position == rOther.base();
	}

	template <typename J>
	constexpr bool operator!=( const SIRMoveIterator<J>& rOther ) const
	{
		return !( *this == rOther );
	}

	template <typename J>
	constexpr bool operator<( const SIRMoveIterator<J>& rOther ) const
	{
		return m_position < rOther.base();
	}

	template <typename J>
	constexpr bool operator>( const SIRMoveIterator<J>& rOther ) const
	{
		return rOther < *this;
	}

	template <typename J>
	constexpr bool operator<=( const SIRMoveIterator<J>& rOther ) const
	{
		return !( rOther < *this );
	}

	template <typename J>
	constexpr bool operator>=( const SIRMoveIterator<J>& rOther ) const
	{
		return !( *this < rOther );
	}

private:
	I m_position{};
};

template <typename C, typename = void>
struct SIRSameAllocator
{
	static bool check( const C&, const C& ) noexcept
	{
		return true;
	}
};

template <typename C>
struct SIRSameAllocator<C, std::void_t<decltype( std::declval<const C&>().get_allocator() )>>
{
	static bool check( const C& rLeft, const C& rRight ) noexcept
	{
		return rLeft.get_allocator() == rRight.get_allocator();
	}
};

template <typename C, typename = void>
struct SIRInsertCapacity
{
	static bool available( const C& ) noexcept
	{
		return true;
	}
};

template <typename C>
struct SIRInsertCapacity<C, std::void_t<decltype( std::declval<const C&>().max_size() ), decltype( std::declval<const C&>().size() )>>
{
	static bool available( const C& rContainer ) noexcept
	{
		return rContainer.size() < rContainer.max_size();
	}
};

// All copies share a caller-owned sticky status, including copies made by std algorithms.
template <typename C, bool bFront = false>
class SIRAppendIterator
{
public:
	using iterator_category = std::output_iterator_tag;
	using value_type = void;
	using difference_type = void;
	using pointer = void;
	using reference = void;

	SIRAppendIterator( C& rContainer, bool& rSuccess ) noexcept
		: m_pContainer( &rContainer ),
		  m_pSuccess( &rSuccess )
	{
	}

	SIRAppendIterator& operator*( void ) noexcept
	{
		return *this;
	}

	SIRAppendIterator& operator++( void ) noexcept
	{
		return *this;
	}

	SIRAppendIterator operator++( int ) noexcept
	{
		return *this;
	}

	template <typename T>
	SIRAppendIterator& operator=( T&& rValue )
	{
		if ( *m_pSuccess && !SIRInsertCapacity<C>::available( *m_pContainer ) ) {
			*m_pSuccess = false;
		}
		if ( *m_pSuccess ) {
			if constexpr ( bFront ) {
				*m_pSuccess = m_pContainer->push_front( std::forward<T>( rValue ) );
			} else {
				*m_pSuccess = m_pContainer->push_back( std::forward<T>( rValue ) );
			}
		}
		return *this;
	}

	bool succeeded( void ) const noexcept
	{
		return *m_pSuccess;
	}

private:
	C *m_pContainer;
	bool *m_pSuccess;
};

template <typename C>
using SIRBackInsertIterator = SIRAppendIterator<C, false>;
template <typename C>
using SIRFrontInsertIterator = SIRAppendIterator<C, true>;

// This adaptor is for containers exposing the SIR try_insert(position,value,result) contract.
template <typename C>
class SIRInsertIterator
{
public:
	using iterator_category = std::output_iterator_tag;
	using value_type = void;
	using difference_type = void;
	using pointer = void;
	using reference = void;
	using Position = typename C::iterator;

	SIRInsertIterator( C& rContainer, Position position, bool& rSuccess ) noexcept
		: m_pContainer( &rContainer ),
		  m_position( position ),
		  m_pSuccess( &rSuccess )
	{
	}

	SIRInsertIterator& operator*( void ) noexcept
	{
		return *this;
	}

	SIRInsertIterator& operator++( void ) noexcept
	{
		return *this;
	}

	SIRInsertIterator& operator++( int ) noexcept
	{
		return *this;
	}

	template <typename T>
	SIRInsertIterator& operator=( T&& rValue )
	{
		if ( *m_pSuccess && !SIRInsertCapacity<C>::available( *m_pContainer ) ) {
			*m_pSuccess = false;
		}
		if ( *m_pSuccess ) {
			*m_pSuccess = m_pContainer->try_insert( m_position, std::forward<T>( rValue ), &m_position );
			if ( *m_pSuccess ) {
				++m_position;
			}
		}
		return *this;
	}

	bool succeeded( void ) const noexcept
	{
		return *m_pSuccess;
	}

private:
	C *m_pContainer;
	Position m_position;
	bool *m_pSuccess;
};

template <typename I>
constexpr SIRReverseIterator<I> SIRMakeReverseIterator( I position )
{
	return SIRReverseIterator<I>( position );
}

template <typename I>
constexpr SIRMoveIterator<I> SIRMakeMoveIterator( I position )
{
	return SIRMoveIterator<I>( position );
}

template <typename C>
SIRBackInsertIterator<C> SIRBackInserter( C& rContainer, bool& rSuccess )
{
	return SIRBackInsertIterator<C>( rContainer, rSuccess );
}

template <typename C>
SIRFrontInsertIterator<C> SIRFrontInserter( C& rContainer, bool& rSuccess )
{
	return SIRFrontInsertIterator<C>( rContainer, rSuccess );
}

template <typename C>
SIRInsertIterator<C> SIRInserter( C& rContainer, typename C::iterator position, bool& rSuccess )
{
	return SIRInsertIterator<C>( rContainer, position, rSuccess );
}

template <typename O, typename = void>
struct SIROutputStatus
{
	static constexpr bool succeeded( const O& ) noexcept
	{
		return true;
	}
};

template <typename O>
struct SIROutputStatus<O, std::void_t<decltype( std::declval<const O&>().succeeded() )>>
{
	static bool succeeded( const O& rOutput ) noexcept
	{
		return rOutput.succeeded();
	}
};

class SIRIteratorOps final
{
public:
	template <typename I>
	static constexpr typename SIRIteratorTraits<I>::difference_type distance( I first, I last )
	{
		using Difference = typename SIRIteratorTraits<I>::difference_type;
		using Category = typename SIRIteratorTraits<I>::iterator_category;
		if constexpr ( std::is_base_of<std::random_access_iterator_tag, Category>::value ) {
			return first == last ? 0 : last - first;
		} else {
			Difference nCount = 0;
			for ( ; first != last; ++first ) {
				++nCount;
			}
			return nCount;
		}
	}

	template <typename I, typename N>
	static constexpr void advance( I& rIterator, N nCount )
	{
		using Category = typename SIRIteratorTraits<I>::iterator_category;
		if constexpr ( std::is_base_of<std::random_access_iterator_tag, Category>::value ) {
			if ( nCount != 0 ) {
				rIterator += nCount;
			}
		} else {
			if constexpr ( std::is_base_of<std::bidirectional_iterator_tag, Category>::value ) {
				while ( nCount < 0 ) {
					--rIterator;
					++nCount;
				}
			}
			while ( nCount > 0 ) {
				++rIterator;
				--nCount;
			}
		}
	}

	template <typename I>
	static constexpr I next( I iterator, typename SIRIteratorTraits<I>::difference_type nCount = 1 )
	{
		advance( iterator, nCount );
		return iterator;
	}

	template <typename I>
	static constexpr I prev( I iterator, typename SIRIteratorTraits<I>::difference_type nCount = 1 )
	{
		advance( iterator, -nCount );
		return iterator;
	}

	template <typename C>
	static constexpr auto begin( C& rContainer ) noexcept( noexcept( std::begin( rContainer ) ) ) -> decltype( std::begin( rContainer ) )
	{
		return std::begin( rContainer );
	}

	template <typename C>
	static constexpr auto end( C& rContainer ) noexcept( noexcept( std::end( rContainer ) ) ) -> decltype( std::end( rContainer ) )
	{
		return std::end( rContainer );
	}

	template <typename C>
	static constexpr auto cbegin( const C& rContainer ) noexcept( noexcept( std::cbegin( rContainer ) ) ) -> decltype( std::cbegin( rContainer ) )
	{
		return std::cbegin( rContainer );
	}

	template <typename C>
	static constexpr auto cend( const C& rContainer ) noexcept( noexcept( std::cend( rContainer ) ) ) -> decltype( std::cend( rContainer ) )
	{
		return std::cend( rContainer );
	}

	template <typename C>
	static constexpr auto rbegin( C& rContainer ) noexcept( noexcept( std::rbegin( rContainer ) ) ) -> decltype( std::rbegin( rContainer ) )
	{
		return std::rbegin( rContainer );
	}

	template <typename C>
	static constexpr auto rend( C& rContainer ) noexcept( noexcept( std::rend( rContainer ) ) ) -> decltype( std::rend( rContainer ) )
	{
		return std::rend( rContainer );
	}

	template <typename C>
	static constexpr auto crbegin( const C& rContainer ) noexcept( noexcept( std::crbegin( rContainer ) ) ) -> decltype( std::crbegin( rContainer ) )
	{
		return std::crbegin( rContainer );
	}

	template <typename C>
	static constexpr auto crend( const C& rContainer ) noexcept( noexcept( std::crend( rContainer ) ) ) -> decltype( std::crend( rContainer ) )
	{
		return std::crend( rContainer );
	}

	template <typename C>
	static constexpr auto size( const C& rContainer ) noexcept( noexcept( std::size( rContainer ) ) ) -> decltype( std::size( rContainer ) )
	{
		return std::size( rContainer );
	}

	template <typename C>
	static constexpr auto empty( const C& rContainer ) noexcept( noexcept( std::empty( rContainer ) ) ) -> decltype( std::empty( rContainer ) )
	{
		return std::empty( rContainer );
	}

	template <typename C>
	static constexpr auto data( C& rContainer ) noexcept( noexcept( std::data( rContainer ) ) ) -> decltype( std::data( rContainer ) )
	{
		return std::data( rContainer );
	}
};
#endif // __SIR_ITERATORS_H__
