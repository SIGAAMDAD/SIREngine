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

#ifndef __SIR_TUPLE_H__
#define __SIR_TUPLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Utilities/SIRReferenceWrapper.h>
#include <Core/Utilities/SIRSpecialMembers.h>

template <size_t I, typename... Types>
struct SIRTypeAt;

template <size_t I, typename T, typename... Rest>
struct SIRTypeAt<I, T, Rest...> : SIRTypeAt<I - 1, Rest...>
{
};

template <typename T, typename... Rest>
struct SIRTypeAt<0, T, Rest...>
{
	using type = T;
};

template <typename T, typename... Types>
struct SIRTypeCount : std::integral_constant<size_t, ( size_t( 0 ) + ... + size_t( std::is_same<T, Types>::value ) )>
{
};

template <typename T, typename... Types>
struct SIRTypeIndex;

template <typename T, typename... Rest>
struct SIRTypeIndex<T, T, Rest...> : std::integral_constant<size_t, 0>
{
};

template <typename T, typename U, typename... Rest>
struct SIRTypeIndex<T, U, Rest...> : std::integral_constant<size_t, 1 + SIRTypeIndex<T, Rest...>::value>
{
};

template <size_t I, typename T, bool bEmpty = std::is_empty<T>::value && !std::is_final<T>::value && !std::is_const<T>::value>
struct SIRTupleLeaf
{
	T value;

	template <typename U = T, typename std::enable_if<std::is_default_constructible<U>::value, int>::type = 0>
	constexpr SIRTupleLeaf( void )
		: value()
	{
	}

	template <typename U>
	constexpr explicit SIRTupleLeaf( U&& rValue )
		: value( std::forward<U>( rValue ) )
	{
	}

	constexpr T& element( void ) noexcept
	{
		return value;
	}

	constexpr const T& element( void ) const noexcept
	{
		return value;
	}
};

template <size_t I, typename T>
struct SIRTupleLeaf<I, T, true> : private T
{
	template <typename U = T, typename std::enable_if<std::is_default_constructible<U>::value, int>::type = 0>
	constexpr SIRTupleLeaf( void )
		: T()
	{
	}

	template <typename U>
	constexpr explicit SIRTupleLeaf( U&& rValue )
		: T( std::forward<U>( rValue ) )
	{
	}

	constexpr T& element( void ) noexcept
	{
		return *this;
	}

	constexpr const T& element( void ) const noexcept
	{
		return *this;
	}
};

template <typename Index, typename... Types>
struct SIRTupleStorage;

template <size_t... I, typename... Types>
struct SIRTupleStorage<std::index_sequence<I...>, Types...> : SIRTupleLeaf<I, Types>...
{
	constexpr SIRTupleStorage( void ) = default;

	template <typename... U, typename std::enable_if<sizeof...( U ) == sizeof...( Types ) && sizeof...( U ) != 0, int>::type = 0>
	constexpr explicit SIRTupleStorage( U&&...args )
		: SIRTupleLeaf<I, Types>( std::forward<U>( args ) )...
	{
	}
};

template <typename... Types>
class SIRTuple : public SIRTupleStorage<std::index_sequence_for<Types...>, Types...>
{
	using Storage = SIRTupleStorage<std::index_sequence_for<Types...>, Types...>;

public:
	using Storage::Storage;
	constexpr SIRTuple( void ) = default;

	template <size_t I>
	constexpr typename SIRTypeAt<I, Types...>::type& element( void ) noexcept
	{
		using T = typename SIRTypeAt<I, Types...>::type;
		return static_cast<SIRTupleLeaf<I, T>&>( *this ).element();
	}

	template <size_t I>
	constexpr const typename SIRTypeAt<I, Types...>::type& element( void ) const noexcept
	{
		using T = typename SIRTypeAt<I, Types...>::type;
		return static_cast<const SIRTupleLeaf<I, T>&>( *this ).element();
	}

	SIRTuple& operator=( const SIRTuple& rOther )
	{
		assign( rOther, std::index_sequence_for<Types...>{} );
		return *this;
	}

	SIRTuple& operator=( SIRTuple&& rOther )
	{
		move_assign( rOther, std::index_sequence_for<Types...>{} );
		return *this;
	}

	SIRTuple( const SIRTuple& ) = default;
	SIRTuple( SIRTuple&& ) = default;

	constexpr bool operator==( const SIRTuple& rOther ) const
	{
		return equals( rOther, std::index_sequence_for<Types...>{} );
	}

	constexpr bool operator!=( const SIRTuple& rOther ) const
	{
		return !( *this == rOther );
	}

