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

#ifndef __SIR_ARENAPTR_H__
#define __SIR_ARENAPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRArenaPointerOps.h>

#include <Core/Memory/Allocators/SIRLinearAllocator.h>

#include <new>
#include <stdlib.h>
#include <type_traits>
#include <utility>

// Borrowed linear-arena object; rewind/reset/shutdown invalidate earlier
// pointers conservatively, even if the rewound bytes are subsequently reused.
// Linear allocator ownership and mutation remain single-threaded.
template <typename T>
class SIRArenaPtr : public SIRPointerAccess<SIRArenaPtr<T>, T, true>
{
public:
	constexpr SIRArenaPtr( void ) noexcept = default;

	constexpr T *get( void ) const noexcept
	{
		return isValid() ? m_pObject : nullptr;
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return isValid();
	}

	constexpr bool isValid( void ) const noexcept
	{
		return m_pArena != nullptr && m_pObject != nullptr && m_pArena->getLifetimeGeneration() == m_nGeneration;
	}

	template <typename... TArgs>
	static SIRArenaPtr create( SIRLinearAllocator *pArena, TArgs&&...args ) noexcept;

	constexpr SIRLinearAllocator *get_allocator( void ) const noexcept
	{
		return m_pArena;
	}

	constexpr uint64_t get_generation( void ) const noexcept
	{
		return m_nGeneration;
	}

	constexpr bool expired( void ) const noexcept
	{
		return !isValid();
	}

	constexpr void reset( void ) noexcept
	{
		*this = SIRArenaPtr();
	}

	constexpr void swap( SIRArenaPtr& rOther ) noexcept;

	template <typename... TArgs>
	static bool try_create( SIRLinearAllocator *pAllocator, SIRArenaPtr& rOutput, TArgs&&...rArgs ) noexcept;

	template <typename... TArgs>
	static SIRArenaPtr create_checked( SIRLinearAllocator *pAllocator, TArgs&&...rArgs );

private:
	SIRLinearAllocator *m_pArena = nullptr;
	T *m_pObject = nullptr;
	uint64_t m_nGeneration = 0;
};

template <typename T>
template <typename... TArgs>
inline SIRArenaPtr<T> SIRArenaPtr<T>::create( SIRLinearAllocator *pArena, TArgs&&...args ) noexcept
{
	SIRArenaPtr result;
	if ( pArena == nullptr || pArena->getSegment() == nullptr ) {
		return result;
	}

	result.m_pObject = SIRArenaPointerOps::construct<T>( *pArena, std::forward<TArgs>( args )... );
	if ( result.m_pObject == nullptr ) {
		return result;
	}
	result.m_pArena = pArena;
	result.m_nGeneration = pArena->getLifetimeGeneration();
	return result;
}

template <typename T>
constexpr void SIRArenaPtr<T>::swap( SIRArenaPtr& rOther ) noexcept
{
	SIRArenaPtr copy = *this;
	*this = rOther;
	rOther = copy;
}

template <typename T>
template <typename... TArgs>
inline bool SIRArenaPtr<T>::try_create( SIRLinearAllocator *pAllocator, SIRArenaPtr& rOutput, TArgs&&...rArgs ) noexcept
{
	SIRArenaPtr result = create( pAllocator, std::forward<TArgs>( rArgs )... );
	if ( !result ) {
		return false;
	}
	rOutput = result;
	return true;
}

template <typename T>
template <typename... TArgs>
inline SIRArenaPtr<T> SIRArenaPtr<T>::create_checked( SIRLinearAllocator *pAllocator, TArgs&&...rArgs )
{
	SIRArenaPtr result;
	SIR_CHECK( try_create( pAllocator, result, std::forward<TArgs>( rArgs )... ) && "SIRArenaPtr: allocation failed" );
	return result;
}

#endif // __SIR_ARENAPTR_H__
