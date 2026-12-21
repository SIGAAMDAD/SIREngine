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

#ifndef __SIR_VARIANT_H__
#define __SIR_VARIANT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Utilities/SIRTuple.h>
#include <Core/Utilities/SIRSpecialMembers.h>
#include <Core/Base/SIRAssertCore.h>

struct SIRMonostate
{
	constexpr bool operator==( const SIRMonostate& ) const noexcept
	{
		return true;
	}

	constexpr bool operator!=( const SIRMonostate& ) const noexcept
	{
		return false;
	}

	constexpr bool operator<( const SIRMonostate& ) const noexcept
	{
		return false;
	}

	constexpr bool operator>( const SIRMonostate& ) const noexcept
	{
		return false;
	}

	constexpr bool operator<=( const SIRMonostate& ) const noexcept
	{
		return true;
	}

	constexpr bool operator>=( const SIRMonostate& ) const noexcept
	{
		return true;
	}
};

// Select an alternative using C++ overload resolution and list initialization
// so narrowing conversions are not silently accepted.
template <typename T>
struct SIRVariantArray
{
	T szValues[1];
};

template <size_t I, typename T, typename U, typename = void>
struct SIRVariantChoice
{
	static void select( void );
};

template <size_t I, typename T, typename U>
struct SIRVariantChoice<I, T, U, std::void_t<decltype( SIRVariantArray<T>{ { std::declval<U>() } } )>>
{
	static std::integral_constant<size_t, I> select( T );
};
template <typename U, typename Indices, typename... T>
struct SIRVariantChoices;

template <typename U, size_t... I, typename... T>
struct SIRVariantChoices<U, std::index_sequence<I...>, T...> : SIRVariantChoice<I, T, U>...
{
	using SIRVariantChoice<I, T, U>::select...;
};

template <typename U, typename... T>
using SIRVariantSelected = decltype( SIRVariantChoices<U, std::index_sequence_for<T...>, T...>::select( std::declval<U>() ) );

// Fixed storage and a compact index. The engine's no-throw construction
// policy means an externally observable valueless state is never required.
template <typename... Types>
class SIRVariantStorage
{
	static_assert( sizeof...( Types ) != 0, "Variant requires alternatives" );
	static_assert( ( std::is_nothrow_destructible<Types>::value && ... ), "Variant alternatives must be nonthrowing destructible" );
	static_assert( ( ( std::is_object<Types>::value && !std::is_array<Types>::value ) && ... ), "Invalid variant alternative" );
	using Storage = typename std::aligned_union<0, Types...>::type;
	using Index = typename std::conditional<( sizeof...( Types ) < UINT8_MAX ), uint8_t, uint32_t>::type;
	static constexpr Index EMPTY = std::numeric_limits<Index>::max();

public:
	SIRVariantStorage( void ) noexcept
	{
		emplace<0>();
	}

	template <size_t I, typename... Args>
	explicit SIRVariantStorage( std::in_place_index_t<I>, Args&&...args ) noexcept
	{
		emplace<I>( std::forward<Args>( args )... );
	}

	template <typename T, typename... Args>
	explicit SIRVariantStorage( std::in_place_type_t<T>, Args&&...args ) noexcept
	{
		emplace<T>( std::forward<Args>( args )... );
	}

	template <typename U,
		typename Selection = SIRVariantSelected<U&&, Types...>,
		typename std::enable_if<!std::is_same<typename std::decay<U>::type, SIRVariantStorage>::value, int>::type = 0>
	SIRVariantStorage( U&& rValue ) noexcept
	{
		emplace<Selection::value>( std::forward<U>( rValue ) );
	}

	SIRVariantStorage( const SIRVariantStorage& rOther ) noexcept
	{
		copy_from<0>( rOther );
	}

	SIRVariantStorage( SIRVariantStorage&& rOther ) noexcept
	{
		move_from<0>( rOther );
	}

	~SIRVariantStorage( void ) noexcept
	{
		destroy<0>();
	}

	SIRVariantStorage& operator=( const SIRVariantStorage& rOther ) noexcept
	{
		if ( this != &rOther ) {
			copy_from<0>( rOther );
		}
		return *this;
	}

