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

#ifndef __SIR_FRAMEPTR_H__
#define __SIR_FRAMEPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRArenaPointerOps.h>

#include <Core/Memory/Allocators/SIRFrameAllocator.h>

#include <new>
#include <stdlib.h>
#include <type_traits>
#include <utility>

// Borrowed frame allocation: no per-object free and no destructor call.
// Only trivially destructible objects are permitted; submitted epochs are
// inaccessible from the CPU, even while their GPU work remains in flight.
template <typename T>
class SIRFramePtr : public SIRPointerAccess<SIRFramePtr<T>, T, true>
{
public:
	constexpr SIRFramePtr( void ) noexcept = default;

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
		return m_pFrame != nullptr && m_pObject != nullptr && m_pFrame->getLifetimeGeneration() == m_nGeneration
			&& m_pFrame->getCurrentEpoch() == m_nEpoch;
	}

	constexpr uint64_t getEpoch( void ) const noexcept
	{
		return m_nEpoch;
	}

	template <typename... TArgs>
	static SIRFramePtr create( SIRFrameAllocator *pFrame, TArgs&&...args ) noexcept;

	constexpr SIRFrameAllocator *get_allocator( void ) const noexcept
	{
		return m_pFrame;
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
		*this = SIRFramePtr();
	}

	constexpr void swap( SIRFramePtr& rOther ) noexcept;

	template <typename... TArgs>
	static bool try_create( SIRFrameAllocator *pAllocator, SIRFramePtr& rOutput, TArgs&&...rArgs ) noexcept;

	template <typename... TArgs>
	static SIRFramePtr create_checked( SIRFrameAllocator *pAllocator, TArgs&&...rArgs );

	constexpr uint64_t get_epoch( void ) const noexcept
	{
		return getEpoch();
	}

private:
	SIRFrameAllocator *m_pFrame = nullptr;
	T *m_pObject = nullptr;
	uint64_t m_nEpoch = 0;
	uint64_t m_nGeneration = 0;
};

template <typename T>
template <typename... TArgs>
inline SIRFramePtr<T> SIRFramePtr<T>::create( SIRFrameAllocator *pFrame, TArgs&&...args ) noexcept
{
	SIRFramePtr result;
	if ( pFrame == nullptr ) {
		return result;
	}
	const uint64_t nEpoch = pFrame->getCurrentEpoch();
	if ( nEpoch == 0 ) {
		return result;
	}

	result.m_pObject = SIRArenaPointerOps::construct<T>( *pFrame, std::forward<TArgs>( args )... );
	if ( result.m_pObject == nullptr ) {
		return result;
	}
	result.m_pFrame = pFrame;
	result.m_nEpoch = nEpoch;
	result.m_nGeneration = pFrame->getLifetimeGeneration();
	return result;
}

template <typename T>
constexpr void SIRFramePtr<T>::swap( SIRFramePtr& rOther ) noexcept
{
	SIRFramePtr copy = *this;
	*this = rOther;
	rOther = copy;
}

template <typename T>
template <typename... TArgs>
inline bool SIRFramePtr<T>::try_create( SIRFrameAllocator *pAllocator, SIRFramePtr& rOutput, TArgs&&...rArgs ) noexcept
{
	SIRFramePtr result = create( pAllocator, std::forward<TArgs>( rArgs )... );
	if ( !result ) {
		return false;
	}
	rOutput = result;
	return true;
}

template <typename T>
template <typename... TArgs>
inline SIRFramePtr<T> SIRFramePtr<T>::create_checked( SIRFrameAllocator *pAllocator, TArgs&&...rArgs )
{
	SIRFramePtr result;
	SIR_CHECK( try_create( pAllocator, result, std::forward<TArgs>( rArgs )... ) && "SIRFramePtr: allocation failed" );
	return result;
}

#endif // __SIR_FRAMEPTR_H__
