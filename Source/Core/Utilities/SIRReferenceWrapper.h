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

#ifndef __SIR_REFERENCEWRAPPER_H__
#define __SIR_REFERENCEWRAPPER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

template <typename T>
class SIRReferenceWrapper
{
public:
	using type = T;

	constexpr SIRReferenceWrapper( T& rValue ) noexcept
		: m_pValue( std::addressof( rValue ) )
	{
	}

	SIRReferenceWrapper( T&& ) = delete;

	constexpr T& get( void ) const noexcept
	{
		return *m_pValue;
	}

	constexpr operator T &( void ) const noexcept
	{
		return get();
	}

	template <typename... Args>
	constexpr typename std::invoke_result<T&, Args...>::type operator()( Args&&...args ) const noexcept( std::is_nothrow_invocable<T&, Args...>::value )
	{
		return std::invoke( get(), std::forward<Args>( args )... );
	}

private:
	T *m_pValue;
};

template <typename T>
SIRReferenceWrapper( T& ) -> SIRReferenceWrapper<T>;

template <typename T>
constexpr SIRReferenceWrapper<T> SIRRef( T& rValue ) noexcept
{
	return SIRReferenceWrapper<T>( rValue );
}

template <typename T>
void SIRRef( const T&& ) = delete;

template <typename T>
constexpr SIRReferenceWrapper<const T> SIRCRef( const T& rValue ) noexcept
{
	return SIRReferenceWrapper<const T>( rValue );
}

template <typename T>
void SIRCRef( const T&& ) = delete;

template <typename T>
constexpr SIRReferenceWrapper<T> SIRRef( SIRReferenceWrapper<T> value ) noexcept
{
	return value;
}

template <typename T>
constexpr SIRReferenceWrapper<const T> SIRCRef( SIRReferenceWrapper<T> value ) noexcept
{
	return SIRReferenceWrapper<const T>( value.get() );
}

template <typename T>
struct SIRUnwrapReference
{
	using type = T;
};

template <typename T>
struct SIRUnwrapReference<SIRReferenceWrapper<T>>
{
	using type = T&;
};

template <typename T>
struct SIRUnwrapReference<std::reference_wrapper<T>>
{
	using type = T&;
};

template <typename T>
using SIRUnwrapDecay = typename SIRUnwrapReference<typename std::decay<T>::type>::type;
#endif // __SIR_REFERENCEWRAPPER_H__