	SIRVariantStorage& operator=( SIRVariantStorage&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			move_from<0>( rOther );
		}
		return *this;
	}

	template <typename U, typename Selection = SIRVariantSelected<U&&, Types...>>
	SIRVariantStorage& operator=( U&& rValue ) noexcept
	{
		assign<Selection::value>( std::forward<U>( rValue ) );
		return *this;
	}

	constexpr size_t index( void ) const noexcept
	{
		return m_iActive == EMPTY ? std::variant_npos : m_iActive;
	}

	constexpr bool valueless_by_exception( void ) const noexcept
	{
		return m_iActive == EMPTY;
	}

	template <size_t I>
	using Alternative = typename SIRTypeAt<I, Types...>::type;

	template <size_t I>
	Alternative<I> *get_if( void ) noexcept
	{
		return index() == I ? std::launder( reinterpret_cast<Alternative<I> *>( &m_storage ) ) : nullptr;
	}

	template <size_t I>
	const Alternative<I> *get_if( void ) const noexcept
	{
		return index() == I ? std::launder( reinterpret_cast<const Alternative<I> *>( &m_storage ) ) : nullptr;
	}

	template <size_t I>
	Alternative<I>& value( void ) & noexcept
	{
		Alternative<I> *pValue = get_if<I>();
		SIR_CHECK( pValue != nullptr );
		return *pValue;
	}

	template <size_t I>
	const Alternative<I>& value( void ) const& noexcept
	{
		const Alternative<I> *pValue = get_if<I>();
		SIR_CHECK( pValue != nullptr );
		return *pValue;
	}

	template <size_t I>
	Alternative<I>&& value( void ) && noexcept
	{
		return std::move( value<I>() );
	}

	template <size_t I>
	const Alternative<I>&& value( void ) const&& noexcept
	{
		return std::move( value<I>() );
	}

	template <size_t I, typename... Args>
	Alternative<I>& emplace( Args&&...args ) noexcept
	{
		static_assert( std::is_nothrow_constructible<Alternative<I>, Args&&...>::value, "Variant construction must not throw" );
		destroy<0>();
		Alternative<I> *pValue = new ( &m_storage ) Alternative<I>( std::forward<Args>( args )... );
		m_iActive = static_cast<Index>( I );
		return *pValue;
	}

	template <typename T, typename... Args>
	T& emplace( Args&&...args ) noexcept
	{
		static_assert( SIRTypeCount<T, Types...>::value == 1, "Variant type must be unique" );
		return emplace<SIRTypeIndex<T, Types...>::value>( std::forward<Args>( args )... );
	}

	void swap( SIRVariantStorage& rOther ) noexcept
	{
		if ( this != &rOther ) {
			SIRVariantStorage staged( std::move( rOther ) );
			rOther = std::move( *this );
			*this = std::move( staged );
		}
	}

	bool operator==( const SIRVariantStorage& rOther ) const
	{
		return index() == rOther.index() && equal_at<0>( rOther );
	}

	bool operator!=( const SIRVariantStorage& rOther ) const
	{
		return !( *this == rOther );
	}

	bool operator<( const SIRVariantStorage& rOther ) const
	{
		return index() == rOther.index() ? less_at<0>( rOther ) : index() < rOther.index();
	}

	bool operator>( const SIRVariantStorage& rOther ) const
	{
		return rOther < *this;
	}

	bool operator<=( const SIRVariantStorage& rOther ) const
	{
		return !( rOther < *this );
	}

	bool operator>=( const SIRVariantStorage& rOther ) const
	{
		return !( *this < rOther );
	}

private:
	template <size_t I>
	void destroy( void ) noexcept
	{
		if constexpr ( I < sizeof...( Types ) ) {
			if ( m_iActive == I ) {
				using T = Alternative<I>;
				get_if<I>()->~T();
				m_iActive = EMPTY;
			} else if ( m_iActive != EMPTY ) {
				destroy<I + 1>();
			}
		}
	}

	template <size_t I, typename U>
	void assign( U&& rValue ) noexcept
	{
		static_assert( std::is_nothrow_assignable<Alternative<I>&, U&&>::value, "Variant assignment must not throw" );
		if ( m_iActive == I ) {
			*get_if<I>() = std::forward<U>( rValue );
		} else {
			emplace<I>( std::forward<U>( rValue ) );
		}
	}

	template <size_t I>
	void copy_from( const SIRVariantStorage& rOther ) noexcept
	{
		if constexpr ( I < sizeof...( Types ) ) {
			if ( rOther.index() == I ) {
				if constexpr ( std::is_nothrow_copy_assignable<Alternative<I>>::value ) {
					assign<I>( rOther.template value<I>() );
				} else {
					emplace<I>( rOther.template value<I>() );
				}
			} else {
				copy_from<I + 1>( rOther );
			}
		}
	}

	template <size_t I>
	void move_from( SIRVariantStorage& rOther ) noexcept
	{
		if constexpr ( I < sizeof...( Types ) ) {
			if ( rOther.index() == I ) {
				if constexpr ( std::is_nothrow_move_assignable<Alternative<I>>::value ) {
					assign<I>( std::move( rOther.template value<I>() ) );
				} else {
					emplace<I>( std::move( rOther.template value<I>() ) );
				}
			} else {
				move_from<I + 1>( rOther );
			}
		}
	}

	template <size_t I>
	bool equal_at( const SIRVariantStorage& rOther ) const
	{
		if constexpr ( I < sizeof...( Types ) ) {
			return index() == I ? value<I>() == rOther.template value<I>() : equal_at<I + 1>( rOther );
		} else {
			return true;
		}
	}

	template <size_t I>
	bool less_at( const SIRVariantStorage& rOther ) const
	{
		if constexpr ( I < sizeof...( Types ) ) {
			return index() == I ? value<I>() < rOther.template value<I>() : less_at<I + 1>( rOther );
		} else {
			return false;
		}
	}

	Storage m_storage;
	Index m_iActive = EMPTY;
};

