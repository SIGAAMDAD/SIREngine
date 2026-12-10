// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_UNINITIALIZED_ALGORITHMS_H__
#define __SIR_UNINITIALIZED_ALGORITHMS_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <iterator>
#include <new>
#include <type_traits>
#include <utility>

class SIRUninitializedAlgorithms final
{
public:
	template <typename T> static void destroy_at( T *pObject ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value, "Destruction must not throw" );
		pObject->~T();
	}
	template <typename I> static void destroy( I first, I last ) noexcept
	{
		for ( ; first != last; ++first ) { destroy_at( std::addressof( *first ) ); }
	}
	template <typename I, typename N> static I destroy_n( I first, N nCount ) noexcept
	{
		for ( ; nCount > 0; --nCount, ++first ) { destroy_at( std::addressof( *first ) ); }
		return first;
	}
	template <typename I, typename O> static O uninitialized_copy( I first, I last, O output ) noexcept
	{
		using T = typename std::iterator_traits<O>::value_type;
		static_assert( std::is_nothrow_constructible<T, typename std::iterator_traits<I>::reference>::value, "Construction must not throw" );
		for ( ; first != last; ++first, ++output ) { new ( static_cast<void*>( std::addressof( *output ) ) ) T( *first ); }
		return output;
	}
	template <typename I, typename N, typename O> static O uninitialized_copy_n( I first, N nCount, O output ) noexcept
	{
		using T = typename std::iterator_traits<O>::value_type;
		static_assert( std::is_nothrow_constructible<T, typename std::iterator_traits<I>::reference>::value, "Construction must not throw" );
		for ( ; nCount > 0; --nCount, ++first, ++output ) { new ( static_cast<void*>( std::addressof( *output ) ) ) T( *first ); }
		return output;
	}
	template <typename I, typename O> static O uninitialized_move( I first, I last, O output ) noexcept
	{
		using T = typename std::iterator_traits<O>::value_type;
		static_assert( std::is_nothrow_move_constructible<T>::value, "Movement must not throw" );
		for ( ; first != last; ++first, ++output ) { new ( static_cast<void*>( std::addressof( *output ) ) ) T( std::move( *first ) ); }
		return output;
	}
	template <typename I, typename N, typename O> static std::pair<I,O> uninitialized_move_n( I first, N nCount, O output ) noexcept
	{
		using T = typename std::iterator_traits<O>::value_type;
		static_assert( std::is_nothrow_move_constructible<T>::value, "Movement must not throw" );
		for ( ; nCount > 0; --nCount, ++first, ++output ) { new ( static_cast<void*>( std::addressof( *output ) ) ) T( std::move( *first ) ); }
		return {first, output};
	}
	template <typename I, typename V> static void uninitialized_fill( I first, I last, const V& rValue ) noexcept
	{
		using T = typename std::iterator_traits<I>::value_type;
		static_assert( std::is_nothrow_constructible<T, const V&>::value, "Construction must not throw" );
		for ( ; first != last; ++first ) { new ( static_cast<void*>( std::addressof( *first ) ) ) T( rValue ); }
	}
	template <typename I, typename N, typename V> static I uninitialized_fill_n( I first, N nCount, const V& rValue ) noexcept
	{
		using T = typename std::iterator_traits<I>::value_type;
		static_assert( std::is_nothrow_constructible<T, const V&>::value, "Construction must not throw" );
		for ( ; nCount > 0; --nCount, ++first ) { new ( static_cast<void*>( std::addressof( *first ) ) ) T( rValue ); }
		return first;
	}
	template <typename I> static void uninitialized_default_construct( I first, I last ) noexcept
	{
		using T = typename std::iterator_traits<I>::value_type;
		static_assert( std::is_nothrow_default_constructible<T>::value, "Construction must not throw" );
		for ( ; first != last; ++first ) { new ( static_cast<void*>( std::addressof( *first ) ) ) T; }
	}
	template <typename I, typename N> static I uninitialized_default_construct_n( I first, N nCount ) noexcept
	{
		using T = typename std::iterator_traits<I>::value_type;
		static_assert( std::is_nothrow_default_constructible<T>::value, "Construction must not throw" );
		for ( ; nCount > 0; --nCount, ++first ) { new ( static_cast<void*>( std::addressof( *first ) ) ) T; }
		return first;
	}
	template <typename I> static void uninitialized_value_construct( I first, I last ) noexcept
	{
		using T = typename std::iterator_traits<I>::value_type;
		static_assert( std::is_nothrow_default_constructible<T>::value, "Construction must not throw" );
		for ( ; first != last; ++first ) { new ( static_cast<void*>( std::addressof( *first ) ) ) T(); }
	}
	template <typename I, typename N> static I uninitialized_value_construct_n( I first, N nCount ) noexcept
	{
		using T = typename std::iterator_traits<I>::value_type;
		static_assert( std::is_nothrow_default_constructible<T>::value, "Construction must not throw" );
		for ( ; nCount > 0; --nCount, ++first ) { new ( static_cast<void*>( std::addressof( *first ) ) ) T(); }
		return first;
	}
};
#endif
