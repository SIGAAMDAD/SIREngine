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

#ifndef __SIR_NOTNULLPTR_H__
#define __SIR_NOTNULLPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRObserverPtr.h>

#include <Core/Base/SIRAssertCore.h>

#include <stdlib.h>
#include <cstddef>
#include <type_traits>

// Non-owning, non-null object pointer. The pointee's lifetime remains external.
template <typename T>
class SIRNotNullPtr : public SIRPointerAccess<SIRNotNullPtr<T>, T>
{
public:
	constexpr SIRNotNullPtr( void ) = delete;
	constexpr SIRNotNullPtr( std::nullptr_t ) = delete;
	constexpr explicit SIRNotNullPtr( T *pObject );

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	constexpr SIRNotNullPtr( const SIRNotNullPtr<U>& rOther ) noexcept
		: m_pObject( rOther.get() )
	{
	}

	constexpr SIRNotNullPtr( const SIRNotNullPtr& ) noexcept = default;
	constexpr SIRNotNullPtr& operator=( const SIRNotNullPtr& ) noexcept = default;
	SIRNotNullPtr& operator=( std::nullptr_t ) = delete;

	constexpr T *get( void ) const noexcept
	{
		return m_pObject;
	}

	constexpr bool try_reset( T *pObject ) noexcept;

	constexpr void reset( T *pObject )
	{
		SIR_CHECK( try_reset( pObject ) && "SIRNotNullPtr::reset: null pointer" );
	}

	constexpr void swap( SIRNotNullPtr& rOther ) noexcept;

	constexpr SIRObserverPtr<T> as_observer( void ) const & noexcept
	{
		return SIRObserverPtr<T>( m_pObject );
	}

	SIRObserverPtr<T> as_observer( void ) const && = delete;

private:
	T *m_pObject;
};

template <typename T>
constexpr bool SIRNotNullPtr<T>::try_reset( T *pObject ) noexcept
{
	if ( pObject == nullptr ) {
		return false;
	}
	m_pObject = pObject;
	return true;
}

template <typename T>
constexpr void SIRNotNullPtr<T>::swap( SIRNotNullPtr& rOther ) noexcept
{
	T *pObject = m_pObject;
	m_pObject = rOther.m_pObject;
	rOther.m_pObject = pObject;
}

template <typename T>
SIR_FORCEINLINE constexpr SIRNotNullPtr<T>::SIRNotNullPtr( T *pObject )
	: m_pObject( pObject )
{
	if ( m_pObject == nullptr ) {
		SIR_CHECK( m_pObject != nullptr && "SIRNotNullPtr: null pointer" );
	}
}

#endif // __SIR_NOTNULLPTR_H__
