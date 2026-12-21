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

#ifndef __SIR_POINTER_HEAP_H__
#define __SIR_POINTER_HEAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <type_traits>
#include <new>
#include <utility>

class SIRGeneralHeap;
class SIRMemorySegment;
SIRGeneralHeap& getDefaultHeap( void ) noexcept;
void *sirPointerAllocate( SIRGeneralHeap& rHeap, size_t nBytes, size_t nAlignment ) noexcept;
void sirPointerDeallocate( SIRGeneralHeap& rHeap, void *pMemory ) noexcept;
bool sirPointerSameBudget( const SIRGeneralHeap& rHeap, const SIRMemorySegment *pSegment ) noexcept;
bool sirPointerSameBudget( const SIRGeneralHeap& rFirst, const SIRGeneralHeap& rSecond ) noexcept;

template <typename T>
void sirDestroyHeapObject( void *pContext, void *pMemory ) noexcept
{
	static_assert( std::is_nothrow_destructible<T>::value, "Heap destruction must not throw" );
	static_cast<T *>( pMemory )->~T();
	sirPointerDeallocate( *static_cast<SIRGeneralHeap *>( pContext ), pMemory );
}

template <typename T, typename... TArgs>
T *sirConstructHeapObject( SIRGeneralHeap& rHeap, TArgs&&...rArgs ) noexcept
{
	static_assert( std::is_nothrow_constructible<T, TArgs&&...>::value, "Heap construction must not throw" );
	static_assert( std::is_nothrow_destructible<T>::value, "Heap destruction must not throw" );
	void *pMemory = sirPointerAllocate( rHeap, sizeof( T ), alignof( T ) );
	return pMemory == nullptr ? nullptr : ::new ( pMemory ) T( std::forward<TArgs>( rArgs )... );
}

template <typename T>
struct SIRDefaultHeapDeleter
{
	void operator()( T *pObject ) const noexcept
	{
		sirDestroyHeapObject<T>( &getDefaultHeap(), pObject );
	}
};

template <typename T>
struct SIRDefaultHeapDeleter<T[]>
{
	size_t nCount = 0;
	void operator()( T *pObject ) const noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value, "Array destruction must not throw" );
		for ( size_t i = nCount; i != 0; --i ) {
			pObject[i - 1].~T();
		}
		sirPointerDeallocate( getDefaultHeap(), pObject );
	}
};

template <typename T>
struct SIRHeapDeleter
{
	SIRGeneralHeap *pHeap = nullptr;
	void operator()( T *pObject ) const noexcept
	{
		sirDestroyHeapObject<T>( pHeap, pObject );
	}
};

template <typename T>
struct SIRHeapDeleter<T[]>
{
	SIRGeneralHeap *pHeap = nullptr;
	size_t nCount = 0;
	void operator()( T *pObject ) const noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value, "Array destruction must not throw" );
		for ( size_t i = nCount; i != 0; --i ) {
			pObject[i - 1].~T();
		}
		sirPointerDeallocate( *pHeap, pObject );
	}
};

#endif // __SIR_POINTER_HEAP_H__