	constexpr bool operator<( const SIRTuple& rOther ) const
	{
		return less<0>( rOther );
	}

	constexpr bool operator>( const SIRTuple& rOther ) const
	{
		return rOther < *this;
	}

	constexpr bool operator<=( const SIRTuple& rOther ) const
	{
		return !( rOther < *this );
	}

	constexpr bool operator>=( const SIRTuple& rOther ) const
	{
		return !( *this < rOther );
	}

	void swap( SIRTuple& rOther )
	{
		swap_elements( rOther, std::index_sequence_for<Types...>{} );
	}

private:
	template <size_t... I>
	void assign( const SIRTuple& rOther, std::index_sequence<I...> )
	{
		( ( element<I>() = rOther.template element<I>() ), ... );
	}

	template <size_t... I>
	void move_assign( SIRTuple& rOther, std::index_sequence<I...> )
	{
		( ( element<I>() = std::forward<typename SIRTypeAt<I, Types...>::type>( rOther.template element<I>() ) ), ... );
	}

	template <size_t... I>
	constexpr bool equals( const SIRTuple& rOther, std::index_sequence<I...> ) const
	{
		return ( true && ... && ( element<I>() == rOther.template element<I>() ) );
	}

	template <size_t I>
	constexpr bool less( const SIRTuple& rOther ) const
	{
		if constexpr ( I == sizeof...( Types ) ) {
			return false;
		} else {
			if ( element<I>() < rOther.template element<I>() ) {
				return true;
			}
			if ( rOther.template element<I>() < element<I>() ) {
				return false;
			}
			return less<I + 1>( rOther );
		}
	}

	template <size_t... I>
	void swap_elements( SIRTuple& rOther, std::index_sequence<I...> )
	{
		using std::swap;
		( swap( element<I>(), rOther.template element<I>() ), ... );
	}
};

template <typename... T>
SIRTuple( T... ) -> SIRTuple<T...>;

template <size_t I, typename... T>
constexpr typename SIRTypeAt<I, T...>::type& get( SIRTuple<T...>& rTuple ) noexcept
{
	return rTuple.template element<I>();
}

template <size_t I, typename... T>
constexpr const typename SIRTypeAt<I, T...>::type& get( const SIRTuple<T...>& rTuple ) noexcept
{
	return rTuple.template element<I>();
}

template <size_t I, typename... T>
constexpr typename SIRTypeAt<I, T...>::type&& get( SIRTuple<T...>&& rTuple ) noexcept
{
	return std::forward<typename SIRTypeAt<I, T...>::type>( rTuple.template element<I>() );
}

template <size_t I, typename... T>
constexpr const typename SIRTypeAt<I, T...>::type&& get( const SIRTuple<T...>&& rTuple ) noexcept
{
	return std::forward<const typename SIRTypeAt<I, T...>::type>( rTuple.template element<I>() );
}

template <typename U, typename... T>
constexpr U& get( SIRTuple<T...>& rTuple ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Tuple type must be unique" );
	return get<SIRTypeIndex<U, T...>::value>( rTuple );
}

template <typename U, typename... T>
constexpr const U& get( const SIRTuple<T...>& rTuple ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Tuple type must be unique" );
	return get<SIRTypeIndex<U, T...>::value>( rTuple );
}

template <typename U, typename... T>
constexpr U&& get( SIRTuple<T...>&& rTuple ) noexcept
{
	return std::forward<U>( get<U>( rTuple ) );
}

template <typename U, typename... T>
constexpr const U&& get( const SIRTuple<T...>&& rTuple ) noexcept
{
	return std::forward<const U>( get<U>( rTuple ) );
}

template <typename... T>
constexpr SIRTuple<SIRUnwrapDecay<T>...> SIRMakeTuple( T&&...args )
{
	return SIRTuple<SIRUnwrapDecay<T>...>( std::forward<T>( args )... );
}

template <typename... T>
constexpr SIRTuple<T&...> SIRTie( T&...args ) noexcept
{
	return SIRTuple<T&...>( args... );
}

template <typename... T>
constexpr SIRTuple<T&&...> SIRForwardAsTuple( T&&...args ) noexcept
{
	return SIRTuple<T&&...>( std::forward<T>( args )... );
}

namespace std
{
template <typename... T>
struct tuple_size<SIRTuple<T...>> : integral_constant<size_t, sizeof...( T )>
{
};

template <size_t I, typename... T>
struct tuple_element<I, SIRTuple<T...>> : SIRTypeAt<I, T...>
{
};
}

