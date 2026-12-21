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

#ifndef __SIR_UNIQUEPTR_H__
#define __SIR_UNIQUEPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRPointerHeap.h>
#include <Core/Memory/Pointers/SIRObserverPtr.h>

#include <type_traits>
#include <utility>

// Empty deleters occupy no additional storage unless they are final.
template <typename TDeleter, bool bEmpty = std::is_empty<TDeleter>::value && !std::is_final<TDeleter>::value>
class SIRUniqueDeleterStorage
{
public:
	constexpr SIRUniqueDeleterStorage( void ) = default;

	constexpr explicit SIRUniqueDeleterStorage( const TDeleter& rDeleter ) noexcept( std::is_nothrow_copy_constructible<TDeleter>::value )
		: m_Deleter( rDeleter )
	{
	}

	constexpr explicit SIRUniqueDeleterStorage( TDeleter&& rDeleter ) noexcept( std::is_nothrow_move_constructible<TDeleter>::value )
		: m_Deleter( std::move( rDeleter ) )
	{
	}

	constexpr TDeleter& getDeleter( void ) noexcept
	{
		return m_Deleter;
	}

	constexpr const TDeleter& getDeleter( void ) const noexcept
	{
		return m_Deleter;
	}

private:
	TDeleter m_Deleter{};
};

template <typename TDeleter>
class SIRUniqueDeleterStorage<TDeleter, true> : private TDeleter
{
public:
	constexpr SIRUniqueDeleterStorage( void ) = default;

	constexpr explicit SIRUniqueDeleterStorage( const TDeleter& rDeleter ) noexcept( std::is_nothrow_copy_constructible<TDeleter>::value )
		: TDeleter( rDeleter )
	{
	}

	constexpr explicit SIRUniqueDeleterStorage( TDeleter&& rDeleter ) noexcept( std::is_nothrow_move_constructible<TDeleter>::value )
		: TDeleter( std::move( rDeleter ) )
	{
	}

	constexpr TDeleter& getDeleter( void ) noexcept
	{
		return *this;
	}

	constexpr const TDeleter& getDeleter( void ) const noexcept
	{
		return *this;
	}
};

// The default deleter uses the initialized SIR default heap. Explicit
// allocator-specific deleters remain supported; no global new/delete.
template <typename T, typename TDeleter = SIRDefaultHeapDeleter<T>>
class SIRUniquePtr : private SIRUniqueDeleterStorage<TDeleter>, public SIRPointerAccess<SIRUniquePtr<T, TDeleter>, T>
{
public:
	using deleter_type = TDeleter;
	constexpr SIRUniquePtr( void ) noexcept( std::is_nothrow_default_constructible<TDeleter>::value ) = default;

	constexpr SIRUniquePtr( T *pObject, const TDeleter& rDeleter ) noexcept( std::is_nothrow_copy_constructible<TDeleter>::value )
		: SIRUniqueDeleterStorage<TDeleter>( rDeleter ),
		  m_pObject( pObject )
	{
	}

	constexpr SIRUniquePtr( T *pObject, TDeleter&& rDeleter ) noexcept( std::is_nothrow_move_constructible<TDeleter>::value )
		: SIRUniqueDeleterStorage<TDeleter>( std::move( rDeleter ) ),
		  m_pObject( pObject )
	{
	}

	~SIRUniquePtr( void ) noexcept
	{
		reset();
	}

	SIRUniquePtr( const SIRUniquePtr& ) = delete;

	constexpr SIRUniquePtr( SIRUniquePtr&& rOther ) noexcept( std::is_nothrow_move_constructible<TDeleter>::value )
		: SIRUniqueDeleterStorage<TDeleter>( std::move( rOther.getDeleter() ) ),
		  m_pObject( rOther.release() )
	{
	}

	template <typename U, typename UDeleter,
		typename std::enable_if<!std::is_array<U>::value && std::is_convertible<U *, T *>::value
			&& std::is_nothrow_constructible<TDeleter, UDeleter&&>::value, int>::type = 0>
	constexpr SIRUniquePtr( SIRUniquePtr<U, UDeleter>&& rOther ) noexcept
		: SIRUniqueDeleterStorage<TDeleter>( std::move( rOther.get_deleter() ) ), m_pObject( rOther.release() )
	{
	}

	SIRUniquePtr& operator=( const SIRUniquePtr& ) = delete;

	SIRUniquePtr& operator=( SIRUniquePtr&& rOther ) noexcept( std::is_nothrow_move_assignable<TDeleter>::value );

	template <typename U, typename UDeleter,
		typename std::enable_if<!std::is_array<U>::value && std::is_convertible<U *, T *>::value
			&& std::is_nothrow_assignable<TDeleter&, UDeleter&&>::value, int>::type = 0>
	SIRUniquePtr& operator=( SIRUniquePtr<U, UDeleter>&& rOther ) noexcept;