template <typename... Types>
class SIRVariant
	: public SIRVariantStorage<Types...>,
	  private SIRCopyConstructControl<( std::is_nothrow_copy_constructible<Types>::value && ... )>,
	  private SIRCopyAssignControl<( ( std::is_nothrow_copy_constructible<Types>::value && std::is_nothrow_copy_assignable<Types>::value ) && ... )>,
	  private SIRMoveConstructControl<( std::is_nothrow_move_constructible<Types>::value && ... )>,
	  private SIRMoveAssignControl<( ( std::is_nothrow_move_constructible<Types>::value && std::is_nothrow_move_assignable<Types>::value ) && ... )>
{
	using Storage = SIRVariantStorage<Types...>;

public:
	using Storage::Storage;
	SIRVariant( void ) noexcept = default;
	SIRVariant( const SIRVariant& ) noexcept = default;
	SIRVariant( SIRVariant&& ) noexcept = default;
	SIRVariant& operator=( const SIRVariant& ) noexcept = default;
	SIRVariant& operator=( SIRVariant&& ) noexcept = default;

	template <typename U, typename Selection = SIRVariantSelected<U&&, Types...>>
	SIRVariant& operator=( U&& rValue ) noexcept
	{
		Storage::operator=( std::forward<U>( rValue ) );
		return *this;
	}

	template <size_t I, typename U, typename... Args>
	explicit SIRVariant( std::in_place_index_t<I>, std::initializer_list<U> values, Args&&...args ) noexcept
		: Storage( std::in_place_index<I>, values, std::forward<Args>( args )... )
	{
	}

	template <typename T, typename U, typename... Args>
	explicit SIRVariant( std::in_place_type_t<T>, std::initializer_list<U> values, Args&&...args ) noexcept
		: Storage( std::in_place_type<T>, values, std::forward<Args>( args )... )
	{
	}

	using Storage::emplace;

	template <size_t I, typename U, typename... Args>
	typename Storage::template Alternative<I>& emplace( std::initializer_list<U> values, Args&&...args ) noexcept
	{
		return Storage::template emplace<I>( values, std::forward<Args>( args )... );
	}

	template <typename T, typename U, typename... Args>
	T& emplace( std::initializer_list<U> values, Args&&...args ) noexcept
	{
		return Storage::template emplace<T>( values, std::forward<Args>( args )... );
	}
};

template <typename T>
struct SIRVariantSize;

template <typename... T>
struct SIRVariantSize<SIRVariant<T...>> : std::integral_constant<size_t, sizeof...( T )>
{
};

template <typename T>
struct SIRVariantSize<const T> : SIRVariantSize<T>
{
};
template <size_t I, typename T>
struct SIRVariantAlternative;

template <size_t I, typename... T>
struct SIRVariantAlternative<I, SIRVariant<T...>> : SIRTypeAt<I, T...>
{
};

template <size_t I, typename T>
struct SIRVariantAlternative<I, const T>
{
	using type = const typename SIRVariantAlternative<I, T>::type;
};

template <size_t I, typename... T>
typename SIRTypeAt<I, T...>::type& get( SIRVariant<T...>& rValue ) noexcept
{
	return rValue.template value<I>();
}

template <size_t I, typename... T>
const typename SIRTypeAt<I, T...>::type& get( const SIRVariant<T...>& rValue ) noexcept
{
	return rValue.template value<I>();
}

template <size_t I, typename... T>
typename SIRTypeAt<I, T...>::type&& get( SIRVariant<T...>&& rValue ) noexcept
{
	return std::move( rValue ).template value<I>();
}

