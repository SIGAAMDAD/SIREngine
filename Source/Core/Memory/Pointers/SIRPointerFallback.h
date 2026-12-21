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

#ifndef __SIR_POINTER_FALLBACK_H__
#define __SIR_POINTER_FALLBACK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRUniquePtr.h>
#include <Core/Memory/Pointers/SIRPoolPtr.h>
#include <Core/Memory/Pointers/SIRArenaPtr.h>
#include <Core/Memory/Pointers/SIRFramePtr.h>
#include <Core/Memory/Pointers/SIRIntrusivePtr.h>
#include <Core/Memory/Pointers/SIRComPtr.h>
#include <Core/Memory/Pointers/SIRDeferredPtr.h>
#include <Core/Memory/Pointers/SIRSharedPtr.h>

// Fallback storage records its actual owner, not the attempted owner.
template <typename T>
struct SIRPoolOrHeapDeleter
{
	SIRPoolAllocator *pPool = nullptr;
	SIRGeneralHeap *pHeap = nullptr;
	void operator()( T *pObject ) const noexcept;
};

template <typename T>
void SIRPoolOrHeapDeleter<T>::operator()( T *pObject ) const noexcept
{
	if ( pPool != nullptr ) {
		pObject->~T();
		if ( !pPool->free( pObject ) ) {
			SIR_CHECK( false && "Pool fallback: invalid pool allocation" );
		}
		return;
	}
	sirDestroyHeapObject<T>( pHeap, pObject );
}

template <typename T>
using SIRPoolOrHeapPtr = SIRUniquePtr<T, SIRPoolOrHeapDeleter<T>>;

