// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_ARRAY_H__
#define __SIR_ARRAY_H__

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Detail/SIRSequenceAccess.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <iterator>
#include <type_traits>
#include <utility>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <assert.h>
#include <stddef.h>

template <typename T, auto nExtent, size_t N = SIRTemplateExtent<nExtent>::template as<size_t>()>
class SIRArray : public SIRSequenceEnds<SIRArray<T, nExtent, N>, T>
{
	static_assert( N == SIRTemplateExtent<nExtent>::template as<size_t>(), "Array capacity is determined by its extent argument" );

public:
	using size_type = size_t;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;
	using difference_type = ptrdiff_t;
	using const_reference = const T&;
	using const_pointer = const T *;
	using const_iterator = const T *;
	using reference = T&;
	using pointer = T *;
	using iterator = pointer;

	T *try_front( void ) noexcept
	{
		return try_at( 0 );
	}

	T *try_back( void ) noexcept
	{
		return empty() ? nullptr : try_at( size() - 1 );
	}

	const T *try_front( void ) const noexcept
	{
		return try_at( 0 );
	}

	const T *try_back( void ) const noexcept
	{
		return empty() ? nullptr : try_at( size() - 1 );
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

	constexpr T *try_at( size_t iIndex ) noexcept
	{
		return iIndex < N ? m_szData + iIndex : nullptr;
	}

	constexpr const T *try_at( size_t iIndex ) const noexcept
	{
		return iIndex < N ? m_szData + iIndex : nullptr;
	}

	constexpr T& operator[]( size_t iIndex ) noexcept
	{
		SIR_ASSERT( iIndex < N );
		return m_szData[iIndex];
	}

	constexpr const T& operator[]( size_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < N );
		return m_szData[iIndex];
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
class SIRArray<T, nExtent, 0> : public SIRSequenceAccess<SIRArray<T, nExtent, 0>, T>
{
	static_assert( SIRTemplateExtent<nExtent>::template as<size_t>() == 0, "Zero-size specialization requires zero extent" );

public:
	using size_type = size_t;

	constexpr bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;
	using difference_type = ptrdiff_t;
	using const_reference = const T&;
	using const_pointer = const T *;
	using const_iterator = const T *;
	using reference = T&;
	using pointer = T *;
	using iterator = pointer;

	constexpr size_t capacity( void ) const noexcept
	{
		return 0;
	}

	constexpr size_t max_size( void ) const noexcept
	{
		return 0;
	}

	void swap( SIRArray& ) noexcept
	{
	}

	void fill( const T& ) noexcept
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

	T *data( void ) noexcept
	{
		return nullptr;
	}

	const T *data( void ) const noexcept
	{
		return nullptr;
	}

	T *try_at( size_t ) noexcept
	{
		return nullptr;
	}

	const T *try_at( size_t ) const noexcept
	{
		return nullptr;
	}

	T *begin( void ) noexcept
	{
		return nullptr;
	}

	const T *begin( void ) const noexcept
	{
		return nullptr;
	}

	T *end( void ) noexcept
	{
		return nullptr;
	}

	const T *end( void ) const noexcept
	{
		return nullptr;
	}
};

#endif // __SIR_ARRAY_H__