template <size_t I, typename... T>
const typename SIRTypeAt<I, T...>::type&& get( const SIRVariant<T...>&& rValue ) noexcept
{
	return std::move( rValue ).template value<I>();
}

template <typename U, typename... T>
U& get( SIRVariant<T...>& rValue ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Variant type must be unique" );
	return get<SIRTypeIndex<U, T...>::value>( rValue );
}

template <typename U, typename... T>
const U& get( const SIRVariant<T...>& rValue ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Variant type must be unique" );
	return get<SIRTypeIndex<U, T...>::value>( rValue );
}

template <typename U, typename... T>
U&& get( SIRVariant<T...>&& rValue ) noexcept
{
	return std::move( get<U>( rValue ) );
}

template <typename U, typename... T>
const U&& get( const SIRVariant<T...>&& rValue ) noexcept
{
	return std::move( get<U>( rValue ) );
}

template <size_t I, typename... T>
typename SIRTypeAt<I, T...>::type *get_if( SIRVariant<T...> *pValue ) noexcept
{
	return pValue ? pValue->template get_if<I>() : nullptr;
}

template <size_t I, typename... T>
const typename SIRTypeAt<I, T...>::type *get_if( const SIRVariant<T...> *pValue ) noexcept
{
	return pValue ? pValue->template get_if<I>() : nullptr;
}

template <typename U, typename... T>
U *get_if( SIRVariant<T...> *pValue ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Variant type must be unique" );
	return get_if<SIRTypeIndex<U, T...>::value>( pValue );
}

template <typename U, typename... T>
const U *get_if( const SIRVariant<T...> *pValue ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Variant type must be unique" );
	return get_if<SIRTypeIndex<U, T...>::value>( pValue );
}

template <typename U, typename... T>
bool holds_alternative( const SIRVariant<T...>& rValue ) noexcept
{
	static_assert( SIRTypeCount<U, T...>::value == 1, "Variant type must be unique" );
	return rValue.index() == SIRTypeIndex<U, T...>::value;
}

// Recursively select one active alternative from each variant without
// allocating, then invoke the visitor with the complete argument pack.
template <typename R, typename F, typename Selected>
R SIRVisitSelected( F&& rFunction, Selected&& rSelected )
{
	return SIRApply( std::forward<F>( rFunction ), std::forward<Selected>( rSelected ) );
}

template <typename R, typename F, typename Selected, typename V, typename... Rest>
R SIRVisitSelected( F&& rFunction, Selected&& rSelected, V&& rVariant, Rest&&...rest );

template <typename R, size_t I, typename F, typename... Selected, typename V, typename... Rest, size_t... J>
R SIRVisitDispatch( F&& rFunction, SIRTuple<Selected...>&& rSelected, V&& rVariant, std::index_sequence<J...>, Rest&&...rest )
{
	if constexpr ( I + 1 < SIRVariantSize<typename std::remove_reference<V>::type>::value ) {
		if ( rVariant.index() != I ) {
			return SIRVisitDispatch<R, I + 1>(
				std::forward<F>( rFunction ), std::move( rSelected ), std::forward<V>( rVariant ), std::index_sequence<J...>{}, std::forward<Rest>( rest )... );
		}
	}
	return SIRVisitSelected<R>( std::forward<F>( rFunction ),
		SIRForwardAsTuple( get<J>( std::move( rSelected ) )..., get<I>( std::forward<V>( rVariant ) ) ),
		std::forward<Rest>( rest )... );
}

template <typename R, typename F, typename Selected, typename V, typename... Rest>
R SIRVisitSelected( F&& rFunction, Selected&& rSelected, V&& rVariant, Rest&&...rest )
{
	return SIRVisitDispatch<R, 0>( std::forward<F>( rFunction ),
		std::forward<Selected>( rSelected ),
		std::forward<V>( rVariant ),
		std::make_index_sequence<std::tuple_size<typename std::remove_reference<Selected>::type>::value>{},
		std::forward<Rest>( rest )... );
}

template <typename F, typename... V>
typename std::invoke_result<F, decltype( get<0>( std::declval<V>() ) )...>::type SIRVisit( F&& rFunction, V&&...variants )
{
	using R = typename std::invoke_result<F, decltype( get<0>( std::declval<V>() ) )...>::type;
	return SIRVisitSelected<R>( std::forward<F>( rFunction ), SIRTuple<>{}, std::forward<V>( variants )... );
}
#endif // __SIR_VARIANT_H__