	SIRUniquePtr& operator=( std::nullptr_t ) noexcept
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

	constexpr TDeleter& getDeleter( void ) noexcept
	{
		return SIRUniqueDeleterStorage<TDeleter>::getDeleter();
	}

	constexpr const TDeleter& getDeleter( void ) const noexcept
	{
		return SIRUniqueDeleterStorage<TDeleter>::getDeleter();
	}

	constexpr T *release( void ) noexcept;

	void reset( T *pObject = nullptr ) noexcept;

	constexpr TDeleter& get_deleter( void ) noexcept
	{
		return getDeleter();
	}

	constexpr const TDeleter& get_deleter( void ) const noexcept
	{
		return getDeleter();
	}

	void swap( SIRUniquePtr& rOther ) noexcept;

	constexpr SIRObserverPtr<T> as_observer( void ) const & noexcept
	{
		return SIRObserverPtr<T>( m_pObject );
	}

	SIRObserverPtr<T> as_observer( void ) const && = delete;

private:
	T *m_pObject = nullptr;
};

template <typename T, typename TDeleter>
inline SIRUniquePtr<T, TDeleter>& SIRUniquePtr<T, TDeleter>::operator=( SIRUniquePtr&& rOther ) noexcept( std::is_nothrow_move_assignable<TDeleter>::value )
{
	if ( this != &rOther ) {
		reset();
		this->getDeleter() = std::move( rOther.getDeleter() );
		m_pObject = rOther.release();
	}
	return *this;
}

template <typename T, typename TDeleter>
constexpr T *SIRUniquePtr<T, TDeleter>::release( void ) noexcept
{
	T *pObject = m_pObject;
	m_pObject = nullptr;
	return pObject;
}

template <typename T, typename TDeleter>
inline void SIRUniquePtr<T, TDeleter>::reset( T *pObject ) noexcept
{
	static_assert( std::is_nothrow_invocable<TDeleter&, T *>::value, "Unique deletion must not throw" );
	if ( m_pObject == pObject ) {
		return;
	}
	T *pPrevious = m_pObject;
	m_pObject = pObject;
	if ( pPrevious != nullptr ) {
		getDeleter()( pPrevious );
	}
}

template <typename T, typename TDeleter>
inline void SIRUniquePtr<T, TDeleter>::swap( SIRUniquePtr& rOther ) noexcept
{
	static_assert( std::is_nothrow_swappable<TDeleter>::value, "Unique deleter swap must not throw" );
	using std::swap;
	swap( getDeleter(), rOther.getDeleter() );
	swap( m_pObject, rOther.m_pObject );
}

template <typename T, typename TDeleter>
template <typename U, typename UDeleter,
	typename std::enable_if<!std::is_array<U>::value && std::is_convertible<U *, T *>::value
		&& std::is_nothrow_assignable<TDeleter&, UDeleter&&>::value, int>::type>
inline SIRUniquePtr<T, TDeleter>& SIRUniquePtr<T, TDeleter>::operator=( SIRUniquePtr<U, UDeleter>&& rOther ) noexcept
{
	reset();
	get_deleter() = std::move( rOther.get_deleter() );
	m_pObject = rOther.release();
	return *this;
}

template <typename T, typename TDeleter>
class SIRUniquePtr<T[], TDeleter>
{
public:
	using element_type = T;
	using pointer = T *;
	using deleter_type = TDeleter;

	constexpr SIRUniquePtr( void ) noexcept( std::is_nothrow_default_constructible<TDeleter>::value ) = default;
	SIRUniquePtr( const SIRUniquePtr& ) = delete;
	SIRUniquePtr& operator=( const SIRUniquePtr& ) = delete;
	SIRUniquePtr( SIRUniquePtr&& ) = default;
	SIRUniquePtr& operator=( SIRUniquePtr&& ) = default;

	constexpr SIRUniquePtr( T *pObject, const TDeleter& rDeleter ) noexcept( std::is_nothrow_copy_constructible<TDeleter>::value )
		: m_Owner( pObject, rDeleter )
	{
	}

	constexpr SIRUniquePtr( T *pObject, TDeleter&& rDeleter ) noexcept( std::is_nothrow_move_constructible<TDeleter>::value )
		: m_Owner( pObject, std::move( rDeleter ) )
	{
	}

	template <typename U, typename std::enable_if<!std::is_convertible<U (*)[], T (*)[]>::value, int>::type = 0>
	SIRUniquePtr( U *, const TDeleter& ) = delete;

	template <typename U, typename std::enable_if<!std::is_convertible<U (*)[], T (*)[]>::value, int>::type = 0>
	SIRUniquePtr( U *, TDeleter&& ) = delete;

	constexpr T *get( void ) const noexcept
	{
		return m_Owner.get();
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return get() != nullptr;
	}

