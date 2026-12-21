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

#ifndef __SIR_PAIR_H__
#define __SIR_PAIR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Utilities/SIRReferenceWrapper.h>
#include <Core/Utilities/SIRSpecialMembers.h>

template <typename A, typename B>
struct SIRPairStorage
{
	using first_type = A;
	using second_type = B;
	A first;
	B second;

	template <typename X = A,
		typename Y = B,
		typename std::enable_if<std::is_default_constructible<X>::value && std::is_default_constructible<Y>::value, int>::type = 0>
	constexpr SIRPairStorage( void ) noexcept( std::is_nothrow_default_constructible<A>::value && std::is_nothrow_default_constructible<B>::value )
		: first(),
		  second()
	{
	}

	template <typename X, typename Y, typename std::enable_if<std::is_constructible<A, X&&>::value && std::is_constructible<B, Y&&>::value, int>::type = 0>
	constexpr SIRPairStorage( X&& rFirst, Y&& rSecond ) noexcept( std::is_nothrow_constructible<A, X&&>::value && std::is_nothrow_constructible<B, Y&&>::value )
		: first( std::forward<X>( rFirst ) ),
		  second( std::forward<Y>( rSecond ) )
	{
	}

	template <typename X, typename Y>
	constexpr SIRPairStorage( const SIRPairStorage<X, Y>& rOther )
		: SIRPairStorage( rOther.first, rOther.second )
	{
	}

	template <typename X, typename Y>
	constexpr SIRPairStorage( SIRPairStorage<X, Y>&& rOther )
		: SIRPairStorage( std::forward<X>( rOther.first ), std::forward<Y>( rOther.second ) )
	{
	}

	SIRPairStorage( const SIRPairStorage& ) = default;
	SIRPairStorage( SIRPairStorage&& ) = default;

	SIRPairStorage& operator=( const SIRPairStorage& rOther ) noexcept( std::is_nothrow_copy_assignable<A>::value && std::is_nothrow_copy_assignable<B>::value )
	{
		first = rOther.first;
		second = rOther.second;
		return *this;
	}

	SIRPairStorage& operator=( SIRPairStorage&& rOther ) noexcept( std::is_nothrow_move_assignable<A>::value && std::is_nothrow_move_assignable<B>::value )
	{
		first = std::forward<A>( rOther.first );
		second = std::forward<B>( rOther.second );
		return *this;
	}

	template <typename X, typename Y>
	constexpr SIRPairStorage( const std::pair<X, Y>& rOther )
		: SIRPairStorage( rOther.first, rOther.second )
	{
	}

	template <typename X, typename Y>
	constexpr SIRPairStorage( std::pair<X, Y>&& rOther )
		: SIRPairStorage( std::forward<X>( rOther.first ), std::forward<Y>( rOther.second ) )
	{
	}

	template <typename... X, typename... Y>
	constexpr SIRPairStorage( std::piecewise_construct_t, std::tuple<X...> firstArgs, std::tuple<Y...> secondArgs )
		: SIRPairStorage( std::move( firstArgs ), std::move( secondArgs ), std::index_sequence_for<X...>{}, std::index_sequence_for<Y...>{} )
	{
	}

private:
	template <typename X, typename Y, size_t... I, size_t... J>
	constexpr SIRPairStorage( X&& rFirst, Y&& rSecond, std::index_sequence<I...>, std::index_sequence<J...> )
		: first( std::get<I>( std::forward<X>( rFirst ) )... ),
		  second( std::get<J>( std::forward<Y>( rSecond ) )... )
	{
	}

public:
	void swap( SIRPairStorage& rOther ) noexcept( std::is_nothrow_swappable<A>::value && std::is_nothrow_swappable<B>::value )
	{
		using std::swap;
		swap( first, rOther.first );
		swap( second, rOther.second );
	}

	constexpr bool operator==( const SIRPairStorage& rOther ) const
	{
		return first == rOther.first && second == rOther.second;
	}

	constexpr bool operator!=( const SIRPairStorage& rOther ) const
	{
		return !( *this == rOther );
	}

	constexpr bool operator<( const SIRPairStorage& rOther ) const
	{
		return first < rOther.first || ( !( rOther.first < first ) && second < rOther.second );
	}

	constexpr bool operator>( const SIRPairStorage& rOther ) const
	{
		return rOther < *this;
	}

	constexpr bool operator<=( const SIRPairStorage& rOther ) const
	{
		return !( rOther < *this );
	}

	constexpr bool operator>=( const SIRPairStorage& rOther ) const
	{
		return !( *this < rOther );
	}
};

