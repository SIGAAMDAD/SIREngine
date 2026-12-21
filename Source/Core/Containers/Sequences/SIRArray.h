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

#ifndef __SIR_ARRAY_H__
#define __SIR_ARRAY_H__

#include <Core/SIRPCH.h>


// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdlib>

#include <Core/Algorithms/SIRAlgorithms.h>

#include <iterator>
#include <Core/Base/SIRIndexViewOps.h>
#include <type_traits>
#include <utility>


#include <Core/Base/SIRAssertCore.h>

#include <assert.h>
#include <stddef.h>

template <typename T, auto nExtent, size_t N = SIRTemplateExtent<nExtent>::template as<size_t>()>
class SIRArray
{
	static_assert( N == SIRTemplateExtent<nExtent>::template as<size_t>(), "Array capacity is determined by its extent argument" );

public:
	using reverse_iterator = std::reverse_iterator<T *>;
	using const_reverse_iterator = std::reverse_iterator<const T *>;
	using size_type = size_t;
	using value_type = T;
	using difference_type = ptrdiff_t;
	using const_reference = const T&;
	using const_pointer = const T *;
	using const_iterator = const T *;
	using reference = T&;
	using pointer = T *;
	using iterator = pointer;

	constexpr SIRArray( void ) = default;
	constexpr SIRArray( const SIRArray& rOther ) = default;
	constexpr SIRArray( SIRArray&& rOther ) = default;
	constexpr SIRArray& operator=( const SIRArray& rOther ) = default;
	constexpr SIRArray& operator=( SIRArray&& rOther ) = default;
	~SIRArray( void ) = default;