	constexpr bool is_valid( void ) const noexcept
	{
		return get() != nullptr;
	}

	constexpr bool try_get( T *& rpObject ) const noexcept
	{
		rpObject = get();
		return rpObject != nullptr;
	}

	constexpr T& operator[]( size_t iIndex ) const
	{
		SIR_CHECK( get() != nullptr && "SIRUniquePtr<T[]>: null array" );
		return get()[iIndex];
	}

	constexpr TDeleter& get_deleter( void ) noexcept
	{
		return m_Owner.get_deleter();
	}

	constexpr const TDeleter& get_deleter( void ) const noexcept
	{
		return m_Owner.get_deleter();
	}

	constexpr T *release( void ) noexcept
	{
		return m_Owner.release();
	}

	void reset( T *pObject = nullptr ) noexcept
	{
		m_Owner.reset( pObject );
	}

	template <typename U, typename std::enable_if<!std::is_convertible<U (*)[], T (*)[]>::value, int>::type = 0>
	void reset( U * ) = delete;

	void swap( SIRUniquePtr& rOther ) noexcept
	{
		m_Owner.swap( rOther.m_Owner );
	}

	SIRUniquePtr& operator=( std::nullptr_t ) noexcept
	{
		reset();
		return *this;
	}

	constexpr bool operator==( std::nullptr_t ) const noexcept
	{
		return get() == nullptr;
	}

	constexpr bool operator!=( std::nullptr_t ) const noexcept
	{
		return get() != nullptr;
	}

	friend constexpr bool operator==( std::nullptr_t, const SIRUniquePtr& rOwner ) noexcept
	{
		return rOwner == nullptr;
	}

	friend constexpr bool operator!=( std::nullptr_t, const SIRUniquePtr& rOwner ) noexcept
	{
		return rOwner != nullptr;
	}

private:
	SIRUniquePtr<T, TDeleter> m_Owner;
};

// Explicit adoption preserves the caller's deletion policy.
template <typename T, typename TDeleter>
inline SIRUniquePtr<T, TDeleter> SIRAdoptUnique( T *pObject, TDeleter rDeleter ) noexcept( std::is_nothrow_move_constructible<TDeleter>::value )
{
	return SIRUniquePtr<T, TDeleter>( pObject, std::move( rDeleter ) );
}

// The allocator and deleter must describe the same allocation domain.
template <typename T, typename Allocator, typename TDeleter, typename... TArgs>
bool SIRTryMakeUnique( Allocator& rAllocator, SIRUniquePtr<T, TDeleter>& rOutput, TArgs&&...rArgs ) noexcept
{
	static_assert( std::is_nothrow_constructible<T, TArgs&&...>::value, "Unique construction must not throw" );
	static_assert( std::is_nothrow_invocable<TDeleter&, T *>::value, "Unique deletion must not throw" );
	static_assert( noexcept( rAllocator.alloc( sizeof( T ), alignof( T ) ) ), "Unique allocation must not throw" );
	void *pMemory = rAllocator.alloc( sizeof( T ), alignof( T ) );
	if ( pMemory == nullptr ) {
		return false;
	}
	rOutput.reset( ::new ( pMemory ) T( std::forward<TArgs>( rArgs )... ) );
	return true;
}

template <typename T, typename Allocator, typename TDeleter, typename... TArgs>
SIRUniquePtr<T, TDeleter> SIRMakeUnique( Allocator& rAllocator, TDeleter rDeleter, TArgs&&...rArgs )
{
	SIRUniquePtr<T, TDeleter> result( nullptr, std::move( rDeleter ) );
	SIR_CHECK( SIRTryMakeUnique( rAllocator, result, std::forward<TArgs>( rArgs )... ) && "SIRMakeUnique: allocation failed" );
	return result;
}

// Explicit callback adapter for native allocators whose alloc() declaration is not noexcept.
// Callback and deleter must use the same heap/context and honor requested alignment.
template <typename T, typename TDeleter, typename... TArgs>
bool SIRTryMakeUnique( void *pContext, void *( *pAllocate )( void *, size_t, size_t ) noexcept,
	SIRUniquePtr<T, TDeleter>& rOutput, TArgs&&...rArgs ) noexcept
{
	static_assert( std::is_nothrow_constructible<T, TArgs&&...>::value, "Unique construction must not throw" );
	static_assert( std::is_nothrow_invocable<TDeleter&, T *>::value, "Unique deletion must not throw" );
	if ( pAllocate == nullptr ) {
		return false;
	}
	void *pMemory = pAllocate( pContext, sizeof( T ), alignof( T ) );
	if ( pMemory == nullptr ) {
		return false;
	}
	rOutput.reset( ::new ( pMemory ) T( std::forward<TArgs>( rArgs )... ) );
	return true;
}

