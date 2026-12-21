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

#ifndef __SIR_POINTERACCESS_H__
#define __SIR_POINTERACCESS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <type_traits>
#include <stdlib.h>

template <typename Owner, typename T, bool Checked = false>
class SIRPointerAccess
{
public:
	using element_type = T;
	using pointer = T *;
	using reference = typename std::add_lvalue_reference<T>::type;

	constexpr explicit operator bool( void ) const noexcept
	{
		return static_cast<const Owner&>( *this ).get() != nullptr;
	}

	constexpr bool is_valid( void ) const noexcept
	{
		return static_cast<const Owner&>( *this ).get() != nullptr;
	}

	constexpr bool try_get( T *& rpObject ) const noexcept
	{
		rpObject = static_cast<const Owner&>( *this ).get();
		return rpObject != nullptr;
	}

	template <typename U = T, typename std::enable_if<std::is_same<U, T>::value && !std::is_void<U>::value, int>::type = 0>
	constexpr U& value( void ) const;

	constexpr T *operator->( void ) const noexcept( !Checked );

	template <typename U = T, typename std::enable_if<std::is_same<U, T>::value && !std::is_void<U>::value, int>::type = 0>
	constexpr U& operator*( void ) const noexcept( !Checked )
	{
		return *operator->();
	}

	constexpr bool operator==( std::nullptr_t ) const noexcept
	{
		return !is_valid();
	}

	constexpr bool operator!=( std::nullptr_t ) const noexcept
	{
		return is_valid();
	}

	friend constexpr bool operator==( std::nullptr_t, const Owner& rPointer ) noexcept
	{
		return rPointer.get() == nullptr;
	}

	friend constexpr bool operator!=( std::nullptr_t, const Owner& rPointer ) noexcept
	{
		return rPointer.get() != nullptr;
	}

	template <typename U, typename UOwner, bool UChecked>
	constexpr bool operator==( const SIRPointerAccess<UOwner, U, UChecked>& rOther ) const noexcept
	{
		return static_cast<const Owner&>( *this ).get() == static_cast<const UOwner&>( rOther ).get();
	}

	template <typename U, typename UOwner, bool UChecked>
	constexpr bool operator!=( const SIRPointerAccess<UOwner, U, UChecked>& rOther ) const noexcept
	{
		return !( *this == rOther );
	}

private:
	static constexpr T *checked_pointer( T *pObject )
	{
		SIR_CHECK( pObject != nullptr && "SIRPointerAccess: null or expired pointer" );
		return pObject;
	}

	friend Owner;
	constexpr SIRPointerAccess() noexcept = default;
	constexpr SIRPointerAccess( const SIRPointerAccess& ) noexcept = default;
	constexpr SIRPointerAccess& operator=( const SIRPointerAccess& ) noexcept = default;
	~SIRPointerAccess( void ) = default;
};

template <typename Owner, typename T, bool Checked>
constexpr T *SIRPointerAccess<Owner, T, Checked>::operator->( void ) const noexcept( !Checked )
{
	if constexpr ( Checked ) {
		T *pObject = static_cast<const Owner&>( *this ).get();
		return checked_pointer( pObject );
	}
	return static_cast<const Owner&>( *this ).get();
}

template <typename Owner, typename T, bool Checked>
template <typename U, typename std::enable_if<std::is_same<U, T>::value && !std::is_void<U>::value, int>::type>
constexpr U& SIRPointerAccess<Owner, T, Checked>::value( void ) const
{
	T *pObject = static_cast<const Owner&>( *this ).get();
	SIR_CHECK( pObject != nullptr && "SIRPointerAccess::value: null or expired pointer" );
	return *pObject;
}

#endif // __SIR_POINTERACCESS_H__