	constexpr reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( end() );
	}

	constexpr reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( end() );
	}

	constexpr const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	constexpr const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	constexpr const T *cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const T *cend( void ) const noexcept
	{
		return end();
	}

	constexpr T& front( void )
	{
		SIR_ASSERT( ( !empty() ) && "SIRArray::front: !empty()" );
		return *data();
	}

	constexpr T& back( void )
	{
		SIR_ASSERT( ( !empty() ) && "SIRArray::back: !empty()" );
		return data()[size() - 1];
	}

	constexpr const T& front( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRArray::front: !empty()" );
		return *data();
	}

	constexpr const T& back( void ) const
	{
		SIR_ASSERT( ( !empty() ) && "SIRArray::back: !empty()" );
		return data()[size() - 1];
	}


	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}


	constexpr bool try_front( T *& rpValue ) noexcept
	{
		return try_at( 0, rpValue );
	}

	constexpr bool try_back( T *& rpValue ) noexcept
	{
		return try_at( empty() ? size() : size() - 1, rpValue );
	}

	constexpr bool try_front( const T *& rpValue ) const noexcept
	{
		return try_at( 0, rpValue );
	}

	constexpr bool try_back( const T *& rpValue ) const noexcept
	{
		return try_at( empty() ? size() : size() - 1, rpValue );
	}

	constexpr size_t size( void ) const noexcept
	{
		return N;
	}

	constexpr size_t inline_bytes( void ) const noexcept
	{
		return N * sizeof( T );
	}

	constexpr size_t capacity( void ) const noexcept
	{
		return N;
	}

	constexpr size_t max_size( void ) const noexcept
	{
		return N;
	}

	void swap( SIRArray& rOther ) noexcept( std::is_nothrow_swappable<T>::value )
	{
		SIRAlgorithms::swap( m_szData, rOther.m_szData, N );
	}

	void fill( const T& value ) noexcept( std::is_nothrow_copy_assignable<T>::value )
	{
		SIRAlgorithms::fill( m_szData, N, value );
	}

	constexpr T *data( void ) noexcept
	{
		return m_szData;
	}

	constexpr const T *data( void ) const noexcept
	{
		return m_szData;
	}

	constexpr bool try_at( size_t iIndex, T *& rpValue ) noexcept
	{
		rpValue = iIndex < N ? m_szData + iIndex : nullptr;
		return rpValue != nullptr;
	}

	constexpr bool try_at( size_t iIndex, const T *& rpValue ) const noexcept
	{
		rpValue = iIndex < N ? m_szData + iIndex : nullptr;
		return rpValue != nullptr;
	}

	constexpr T& operator[]( size_t iIndex )
	{
		SIR_ASSERT( ( iIndex < N ) && "SIRArray::operator[]: iIndex < N" );
		return m_szData[iIndex];
	}

	constexpr T& at( size_t iIndex )
	{
		if ( !( iIndex < N ) ) {
			SIR_ASSERT( iIndex < N && "SIRArray::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	constexpr const T& operator[]( size_t iIndex ) const
	{
		SIR_ASSERT( ( iIndex < N ) && "SIRArray::operator[]: iIndex < N" );
		return m_szData[iIndex];
	}

	constexpr const T& at( size_t iIndex ) const
	{
		if ( !( iIndex < N ) ) {
			SIR_ASSERT( iIndex < N && "SIRArray::at: index out of range" );
			std::abort();
		}
		return ( *this )[iIndex];
	}

	constexpr T *begin( void ) noexcept
	{
		return m_szData;
	}

	constexpr T *end( void ) noexcept
	{
		return m_szData + N;
	}

	constexpr const T *begin( void ) const noexcept
	{
		return m_szData;
	}

	constexpr const T *end( void ) const noexcept
	{
		return m_szData + N;
	}

private:
	static_assert( N > 0, "Fixed array requires positive extent" );

	T m_szData[N] = {};
};

// Zero-sized arrays have no live elements or hidden dummy object.
template <typename T, auto nExtent>
class SIRArray<T, nExtent, 0>
{
	static_assert( SIRTemplateExtent<nExtent>::template as<size_t>() == 0, "Zero-size specialization requires zero extent" );

public:
	using reverse_iterator = std::reverse_iterator<T *>;
	using const_reverse_iterator = std::reverse_iterator<const T *>;
	using size_type = size_t;
	using value_type = T;
	using difference_type = ptrdiff_t;
	using const_reference = const T&;
	using const_pointer = const T *;
	using const_iterator = const T *;
	using reference = T&;
	using pointer = T *;
	using iterator = pointer;

	constexpr SIRArray( void ) = default;
	constexpr SIRArray( const SIRArray& rOther ) = default;
	constexpr SIRArray( SIRArray&& rOther ) = default;
	constexpr SIRArray& operator=( const SIRArray& rOther ) = default;
	constexpr SIRArray& operator=( SIRArray&& rOther ) = default;
	~SIRArray( void ) = default;

	constexpr reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( end() );
	}

	constexpr reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( end() );
	}

	constexpr const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( begin() );
	}

	constexpr const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	constexpr const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	constexpr const T *cbegin( void ) const noexcept
	{
		return begin();
	}

	constexpr const T *cend( void ) const noexcept
	{
		return end();
	}


	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}


	constexpr size_t capacity( void ) const noexcept
	{
		return 0;
	}

	constexpr size_t max_size( void ) const noexcept
	{
		return 0;
	}

	constexpr void swap( SIRArray& ) noexcept
	{
	}

	constexpr void fill( const T& ) noexcept
	{
	}

	constexpr size_t size( void ) const noexcept
	{
		return 0;
	}

	constexpr size_t inline_bytes( void ) const noexcept
	{
		return 0;
	}

	constexpr T *data( void ) noexcept
	{
		return nullptr;
	}

	constexpr const T *data( void ) const noexcept
	{
		return nullptr;
	}

	T& at( size_t )
	{
		SIR_ASSERT( false && "SIRArray::at: zero extent" );
		std::abort();
	}

	const T& at( size_t ) const
	{
		SIR_ASSERT( false && "SIRArray::at: zero extent" );
		std::abort();
	}

	constexpr bool try_at( size_t, T *& rpValue ) noexcept
	{
		rpValue = nullptr;
		return rpValue != nullptr;
	}

	constexpr bool try_at( size_t, const T *& rpValue ) const noexcept
	{
		rpValue = nullptr;
		return rpValue != nullptr;
	}

	constexpr T *begin( void ) noexcept
	{
		return nullptr;
	}

	constexpr const T *begin( void ) const noexcept
	{
		return nullptr;
	}

	constexpr T *end( void ) noexcept
	{
		return nullptr;
	}

	constexpr const T *end( void ) const noexcept
	{
		return nullptr;
	}
};

#endif // __SIR_ARRAY_H__