template <typename T, typename TDeleter, typename... TArgs>
SIRUniquePtr<T, TDeleter> SIRMakeUnique( void *pContext, void *( *pAllocate )( void *, size_t, size_t ) noexcept,
	TDeleter rDeleter, TArgs&&...rArgs )
{
	SIRUniquePtr<T, TDeleter> result( nullptr, std::move( rDeleter ) );
	SIR_CHECK( SIRTryMakeUnique( pContext, pAllocate, result, std::forward<TArgs>( rArgs )... ) && "SIRMakeUnique: allocation failed" );
	return result;
}

template <typename T, typename... TArgs, typename std::enable_if<!std::is_array<T>::value, int>::type = 0>
bool SIRTryMakeUnique( SIRUniquePtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	T *pObject = sirConstructHeapObject<T>( getDefaultHeap(), std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	rOutput.reset( pObject );
	return true;
}

template <typename T, typename... TArgs, typename std::enable_if<std::is_nothrow_constructible<T, TArgs&&...>::value && !std::is_array<T>::value, int>::type = 0>
SIRUniquePtr<T> SIRMakeUnique( TArgs&&...rArgs )
{
	SIRUniquePtr<T> result;
	SIR_CHECK( SIRTryMakeUnique( result, std::forward<TArgs>( rArgs )... ) && "SIRMakeUnique: default heap allocation failed" );
	return result;
}

template <typename T, typename... TArgs>
bool SIRTryMakeUniqueInHeap( SIRGeneralHeap& rHeap, SIRUniquePtr<T, SIRHeapDeleter<T>>& rOutput, TArgs&&...rArgs ) noexcept
{
	T *pObject = sirConstructHeapObject<T>( rHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	SIRUniquePtr<T, SIRHeapDeleter<T>> result( pObject, SIRHeapDeleter<T>{ &rHeap } );
	rOutput.swap( result );
	return true;
}

template <typename T, typename... TArgs>
bool SIRTryMakeUniqueWithFallback( SIRGeneralHeap& rPrimary, SIRGeneralHeap& rFallback,
	SIRUniquePtr<T, SIRHeapDeleter<T>>& rOutput, TArgs&&...rArgs ) noexcept
{
	if ( !sirPointerSameBudget( rPrimary, rFallback ) ) {
		return false;
	}
	if ( SIRTryMakeUniqueInHeap( rPrimary, rOutput, std::forward<TArgs>( rArgs )... ) ) {
		return true;
	}
	return SIRTryMakeUniqueInHeap( rFallback, rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T>
bool SIRTryMakeUniqueArray( size_t nCount, SIRUniquePtr<T[]>& rOutput ) noexcept
{
	static_assert( std::is_nothrow_default_constructible<T>::value, "Array construction must not throw" );
	if ( nCount == 0 || nCount > SIZE_MAX / sizeof( T ) ) {
		return false;
	}
	void *pStorage = sirPointerAllocate( getDefaultHeap(), nCount * sizeof( T ), alignof( T ) );
	if ( pStorage == nullptr ) {
		return false;
	}
	T *pArray = ::new ( pStorage ) T[nCount]();
	SIRUniquePtr<T[]> result( pArray, SIRDefaultHeapDeleter<T[]>{ nCount } );
	rOutput.swap( result );
	return true;
}

template <typename T>
bool SIRTryMakeUniqueArrayInHeap( SIRGeneralHeap& rHeap, size_t nCount, SIRUniquePtr<T[], SIRHeapDeleter<T[]>>& rOutput ) noexcept
{
	static_assert( std::is_nothrow_default_constructible<T>::value, "Array construction must not throw" );
	if ( nCount == 0 || nCount > SIZE_MAX / sizeof( T ) ) {
		return false;
	}
	void *pStorage = sirPointerAllocate( rHeap, nCount * sizeof( T ), alignof( T ) );
	if ( pStorage == nullptr ) {
		return false;
	}
	T *pArray = ::new ( pStorage ) T[nCount]();
	SIRUniquePtr<T[], SIRHeapDeleter<T[]>> result( pArray, SIRHeapDeleter<T[]>{ &rHeap, nCount } );
	rOutput.swap( result );
	return true;
}

template <typename T>
bool SIRTryMakeUniqueArrayWithFallback( SIRGeneralHeap& rPrimary, SIRGeneralHeap& rFallback, size_t nCount,
	SIRUniquePtr<T[], SIRHeapDeleter<T[]>>& rOutput ) noexcept
{
	if ( !sirPointerSameBudget( rPrimary, rFallback ) ) {
		return false;
	}
	return SIRTryMakeUniqueArrayInHeap( rPrimary, nCount, rOutput ) || SIRTryMakeUniqueArrayInHeap( rFallback, nCount, rOutput );
}

#endif // __SIR_UNIQUEPTR_H__
