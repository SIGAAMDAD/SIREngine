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

#ifndef __SIR_ENUMS_H__
#define __SIR_ENUMS_H__


// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <type_traits>
#include <utility>

template <typename T>
struct SIREnabled : std::true_type
{
};

// Do not enable these operators for arbitrary enum classes.
#if defined( __cpp_concepts ) && __cpp_concepts >= 201907L
template <typename T>
concept bitmask_enum = std::is_enum_v<T> && SIREnabled<T>::value;

#define SIR_FLAGS_TEMPLATE( T ) template <bitmask_enum T>

#else

template <typename T>
using enable_t = std::enable_if_t<std::is_enum<T>::value && SIREnabled<T>::value, int>;

#define SIR_FLAGS_TEMPLATE( T ) template <typename T, enable_t<T> = 0>
#endif // SIR_CPP_HAS_CONCEPTS

SIR_FLAGS_TEMPLATE( T )

constexpr T operator|( T lhs, T rhs ) noexcept
{
	return static_cast<T>( static_cast<std::underlying_type_t<T>>( lhs ) | static_cast<std::underlying_type_t<T>>( rhs ) );
}

SIR_FLAGS_TEMPLATE( T )

constexpr T operator&( T lhs, T rhs ) noexcept
{
	return static_cast<T>( static_cast<std::underlying_type_t<T>>( lhs ) & static_cast<std::underlying_type_t<T>>( rhs ) );
}

SIR_FLAGS_TEMPLATE( T )

constexpr T operator^( T lhs, T rhs ) noexcept
{
	return static_cast<T>( static_cast<std::underlying_type_t<T>>( lhs ) ^ static_cast<std::underlying_type_t<T>>( rhs ) );
}

SIR_FLAGS_TEMPLATE( T )

constexpr T operator~( T value ) noexcept
{
	return static_cast<T>( ~static_cast<std::underlying_type_t<T>>( value ) );
}

SIR_FLAGS_TEMPLATE( T )

constexpr T& operator|=( T& lhs, T rhs ) noexcept
{
	lhs = lhs | rhs;
	return lhs;
}

SIR_FLAGS_TEMPLATE( T )

constexpr T& operator&=( T& lhs, T rhs ) noexcept
{
	lhs = lhs & rhs;
	return lhs;
}

SIR_FLAGS_TEMPLATE( T )

constexpr T& operator^=( T& lhs, T rhs ) noexcept
{
	lhs = lhs ^ rhs;
	return lhs;
}

SIR_FLAGS_TEMPLATE( T )

constexpr bool any( T value ) noexcept
{
	return static_cast<std::underlying_type_t<T>>( value ) != std::underlying_type_t<T>{ 0 };
}

SIR_FLAGS_TEMPLATE( T )

constexpr bool none( T value ) noexcept
{
	return !any( value );
}

SIR_FLAGS_TEMPLATE( T )

constexpr bool has_all( T value, T mask ) noexcept
{
	return ( value & mask ) == mask;
}

SIR_FLAGS_TEMPLATE( T )

constexpr bool has_any( T value, T mask ) noexcept
{
	return any( value & mask );
}

SIR_FLAGS_TEMPLATE( T )

constexpr T set( T value, T mask ) noexcept
{
	return value | mask;
}

SIR_FLAGS_TEMPLATE( T )

constexpr T clear( T value, T mask ) noexcept
{
	return value & ~mask;
}

SIR_FLAGS_TEMPLATE( T )

constexpr T toggle( T value, T mask ) noexcept
{
	return value ^ mask;
}

#undef SIR_FLAGS_TEMPLATE

// Declare at global namespace scope, after the enum definition.
// The semicolon is supplied at the call site.
#define SIR_ENABLE_ENUM_FLAGS( EnumType ) \
	template <> \
	struct SIREnabled<EnumType> : std::true_type \
	{ \
	}

template <typename TEnum>
constexpr auto HashEnum( TEnum eValue ) noexcept
{
	static_assert( std::is_enum_v<TEnum> );
	return static_cast<std::underlying_type_t<TEnum>>( eValue );
}

#endif // __SIR_ENUMS_H__
