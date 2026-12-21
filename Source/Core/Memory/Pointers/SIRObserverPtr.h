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

#ifndef __SIR_OBSERVERPTR_H__
#define __SIR_OBSERVERPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRPointerAccess.h>

// Non-owning, nullable pointer. No expiration detection or ownership operations.
template <typename T>
class SIRObserverPtr : public SIRPointerAccess<SIRObserverPtr<T>, T>
{
public:
	constexpr SIRObserverPtr( void ) noexcept
		: m_pObject( nullptr )
	{
	}

	constexpr explicit SIRObserverPtr( T *pObject ) noexcept
		: m_pObject( pObject )
	{
	}

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	constexpr SIRObserverPtr( const SIRObserverPtr<U>& rOther ) noexcept : m_pObject( rOther.get() )
	{
	}

	constexpr SIRObserverPtr& operator=( std::nullptr_t ) noexcept
	{
		reset();
		return *this;
	}

	constexpr T *get( void ) const noexcept
	{
		return m_pObject;
	}

	constexpr bool isValid( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	constexpr void reset( T *pObject = nullptr ) noexcept
	{
		m_pObject = pObject;
	}

	constexpr T *release( void ) noexcept;

	constexpr void swap( SIRObserverPtr& rOther ) noexcept;

private:
	T *m_pObject;
};

template <typename T>
constexpr T *SIRObserverPtr<T>::release( void ) noexcept
{
	T *pObject = m_pObject;
	m_pObject = nullptr;
	return pObject;
}

template <typename T>
constexpr void SIRObserverPtr<T>::swap( SIRObserverPtr& rOther ) noexcept
{
	T *pObject = m_pObject;
	m_pObject = rOther.m_pObject;
	rOther.m_pObject = pObject;
}

#endif // __SIR_OBSERVERPTR_H__