template <typename F, typename Tuple, size_t... I>
constexpr decltype( std::invoke( std::declval<F>(), get<I>( std::declval<Tuple>() )... ) ) SIRApplyImpl( F&& rFunction,
	Tuple&& rTuple,
	std::index_sequence<I...> )
{
	using std::get;
	return std::invoke( std::forward<F>( rFunction ), get<I>( std::forward<Tuple>( rTuple ) )... );
}

template <typename F, typename Tuple>
constexpr auto SIRApply( F&& rFunction, Tuple&& rTuple ) -> decltype( SIRApplyImpl( std::forward<F>( rFunction ),
	std::forward<Tuple>( rTuple ),
	std::make_index_sequence<std::tuple_size<typename std::remove_reference<Tuple>::type>::value>{} ) )
{
	return SIRApplyImpl( std::forward<F>( rFunction ),
		std::forward<Tuple>( rTuple ),
		std::make_index_sequence<std::tuple_size<typename std::remove_reference<Tuple>::type>::value>{} );
}

template <typename T, typename Tuple, size_t... I>
constexpr T SIRMakeFromTupleImpl( Tuple&& rTuple, std::index_sequence<I...> )
{
	using std::get;
	return T( get<I>( std::forward<Tuple>( rTuple ) )... );
}

template <typename T, typename Tuple>
constexpr T SIRMakeFromTuple( Tuple&& rTuple )
{
	return SIRMakeFromTupleImpl<T>(
		std::forward<Tuple>( rTuple ), std::make_index_sequence<std::tuple_size<typename std::remove_reference<Tuple>::type>::value>{} );
}

template <typename A, typename B, size_t... I, size_t... J>
constexpr SIRTuple<typename std::tuple_element<I, typename std::decay<A>::type>::type..., typename std::tuple_element<J, typename std::decay<B>::type>::type...>
SIRTupleCatImpl( A&& rFirst, B&& rSecond, std::index_sequence<I...>, std::index_sequence<J...> )
{
	using Result =
		SIRTuple<typename std::tuple_element<I, typename std::decay<A>::type>::type..., typename std::tuple_element<J, typename std::decay<B>::type>::type...>;
	using std::get;
	return Result( get<I>( std::forward<A>( rFirst ) )..., get<J>( std::forward<B>( rSecond ) )... );
}

constexpr SIRTuple<> SIRTupleCat( void )
{
	return {};
}

template <typename A>
constexpr decltype( SIRTupleCatImpl( std::declval<A>(),
	SIRTuple<>{},
	std::make_index_sequence<std::tuple_size<typename std::decay<A>::type>::value>{},
	std::index_sequence<>{} ) )
SIRTupleCat( A&& rFirst )
{
	return SIRTupleCatImpl(
		std::forward<A>( rFirst ), SIRTuple<>{}, std::make_index_sequence<std::tuple_size<typename std::decay<A>::type>::value>{}, std::index_sequence<>{} );
}

template <typename A, typename B>
constexpr decltype( SIRTupleCatImpl( std::declval<A>(),
	std::declval<B>(),
	std::make_index_sequence<std::tuple_size<typename std::decay<A>::type>::value>{},
	std::make_index_sequence<std::tuple_size<typename std::decay<B>::type>::value>{} ) )
SIRTupleCat( A&& rFirst, B&& rSecond )
{
	return SIRTupleCatImpl( std::forward<A>( rFirst ),
		std::forward<B>( rSecond ),
		std::make_index_sequence<std::tuple_size<typename std::decay<A>::type>::value>{},
		std::make_index_sequence<std::tuple_size<typename std::decay<B>::type>::value>{} );
}
// Concatenate the tail first so each recursive call resolves to the binary overload.
template <typename... Tuples>
struct SIRTupleCatResult;

template <typename T>
struct SIRTupleCatResult<T>
{
	using type = decltype( SIRTupleCat( std::declval<T>() ) );
};

template <typename A, typename B, typename... Rest>
struct SIRTupleCatResult<A, B, Rest...>
{
	using type = decltype( SIRTupleCat( std::declval<A>(), std::declval<typename SIRTupleCatResult<B, Rest...>::type>() ) );
};

template <typename A, typename B, typename C, typename... Rest>
constexpr typename SIRTupleCatResult<A, B, C, Rest...>::type SIRTupleCat( A&& rFirst, B&& rSecond, C&& rThird, Rest&&...rest )
{
	return SIRTupleCat( std::forward<A>( rFirst ), SIRTupleCat( std::forward<B>( rSecond ), std::forward<C>( rThird ), std::forward<Rest>( rest )... ) );
}
#endif // __SIR_TUPLE_H__