template <typename T, typename... TArgs>
bool SIRTryMakePoolOrHeap( SIRPoolAllocator& rPool, SIRGeneralHeap& rHeap, SIRPoolOrHeapPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	if ( !sirPointerSameBudget( rHeap, rPool.getSegment() ) ) {
		return false;
	}
	SIRPoolPtr<T> owner = SIRPoolPtr<T>::create( &rPool, std::forward<TArgs>( rArgs )... );
	if ( owner ) {
		SIRPoolAllocator *pPool = nullptr;
		T *pObject = owner.release( pPool );
		SIRPoolOrHeapPtr<T> result( pObject, SIRPoolOrHeapDeleter<T>{ pPool, nullptr } );
		rOutput.swap( result );
		return true;
	}
	T *pObject = sirConstructHeapObject<T>( rHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	SIRPoolOrHeapPtr<T> result( pObject, SIRPoolOrHeapDeleter<T>{ nullptr, &rHeap } );
	rOutput.swap( result );
	return true;
}

// The borrowed arm retains its original epoch/generation semantics. Only the
// heap arm owns individual storage; callers must choose this larger type explicitly.
template <typename T, typename Borrowed>
class SIRLifetimeFallbackPtr : public SIRPointerAccess<SIRLifetimeFallbackPtr<T, Borrowed>, T, true>
{
public:
	SIRLifetimeFallbackPtr( void ) noexcept = default;
	SIRLifetimeFallbackPtr( const SIRLifetimeFallbackPtr& ) = delete;
	SIRLifetimeFallbackPtr& operator=( const SIRLifetimeFallbackPtr& ) = delete;
	SIRLifetimeFallbackPtr( SIRLifetimeFallbackPtr&& rOther ) noexcept
		: m_Borrowed( rOther.m_Borrowed ), m_Heap( std::move( rOther.m_Heap ) )
	{
		rOther.m_Borrowed.reset();
	}
	SIRLifetimeFallbackPtr& operator=( SIRLifetimeFallbackPtr&& rOther ) noexcept;
	T *get( void ) const noexcept
	{
		return m_Heap ? m_Heap.get() : m_Borrowed.get();
	}
	bool uses_heap( void ) const noexcept
	{
		return static_cast<bool>( m_Heap );
	}
	void reset( void ) noexcept
	{
		m_Borrowed.reset();
		m_Heap.reset();
	}
	// A live borrowed allocation is never migrated by this operation.
	template <typename Allocator, typename... TArgs>
	bool try_create( Allocator& rAllocator, SIRGeneralHeap& rHeap, TArgs&&...rArgs ) noexcept;
private:
	Borrowed m_Borrowed;
	SIRUniquePtr<T, SIRHeapDeleter<T>> m_Heap;
};

template <typename T, typename Borrowed>
SIRLifetimeFallbackPtr<T, Borrowed>& SIRLifetimeFallbackPtr<T, Borrowed>::operator=( SIRLifetimeFallbackPtr&& rOther ) noexcept
{
	if ( this != &rOther ) {
		m_Heap = std::move( rOther.m_Heap );
		m_Borrowed = rOther.m_Borrowed;
		rOther.m_Borrowed.reset();
	}
	return *this;
}

template <typename T, typename Borrowed>
template <typename Allocator, typename... TArgs>
bool SIRLifetimeFallbackPtr<T, Borrowed>::try_create( Allocator& rAllocator, SIRGeneralHeap& rHeap,
	TArgs&&...rArgs ) noexcept
{
	const SIRMemorySegment *pSegment = nullptr;
	if constexpr ( std::is_same<Allocator, SIRLinearAllocator>::value ) {
		pSegment = rAllocator.getSegment();
	} else {
		static_assert( std::is_same<Allocator, SIRFrameAllocator>::value, "Unsupported lifetime allocator" );
		SIRLinearAllocator *pLinear = rAllocator.getActiveLinear();
		pSegment = pLinear != nullptr ? pLinear->getSegment() : nullptr;
	}
	if ( !sirPointerSameBudget( rHeap, pSegment ) ) {
		return false;
	}
	Borrowed result = Borrowed::create( &rAllocator, std::forward<TArgs>( rArgs )... );
	if ( result ) {
		m_Heap.reset();
		m_Borrowed = result;
		return true;
	}
	if ( !SIRTryMakeUniqueInHeap( rHeap, m_Heap, std::forward<TArgs>( rArgs )... ) ) {
		return false;
	}
	m_Borrowed.reset();
	return true;
}

template <typename T>
using SIRArenaOrHeapPtr = SIRLifetimeFallbackPtr<T, SIRArenaPtr<T>>;
template <typename T>
using SIRFrameOrHeapPtr = SIRLifetimeFallbackPtr<T, SIRFramePtr<T>>;

template <typename T, typename... TArgs>
bool SIRTryMakeArenaOrHeap( SIRLinearAllocator& rArena, SIRGeneralHeap& rHeap, SIRArenaOrHeapPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return rOutput.try_create( rArena, rHeap, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename... TArgs>
bool SIRTryMakeFrameOrHeap( SIRFrameAllocator& rFrame, SIRGeneralHeap& rHeap, SIRFrameOrHeapPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	SIRLinearAllocator *pLinear = rFrame.getActiveLinear();
	return pLinear != nullptr && rOutput.try_create( rFrame, rHeap, std::forward<TArgs>( rArgs )... );
}

// Intrusive types opt in by accepting the heap in their constructor and owning
// one initial reference. Their existing Release hook must return to that heap.
template <typename T, typename... TArgs>
bool SIRTryMakeIntrusiveInHeap( SIRGeneralHeap& rHeap, SIRIntrusivePtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	T *pObject = sirConstructHeapObject<T>( rHeap, rHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	SIRIntrusivePtr<T> result;
	result.attach( pObject );
	rOutput.swap( result );
	return true;
}

template <typename T, typename... TArgs>
bool SIRTryMakeIntrusive( SIRIntrusivePtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRTryMakeIntrusiveInHeap( getDefaultHeap(), rOutput, std::forward<TArgs>( rArgs )... );
}

// Only for engine-owned COM-compatible objects that accept the heap and
// implement Release() to destroy and return themselves to that same heap.
// External COM interfaces continue to be created by their own provider.
template <typename T, typename... TArgs>
bool SIRTryMakeComInHeap( SIRGeneralHeap& rHeap, SIRComPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	T *pObject = sirConstructHeapObject<T>( rHeap, rHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	SIRComPtr<T> result;
	result.attach( pObject );
	rOutput.swap( result );
	return true;
}

template <typename T, typename... TArgs>
bool SIRTryMakeDeferredInHeap( SIRGeneralHeap& rHeap, SIRDeferredRetirementQueue& rQueue, SIRDeferredPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	if ( rQueue.capacity() == 0 ) {
		return false;
	}
	T *pObject = sirConstructHeapObject<T>( rHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	if ( !rOutput.try_reset() ) {
		sirDestroyHeapObject<T>( &rHeap, pObject );
		return false;
	}
	SIRDeferredPtr<T> result( pObject, rQueue, &rHeap, sirDestroyHeapObject<T> );
	rOutput.swap( result );
	return true;
}

template <typename T, typename... TArgs>
bool SIRTryMakeDeferred( SIRDeferredRetirementQueue& rQueue, SIRDeferredPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRTryMakeDeferredInHeap( getDefaultHeap(), rQueue, rOutput, std::forward<TArgs>( rArgs )... );
}

#endif // __SIR_POINTER_FALLBACK_H__