template <typename A, typename B>
struct SIRPair : public SIRPairStorage<A, B>,
				 private SIRCopyAssignControl<std::is_copy_assignable<A>::value && std::is_copy_assignable<B>::value>,
				 private SIRMoveAssignControl<std::is_move_assignable<A>::value && std::is_move_assignable<B>::value>
{
	using Storage = SIRPairStorage<A, B>;
	using Storage::Storage;
	SIRPair( void ) = default;
	SIRPair( const SIRPair& ) = default;
	SIRPair( SIRPair&& ) = default;
	SIRPair& operator=( const SIRPair& ) = default;
	SIRPair& operator=( SIRPair&& ) = default;

	template <typename X,
		typename Y,
		typename std::enable_if<std::is_constructible<A, const X&>::value && std::is_constructible<B, const Y&>::value, int>::type = 0>
	constexpr SIRPair( const SIRPair<X, Y>& rOther )
		: Storage( rOther.first, rOther.second )
	{
	}

	template <typename X, typename Y, typename std::enable_if<std::is_constructible<A, X&&>::value && std::is_constructible<B, Y&&>::value, int>::type = 0>
	constexpr SIRPair( SIRPair<X, Y>&& rOther )
		: Storage( std::forward<X>( rOther.first ), std::forward<Y>( rOther.second ) )
	{
	}

	template <typename X,
		typename Y,
		typename std::enable_if<std::is_assignable<A&, const X&>::value && std::is_assignable<B&, const Y&>::value, int>::type = 0>
	SIRPair& operator=( const SIRPair<X, Y>& rOther )
	{
		this->first = rOther.first;
		this->second = rOther.second;
		return *this;
	}

	template <typename X, typename Y, typename std::enable_if<std::is_assignable<A&, X&&>::value && std::is_assignable<B&, Y&&>::value, int>::type = 0>
	SIRPair& operator=( SIRPair<X, Y>&& rOther )
	{
		this->first = std::forward<X>( rOther.first );
		this->second = std::forward<Y>( rOther.second );
		return *this;
	}
};

template <typename A, typename B>
SIRPair( A, B ) -> SIRPair<A, B>;

template <typename A, typename B>
constexpr SIRPair<SIRUnwrapDecay<A>, SIRUnwrapDecay<B>> SIRMakePair( A&& rFirst, B&& rSecond )
{
	return { std::forward<A>( rFirst ), std::forward<B>( rSecond ) };
}

template <size_t I, typename A, typename B>
constexpr typename std::tuple_element<I, SIRPair<A, B>>::type& get( SIRPair<A, B>& rPair ) noexcept
{
	static_assert( I < 2, "Pair index out of bounds" );
	if constexpr ( I == 0 ) {
		return rPair.first;
	} else {
		return rPair.second;
	}
}

template <size_t I, typename A, typename B>
constexpr const typename std::tuple_element<I, SIRPair<A, B>>::type& get( const SIRPair<A, B>& rPair ) noexcept
{
	static_assert( I < 2, "Pair index out of bounds" );
	if constexpr ( I == 0 ) {
		return rPair.first;
	} else {
		return rPair.second;
	}
}

template <size_t I, typename A, typename B>
constexpr typename std::tuple_element<I, SIRPair<A, B>>::type&& get( SIRPair<A, B>&& rPair ) noexcept
{
	using T = typename std::tuple_element<I, SIRPair<A, B>>::type;
	return std::forward<T>( get<I>( rPair ) );
}

template <size_t I, typename A, typename B>
constexpr const typename std::tuple_element<I, SIRPair<A, B>>::type&& get( const SIRPair<A, B>&& rPair ) noexcept
{
	using T = const typename std::tuple_element<I, SIRPair<A, B>>::type;
	return std::forward<T>( get<I>( rPair ) );
}

template <typename T, typename A, typename B>
constexpr T& get( SIRPair<A, B>& rPair ) noexcept
{
	static_assert( std::is_same<T, A>::value != std::is_same<T, B>::value, "Pair type must be unique" );
	if constexpr ( std::is_same<T, A>::value ) {
		return rPair.first;
	} else {
		return rPair.second;
	}
}

template <typename T, typename A, typename B>
constexpr const T& get( const SIRPair<A, B>& rPair ) noexcept
{
	static_assert( std::is_same<T, A>::value != std::is_same<T, B>::value, "Pair type must be unique" );
	if constexpr ( std::is_same<T, A>::value ) {
		return rPair.first;
	} else {
		return rPair.second;
	}
}

template <typename T, typename A, typename B>
constexpr T&& get( SIRPair<A, B>&& rPair ) noexcept
{
	return std::forward<T>( get<T>( rPair ) );
}

template <typename T, typename A, typename B>
constexpr const T&& get( const SIRPair<A, B>&& rPair ) noexcept
{
	return std::forward<const T>( get<T>( rPair ) );
}

// Required standard tuple-protocol customization; no container implementation
// is imported from the standard library.
namespace std
{
template <typename A, typename B>
struct tuple_size<SIRPair<A, B>> : integral_constant<size_t, 2>
{
};

template <typename A, typename B>
struct tuple_element<0, SIRPair<A, B>>
{
	using type = A;
};

template <typename A, typename B>
struct tuple_element<1, SIRPair<A, B>>
{
	using type = B;
};
}
#endif // __SIR_PAIR_H__
