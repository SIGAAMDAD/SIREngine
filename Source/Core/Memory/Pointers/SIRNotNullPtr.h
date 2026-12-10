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

#ifndef __SIR_NOT_NULL_PTR_H__
#define __SIR_NOT_NULL_PTR_H__

#include <Core/SIRPCH.h>
#include <Core/Memory/Pointers/SIRPointerAccess.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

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
	constexpr explicit SIRNotNullPtr( T *pObject ) noexcept;

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRNotNullPtr( const SIRNotNullPtr<U>& rOther ) noexcept
		: m_pObject( rOther.get() )
	{
	}

	SIRNotNullPtr( const SIRNotNullPtr& ) noexcept = default;
	SIRNotNullPtr& operator=( const SIRNotNullPtr& ) noexcept = default;
	SIRNotNullPtr& operator=( std::nullptr_t ) = delete;

	T *get( void ) const noexcept
	{
		return m_pObject;
	}

private:
	T *m_pObject;
};

template <typename T>
SIR_FORCEINLINE constexpr SIRNotNullPtr<T>::SIRNotNullPtr( T *pObject ) noexcept
	: m_pObject( pObject )
{
	if ( m_pObject == nullptr ) {
		SIR_CHECK( false );
	}
}

#endif // __SIR_NOT_NULL_PTR_H__
