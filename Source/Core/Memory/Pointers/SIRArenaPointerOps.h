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

#ifndef __SIR_ARENAPOINTEROPS_H__
#define __SIR_ARENAPOINTEROPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <new>
#include <type_traits>
#include <utility>

// Allocators must return null on allocation failure; placement construction never throws.
class SIRArenaPointerOps final
{
public:
	template <typename T, typename Allocator, typename... Args>
	static T *construct( Allocator& rAllocator, Args&&...args ) noexcept;
};

template <typename T, typename Allocator, typename... Args>
inline T *SIRArenaPointerOps::construct( Allocator& rAllocator, Args&&...args ) noexcept
{
	static_assert( std::is_trivially_destructible<T>::value, "Arena reset does not run destructors" );
	static_assert( std::is_nothrow_constructible<T, Args...>::value, "Arena constructors must not throw" );
	void *pMemory = rAllocator.alloc( sizeof( T ), alignof( T ) );
	if ( pMemory == nullptr ) {
		return nullptr;
	}
	return ::new ( pMemory ) T( std::forward<Args>( args )... );
}

#endif // __SIR_ARENAPOINTEROPS_H__
