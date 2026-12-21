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

#ifndef __SIR_POOLPTR_H__
#define __SIR_POOLPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRObserverPtr.h>

#include <Core/Base/SIRAssertCore.h>

#include <Core/Memory/Allocators/SIRPoolAllocator.h>

#include <new>
#include <stdint.h>
#include <stdlib.h>
#include <type_traits>
#include <utility>

// Exclusive ownership of an object in a fixed-size SIRPoolAllocator slot.
// The pool must outlive the pointer, and its mutation is single-owner only.
// Construction is required to be nonthrowing; failed allocation returns an empty pointer.
template <typename T>
class SIRPoolPtr : public SIRPointerAccess<SIRPoolPtr<T>, T>
{
public:
	constexpr SIRPoolPtr( void ) noexcept = default;
	SIRPoolPtr( const SIRPoolPtr& ) = delete;

	constexpr SIRPoolPtr( SIRPoolPtr&& rOther ) noexcept
		: m_pPool( rOther.m_pPool ),
		  m_pObject( rOther.m_pObject )
	{
		rOther.m_pPool = nullptr;
		rOther.m_pObject = nullptr;
	}

	~SIRPoolPtr( void ) noexcept
	{
		reset();
	}

	SIRPoolPtr& operator=( const SIRPoolPtr& ) = delete;

	SIRPoolPtr& operator=( SIRPoolPtr&& rOther ) noexcept;

	constexpr T *get( void ) const noexcept
	{
		return m_pObject;
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	void reset( void );

	template <typename... TArgs>
	static SIRPoolPtr create( SIRPoolAllocator *pPool, TArgs&&...args ) noexcept;

	constexpr SIRPoolAllocator *get_allocator( void ) const noexcept
	{
		return m_pPool;
	}

	constexpr void swap( SIRPoolPtr& rOther ) noexcept;

	template <typename... TArgs>
	static bool try_create( SIRPoolAllocator *pPool, SIRPoolPtr& rOutput, TArgs&&...rArgs ) noexcept;

	template <typename... TArgs>
	static SIRPoolPtr create_checked( SIRPoolAllocator *pPool, TArgs&&...rArgs );

	constexpr T *release( SIRPoolAllocator *& rpPool ) noexcept;

	constexpr SIRObserverPtr<T> as_observer( void ) const & noexcept
	{
		return SIRObserverPtr<T>( m_pObject );
	}

	SIRObserverPtr<T> as_observer( void ) const && = delete;

private:
	SIRPoolAllocator *m_pPool = nullptr;
	T *m_pObject = nullptr;
};

template <typename T>
inline SIRPoolPtr<T>& SIRPoolPtr<T>::operator=( SIRPoolPtr&& rOther ) noexcept
{
	if ( this != &rOther ) {
		reset();
		m_pPool = rOther.m_pPool;
		m_pObject = rOther.m_pObject;
		rOther.m_pPool = nullptr;
		rOther.m_pObject = nullptr;
	}
	return *this;
}

template <typename T>
inline void SIRPoolPtr<T>::reset( void )
{
	T *pObject = m_pObject;
	SIRPoolAllocator *pPool = m_pPool;
	m_pObject = nullptr;
	m_pPool = nullptr;
	if ( pObject != nullptr ) {
		pObject->~T();
		if ( !pPool->free( pObject ) ) {
			SIR_CHECK( false && "SIRPoolPtr::reset: invalid pool allocation" );
		}
	}
}

template <typename T>
template <typename... TArgs>
inline SIRPoolPtr<T> SIRPoolPtr<T>::create( SIRPoolAllocator *pPool, TArgs&&...args ) noexcept
{
	static_assert( std::is_nothrow_destructible<T>::value, "SIRPool-owned destructors must not throw" );
	SIRPoolPtr result;
	if ( pPool == nullptr || pPool->getObjectBytes() < sizeof( T ) ) {
		return result;
	}

	void *pMemory = pPool->alloc();
	if ( pMemory == nullptr ) {
		return result;
	}
	if ( ( reinterpret_cast<uintptr_t>( pMemory ) % alignof( T ) ) != 0 ) {
		static_cast<void>( pPool->free( pMemory ) );
		return result;
	}

	static_assert( std::is_nothrow_constructible<T, TArgs&&...>::value, "SIRPool construction must not throw" );
	result.m_pObject = ::new ( pMemory ) T( std::forward<TArgs>( args )... );
	result.m_pPool = pPool;
	return result;
}

template <typename T>
constexpr void SIRPoolPtr<T>::swap( SIRPoolPtr& rOther ) noexcept
{
	SIRPoolAllocator *pPool = m_pPool;
	m_pPool = rOther.m_pPool;
	rOther.m_pPool = pPool;
	T *pObject = m_pObject;
	m_pObject = rOther.m_pObject;
	rOther.m_pObject = pObject;
}

template <typename T>
template <typename... TArgs>
inline bool SIRPoolPtr<T>::try_create( SIRPoolAllocator *pPool, SIRPoolPtr& rOutput, TArgs&&...rArgs ) noexcept
{
	SIRPoolPtr result = create( pPool, std::forward<TArgs>( rArgs )... );
	if ( !result ) {
		return false;
	}
	rOutput.swap( result );
	return true;
}

template <typename T>
template <typename... TArgs>
inline SIRPoolPtr<T> SIRPoolPtr<T>::create_checked( SIRPoolAllocator *pPool, TArgs&&...rArgs )
{
	SIRPoolPtr result;
	SIR_CHECK( try_create( pPool, result, std::forward<TArgs>( rArgs )... ) && "SIRPoolPtr: allocation failed" );
	return result;
}

template <typename T>
constexpr T *SIRPoolPtr<T>::release( SIRPoolAllocator *& rpPool ) noexcept
{
	T *pObject = m_pObject;
	rpPool = m_pPool;
	m_pObject = nullptr;
	m_pPool = nullptr;
	return pObject;
}

#endif // __SIR_POOLPTR_H__
