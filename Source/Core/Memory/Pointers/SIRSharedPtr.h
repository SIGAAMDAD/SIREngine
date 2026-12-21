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

#ifndef __SIR_SHAREDPTR_H__
#define __SIR_SHAREDPTR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRAlgorithms.h>
#include <Core/Memory/Pointers/SIRPointerAccess.h>
#include <Core/Memory/Pointers/SIRObserverPtr.h>

#include <Core/Base/SIRAssertCore.h>

#include <atomic>

#include <limits.h>
#include <new>
#include <stdlib.h>
#include <Core/Memory/Pointers/SIRPointerHeap.h>
#include <type_traits>
#include <utility>

// Ownership allocations are explicitly supplied by the caller. The allocator
// context and its backing heap must outlive every strong and weak reference.
// The callbacks must support the requested size and alignment, and return
// nullptr rather than throwing on allocation failure.
struct SIRSharedAllocationCallbacks
{
	void *pContext;
	void *( *pAllocate )( void *pContext, size_t nBytes, size_t nAlignment ) noexcept;
	void ( *pDeallocate )( void *pContext, void *pMemory ) noexcept;
};

SIRSharedAllocationCallbacks getSharedAllocationCallbacks( SIRGeneralHeap& rHeap ) noexcept;
SIRSharedAllocationCallbacks getDefaultSharedAllocationCallbacks( void ) noexcept;

// std::atomic is the engine's only atomic implementation used by these wrappers.
class SIRSharedAtomicCounter
{
public:
	constexpr explicit SIRSharedAtomicCounter( uint32_t nInitial ) noexcept
		: m_nCount( nInitial )
	{
	}

	SIRSharedAtomicCounter( const SIRSharedAtomicCounter& ) = delete;
	SIRSharedAtomicCounter& operator=( const SIRSharedAtomicCounter& ) = delete;

	uint32_t get( void ) const noexcept
	{
		return m_nCount.load( std::memory_order_acquire );
	}

	void add( void );

	bool try_add( void ) noexcept;

	bool release( void );

	bool tryAdd( void ) noexcept
	{
		return try_add();
	}

private:
	std::atomic<uint32_t> m_nCount;
};

inline void SIRSharedAtomicCounter::add( void )
{
	// An existing owner guarantees that the count cannot already be zero.
	// Weak promotion still uses tryAdd() to reject an expired object.
	const uint32_t nPrevious = m_nCount.fetch_add( 1, std::memory_order_relaxed );
	if ( nPrevious == 0 || nPrevious == UINT32_MAX ) {
		SIR_CHECK( false && "SIRSharedCounter: invalid reference count" );
	}
}

inline bool SIRSharedAtomicCounter::try_add( void ) noexcept
{
	uint32_t nCurrent = m_nCount.load( std::memory_order_relaxed );
	while ( nCurrent != 0 ) {
		if ( nCurrent == UINT32_MAX ) {
			return false;
		}
		if ( m_nCount.compare_exchange_weak( nCurrent, nCurrent + 1, std::memory_order_acquire, std::memory_order_relaxed ) ) {
			return true;
		}
	}
	return false;
}

inline bool SIRSharedAtomicCounter::release( void )
{
	const uint32_t nOld = m_nCount.fetch_sub( 1, std::memory_order_acq_rel );
	if ( nOld == 0 ) {
		SIR_CHECK( false && "SIRSharedCounter: invalid reference count" );
	}
	return nOld == 1;
}

// Single-thread-only ownership. Copies, weak lock, and destruction must all
// occur on the same thread (or under external serialization).
class SIRSharedLocalCounter
{
public:
	constexpr explicit SIRSharedLocalCounter( uint32_t nInitial ) noexcept
		: m_nCount( nInitial )
	{
	}

	SIRSharedLocalCounter( const SIRSharedLocalCounter& ) = delete;
	SIRSharedLocalCounter& operator=( const SIRSharedLocalCounter& ) = delete;

	constexpr uint32_t get( void ) const noexcept
	{
		return m_nCount;
	}

	constexpr void add( void )
	{
		if ( !try_add() ) {
			SIR_CHECK( false && "SIRSharedCounter: invalid reference count" );
		}
	}

	constexpr bool try_add( void ) noexcept;

	constexpr bool release( void );

	constexpr bool tryAdd( void ) noexcept
	{
		return try_add();
	}

private:
	uint32_t m_nCount;
};

constexpr bool SIRSharedLocalCounter::try_add( void ) noexcept
{
	if ( m_nCount == 0 ) {
		return false;
	}
	if ( m_nCount == UINT32_MAX ) {
		return false;
	}
	++m_nCount;
	return true;
}

constexpr bool SIRSharedLocalCounter::release( void )
{
	if ( m_nCount == 0 ) {
		SIR_CHECK( false && "SIRSharedCounter: invalid reference count" );
	}
	--m_nCount;
	return m_nCount == 0;
}

template <typename T>
class SIRSharedDeleterIdentity
{
public:
	inline static const unsigned char s_nIdentity = 0;
};

template <typename TCounter>
class SIRSharedControlBlock
{
public:
	typedef void ( *sirDestroyCallback_t )( SIRSharedControlBlock *pBlock ) noexcept;
	typedef void *( *sirDeleterQuery_t )( SIRSharedControlBlock *pBlock, const void *pIdentity ) noexcept;

	struct BlockOperations
	{
		sirDestroyCallback_t pDestroy;
		sirDeleterQuery_t pQuery;
	};

	// rOperations must have static storage duration.
	constexpr SIRSharedControlBlock( sirDestroyCallback_t pDestroyObject, const BlockOperations& rOperations ) noexcept
		: m_Strong( 1 ),
		  m_Weak( 1 ),
		  m_pDestroyObject( pDestroyObject ),
		  m_pOperations( &rOperations )
	{
	}

	SIRSharedControlBlock( sirDestroyCallback_t, BlockOperations&& ) = delete;
	SIRSharedControlBlock( const SIRSharedControlBlock& ) = delete;
	SIRSharedControlBlock& operator=( const SIRSharedControlBlock& ) = delete;

	constexpr uint32_t strongCount( void ) const noexcept
	{
		return m_Strong.get();
	}

	constexpr void addStrong( void ) noexcept
	{
		m_Strong.add();
	}

	constexpr bool try_add_strong( void ) noexcept
	{
		return m_Strong.try_add();
	}

	constexpr bool tryAddStrong( void ) noexcept
	{
		return try_add_strong();
	}

	constexpr void releaseStrong( void ) noexcept;

	constexpr void addWeak( void ) noexcept
	{
		m_Weak.add();
	}

	constexpr void releaseWeak( void ) noexcept
	{
		if ( m_Weak.release() ) {
			m_pOperations->pDestroy( this );
		}
	}

	constexpr void *query_deleter( const void *pIdentity ) noexcept
	{
		return m_pOperations->pQuery != nullptr ? m_pOperations->pQuery( this, pIdentity ) : nullptr;
	}

private:
	TCounter m_Strong;
	TCounter m_Weak;
	sirDestroyCallback_t m_pDestroyObject;
	const BlockOperations *m_pOperations;
};

template <typename TCounter>
constexpr void SIRSharedControlBlock<TCounter>::releaseStrong( void ) noexcept
{
	if ( m_Strong.release() ) {
		m_pDestroyObject( this );
		releaseWeak(); // Drop the implicit weak ownership of the strong group.
	}
}

template <typename T, typename TCounter>
class SIRSharedObjectBlock final : public SIRSharedControlBlock<TCounter>
{
public:
	template <typename... TArgs>
	explicit SIRSharedObjectBlock( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs ) noexcept( std::is_nothrow_constructible<T, TArgs&&...>::value )
		: SIRSharedControlBlock<TCounter>( &SIRSharedObjectBlock::destroyObject, s_Operations ),
		  m_pAllocatorContext( rCallbacks.pContext ),
		  m_pDeallocate( rCallbacks.pDeallocate )
	{
		::new ( m_szStorage ) T( std::forward<TArgs>( rArgs )... );
	}

	T *get( void ) noexcept
	{
		return std::launder( reinterpret_cast<T *>( m_szStorage ) );
	}

private:
	static void destroyObject( SIRSharedControlBlock<TCounter> *pBase ) noexcept
	{
		SIRSharedObjectBlock *pBlock = static_cast<SIRSharedObjectBlock *>( pBase );
		pBlock->get()->~T();
	}

	static void destroyBlock( SIRSharedControlBlock<TCounter> *pBase ) noexcept;

	inline static constexpr typename SIRSharedControlBlock<TCounter>::BlockOperations s_Operations{ &destroyBlock, nullptr };

	void *m_pAllocatorContext;
	void ( *m_pDeallocate )( void *, void * ) noexcept;
	alignas( T ) unsigned char m_szStorage[sizeof( T )];
};

template <typename T, typename TCounter>
inline void SIRSharedObjectBlock<T, TCounter>::destroyBlock( SIRSharedControlBlock<TCounter> *pBase ) noexcept
{
	SIRSharedObjectBlock *pBlock = static_cast<SIRSharedObjectBlock *>( pBase );
	void *pContext = pBlock->m_pAllocatorContext;
	void ( *pDeallocate )( void *, void * ) noexcept = pBlock->m_pDeallocate;
	pBlock->~SIRSharedObjectBlock();
	pDeallocate( pContext, pBlock );
}

// External allocation ownership: the object and its control block are distinct.
template <typename T, typename TCounter, typename TDeleter>
class SIRSharedExternalBlock final : public SIRSharedControlBlock<TCounter>
{
public:
	template <typename UDeleter>
	SIRSharedExternalBlock( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, UDeleter&& rDeleter ) noexcept
		: SIRSharedControlBlock<TCounter>( &destroyObject, s_Operations ),
		  m_pObject( pObject ), m_pAllocatorContext( rCallbacks.pContext ), m_pDeallocate( rCallbacks.pDeallocate ),
		  m_Deleter( std::forward<UDeleter>( rDeleter ) )
	{
	}

private:
	static void destroyObject( SIRSharedControlBlock<TCounter> *pBase ) noexcept
	{
		SIRSharedExternalBlock *pBlock = static_cast<SIRSharedExternalBlock *>( pBase );
		pBlock->m_Deleter( pBlock->m_pObject );
	}

	static void destroyBlock( SIRSharedControlBlock<TCounter> *pBase ) noexcept;

	static void *queryDeleter( SIRSharedControlBlock<TCounter> *pBase, const void *pIdentity ) noexcept;

	inline static constexpr typename SIRSharedControlBlock<TCounter>::BlockOperations s_Operations{ &destroyBlock, &queryDeleter };

	T *m_pObject;
	void *m_pAllocatorContext;
	void ( *m_pDeallocate )( void *, void * ) noexcept;
	TDeleter m_Deleter;
};

template <typename T, typename TCounter, typename TDeleter>
inline void SIRSharedExternalBlock<T, TCounter, TDeleter>::destroyBlock( SIRSharedControlBlock<TCounter> *pBase ) noexcept
{
	SIRSharedExternalBlock *pBlock = static_cast<SIRSharedExternalBlock *>( pBase );
	void *pContext = pBlock->m_pAllocatorContext;
	void ( *pDeallocate )( void *, void * ) noexcept = pBlock->m_pDeallocate;
	pBlock->~SIRSharedExternalBlock();
	pDeallocate( pContext, pBlock );
}

template <typename T, typename TCounter, typename TDeleter>
inline void *SIRSharedExternalBlock<T, TCounter, TDeleter>::queryDeleter( SIRSharedControlBlock<TCounter> *pBase, const void *pIdentity ) noexcept
{
	if ( pIdentity != &SIRSharedDeleterIdentity<TDeleter>::s_nIdentity ) {
		return nullptr;
	}
	return &static_cast<SIRSharedExternalBlock *>( pBase )->m_Deleter;
}

template <typename T, typename TCounter>
class SIRBasicEnableSharedFromThis;

class SIRSharedFactory;

template <typename T, typename TCounter>
class SIRBasicWeakPtr;

template <typename T, typename TCounter>
class SIRBasicSharedPtr : public SIRPointerAccess<SIRBasicSharedPtr<T, TCounter>, T>
{
public:
	constexpr SIRBasicSharedPtr( void ) noexcept
		: m_pObject( nullptr ),
		  m_pControl( nullptr )
	{
	}

	constexpr SIRBasicSharedPtr( const SIRBasicSharedPtr& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		retain();
	}

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	constexpr SIRBasicSharedPtr( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		retain();
	}

	constexpr SIRBasicSharedPtr( SIRBasicSharedPtr&& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		rOther.clear();
	}

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	constexpr SIRBasicSharedPtr( SIRBasicSharedPtr<U, TCounter>&& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		rOther.clear();
	}

	template <typename U>
	constexpr SIRBasicSharedPtr( const SIRBasicSharedPtr<U, TCounter>& rOwner, T *pAlias ) noexcept
		: m_pObject( pAlias ), m_pControl( rOwner.m_pControl )
	{
		retain();
	}

	template <typename U>
	constexpr SIRBasicSharedPtr( SIRBasicSharedPtr<U, TCounter>&& rOwner, T *pAlias ) noexcept
		: m_pObject( pAlias ), m_pControl( rOwner.m_pControl )
	{
		rOwner.clear();
	}

	constexpr SIRBasicSharedPtr( std::nullptr_t ) noexcept : SIRBasicSharedPtr()
	{
	}

	~SIRBasicSharedPtr( void ) noexcept
	{
		reset();
	}

	SIRBasicSharedPtr& operator=( const SIRBasicSharedPtr& rOther ) noexcept;

	SIRBasicSharedPtr& operator=( SIRBasicSharedPtr&& rOther ) noexcept;

	SIRBasicSharedPtr& operator=( std::nullptr_t ) noexcept
	{
		reset();
		return *this;
	}

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicSharedPtr& operator=( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept;

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicSharedPtr& operator=( SIRBasicSharedPtr<U, TCounter>&& rOther ) noexcept;

	constexpr T *get( void ) const noexcept
	{
		return m_pObject;
	}

	constexpr explicit operator bool( void ) const noexcept
	{
		return isValid();
	}

	constexpr bool isValid( void ) const noexcept
	{
		return m_pObject != nullptr;
	}

	constexpr uint32_t useCount( void ) const noexcept
	{
		return m_pControl != nullptr ? m_pControl->strongCount() : 0;
	}

	void reset( void ) noexcept;

	constexpr void swap( SIRBasicSharedPtr& rOther ) noexcept;

	constexpr uint32_t use_count( void ) const noexcept
	{
		return useCount();
	}

	constexpr bool unique( void ) const noexcept
	{
		return useCount() == 1;
	}

	template <typename U>
	constexpr bool owner_equal( const SIRBasicSharedPtr<U, TCounter>& rOther ) const noexcept
	{
		return m_pControl == rOther.m_pControl;
	}

	template <typename U>
	constexpr bool owner_equal( const SIRBasicWeakPtr<U, TCounter>& rOther ) const noexcept
	{
		return m_pControl == rOther.m_pControl;
	}

	template <typename U>
	constexpr bool owner_before( const SIRBasicSharedPtr<U, TCounter>& rOther ) const noexcept
	{
		return std::less<SIRSharedControlBlock<TCounter> *>{}( m_pControl, rOther.m_pControl );
	}

	template <typename U>
	constexpr bool owner_before( const SIRBasicWeakPtr<U, TCounter>& rOther ) const noexcept
	{
		return std::less<SIRSharedControlBlock<TCounter> *>{}( m_pControl, rOther.m_pControl );
	}

	size_t owner_hash( void ) const noexcept
	{
		return std::hash<SIRSharedControlBlock<TCounter> *>{}( m_pControl );
	}

	template <typename TDeleter>
	TDeleter *get_deleter( void ) const noexcept
	{
		using Deleter = typename std::remove_cv<TDeleter>::type;
		return m_pControl != nullptr ? static_cast<TDeleter *>( m_pControl->query_deleter( &SIRSharedDeleterIdentity<Deleter>::s_nIdentity ) ) : nullptr;
	}

	constexpr SIRObserverPtr<T> as_observer( void ) const & noexcept
	{
		return SIRObserverPtr<T>( m_pObject );
	}

	SIRObserverPtr<T> as_observer( void ) const && = delete;

	template <typename... TArgs>
	bool try_reset( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs ) noexcept;

private:
	friend class SIRSharedFactory;
	template <typename U, typename UCounter>
	friend class SIRBasicSharedPtr;
	template <typename U, typename UCounter>
	friend class SIRBasicWeakPtr;

	constexpr SIRBasicSharedPtr( T *pObject, SIRSharedControlBlock<TCounter> *pControl ) noexcept
		: m_pObject( pObject ),
		  m_pControl( pControl )
	{
	}

	constexpr void retain( void ) noexcept
	{
		if ( m_pControl != nullptr ) {
			m_pControl->addStrong();
		}
	}

	constexpr void clear( void ) noexcept
	{
		m_pObject = nullptr;
		m_pControl = nullptr;
	}

	T *m_pObject;
	SIRSharedControlBlock<TCounter> *m_pControl;
};

template <typename T, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter>& SIRBasicSharedPtr<T, TCounter>::operator=( const SIRBasicSharedPtr& rOther ) noexcept
{
	if ( m_pControl == rOther.m_pControl && m_pObject == rOther.m_pObject ) {
		return *this;
	}

	SIRBasicSharedPtr copy( rOther );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter>& SIRBasicSharedPtr<T, TCounter>::operator=( SIRBasicSharedPtr&& rOther ) noexcept
{
	if ( this != &rOther ) {
		reset();
		m_pObject = rOther.m_pObject;
		m_pControl = rOther.m_pControl;
		rOther.clear();
	}
	return *this;
}

template <typename T, typename TCounter>
inline void SIRBasicSharedPtr<T, TCounter>::reset( void ) noexcept
{
	SIRSharedControlBlock<TCounter> *pControl = m_pControl;
	clear();
	if ( pControl != nullptr ) {
		pControl->releaseStrong();
	}
}

template <typename T, typename TCounter>
constexpr void SIRBasicSharedPtr<T, TCounter>::swap( SIRBasicSharedPtr& rOther ) noexcept
{
	T *pObject = m_pObject;
	m_pObject = rOther.m_pObject;
	rOther.m_pObject = pObject;
	SIRSharedControlBlock<TCounter> *pControl = m_pControl;
	m_pControl = rOther.m_pControl;
	rOther.m_pControl = pControl;
}

template <typename T, typename TCounter>
template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type>
inline SIRBasicSharedPtr<T, TCounter>& SIRBasicSharedPtr<T, TCounter>::operator=( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
{
	SIRBasicSharedPtr copy( rOther );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type>
inline SIRBasicSharedPtr<T, TCounter>& SIRBasicSharedPtr<T, TCounter>::operator=( SIRBasicSharedPtr<U, TCounter>&& rOther ) noexcept
{
	SIRBasicSharedPtr copy( std::move( rOther ) );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
class SIRBasicWeakPtr
{
public:
	using element_type = T;
	using pointer = T *;
	constexpr SIRBasicWeakPtr( void ) noexcept
		: m_pObject( nullptr ),
		  m_pControl( nullptr )
	{
	}

	constexpr SIRBasicWeakPtr( const SIRBasicWeakPtr& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		retain();
	}

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicWeakPtr( const SIRBasicWeakPtr<U, TCounter>& rOther );

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	constexpr SIRBasicWeakPtr( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		retain();
	}

	constexpr SIRBasicWeakPtr( SIRBasicWeakPtr&& rOther ) noexcept
		: m_pObject( rOther.m_pObject ),
		  m_pControl( rOther.m_pControl )
	{
		rOther.clear();
	}

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicWeakPtr( SIRBasicWeakPtr<U, TCounter>&& rOther )
		: SIRBasicWeakPtr( static_cast<const SIRBasicWeakPtr<U, TCounter>&>( rOther ) )
	{
		rOther.reset();
	}

	~SIRBasicWeakPtr( void ) noexcept
	{
		reset();
	}

	SIRBasicWeakPtr& operator=( const SIRBasicWeakPtr& rOther ) noexcept;

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicWeakPtr& operator=( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept;

	SIRBasicWeakPtr& operator=( SIRBasicWeakPtr&& rOther ) noexcept;

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicWeakPtr& operator=( const SIRBasicWeakPtr<U, TCounter>& rOther );

	template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type = 0>
	SIRBasicWeakPtr& operator=( SIRBasicWeakPtr<U, TCounter>&& rOther );

	constexpr bool expired( void ) const noexcept
	{
		return useCount() == 0;
	}

	constexpr uint32_t useCount( void ) const noexcept
	{
		return m_pControl != nullptr ? m_pControl->strongCount() : 0;
	}

	SIRBasicSharedPtr<T, TCounter> lock( void ) const noexcept;

	void reset( void ) noexcept;

	constexpr void swap( SIRBasicWeakPtr& rOther ) noexcept;

	constexpr uint32_t use_count( void ) const noexcept
	{
		return useCount();
	}

	bool try_lock( SIRBasicSharedPtr<T, TCounter>& rOutput ) const noexcept;

	SIRBasicSharedPtr<T, TCounter> lock_checked( void ) const;

	template <typename U>
	constexpr bool owner_equal( const SIRBasicWeakPtr<U, TCounter>& rOther ) const noexcept
	{
		return m_pControl == rOther.m_pControl;
	}

	template <typename U>
	constexpr bool owner_equal( const SIRBasicSharedPtr<U, TCounter>& rOther ) const noexcept
	{
		return m_pControl == rOther.m_pControl;
	}

	template <typename U>
	constexpr bool owner_before( const SIRBasicWeakPtr<U, TCounter>& rOther ) const noexcept
	{
		return std::less<SIRSharedControlBlock<TCounter> *>{}( m_pControl, rOther.m_pControl );
	}

	template <typename U>
	constexpr bool owner_before( const SIRBasicSharedPtr<U, TCounter>& rOther ) const noexcept
	{
		return std::less<SIRSharedControlBlock<TCounter> *>{}( m_pControl, rOther.m_pControl );
	}

	size_t owner_hash( void ) const noexcept
	{
		return std::hash<SIRSharedControlBlock<TCounter> *>{}( m_pControl );
	}

private:
	template <typename U, typename UCounter>
	friend class SIRBasicSharedPtr;
	template <typename U, typename UCounter>
	friend class SIRBasicWeakPtr;

	constexpr void retain( void ) noexcept
	{
		if ( m_pControl != nullptr ) {
			m_pControl->addWeak();
		}
	}

	constexpr void clear( void ) noexcept
	{
		m_pObject = nullptr;
		m_pControl = nullptr;
	}

	T *m_pObject;
	SIRSharedControlBlock<TCounter> *m_pControl;
};

template <typename T, typename TCounter>
template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type>
inline SIRBasicWeakPtr<T, TCounter>::SIRBasicWeakPtr( const SIRBasicWeakPtr<U, TCounter>& rOther )
	: m_pObject( nullptr ), m_pControl( rOther.m_pControl )
{
	if constexpr ( std::is_same<typename std::remove_cv<U>::type, typename std::remove_cv<T>::type>::value ) {
		m_pObject = rOther.m_pObject;
	} else {
		const SIRBasicSharedPtr<U, TCounter> owner = rOther.lock();
		SIR_CHECK( ( owner.m_pControl != nullptr || rOther.expired() ) && "SIRWeakPtr: conversion cannot acquire a live owner" );
		m_pObject = owner.get();
	}
	retain();
}

template <typename T, typename TCounter>
inline SIRBasicWeakPtr<T, TCounter>& SIRBasicWeakPtr<T, TCounter>::operator=( const SIRBasicWeakPtr& rOther ) noexcept
{
	if ( m_pControl == rOther.m_pControl && m_pObject == rOther.m_pObject ) {
		return *this;
	}

	SIRBasicWeakPtr copy( rOther );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type>
inline SIRBasicWeakPtr<T, TCounter>& SIRBasicWeakPtr<T, TCounter>::operator=( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
{
	SIRBasicWeakPtr copy( rOther );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
inline SIRBasicWeakPtr<T, TCounter>& SIRBasicWeakPtr<T, TCounter>::operator=( SIRBasicWeakPtr&& rOther ) noexcept
{
	if ( this != &rOther ) {
		reset();
		m_pObject = rOther.m_pObject;
		m_pControl = rOther.m_pControl;
		rOther.clear();
	}
	return *this;
}

template <typename T, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter> SIRBasicWeakPtr<T, TCounter>::lock( void ) const noexcept
{
	if ( m_pControl == nullptr || !m_pControl->try_add_strong() ) {
		return {};
	}
	return SIRBasicSharedPtr<T, TCounter>( m_pObject, m_pControl );
}

template <typename T, typename TCounter>
inline void SIRBasicWeakPtr<T, TCounter>::reset( void ) noexcept
{
	SIRSharedControlBlock<TCounter> *pControl = m_pControl;
	clear();
	if ( pControl != nullptr ) {
		pControl->releaseWeak();
	}
}

template <typename T, typename TCounter>
constexpr void SIRBasicWeakPtr<T, TCounter>::swap( SIRBasicWeakPtr& rOther ) noexcept
{
	T *pObject = m_pObject;
	m_pObject = rOther.m_pObject;
	rOther.m_pObject = pObject;
	SIRSharedControlBlock<TCounter> *pControl = m_pControl;
	m_pControl = rOther.m_pControl;
	rOther.m_pControl = pControl;
}

template <typename T, typename TCounter>
template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type>
inline SIRBasicWeakPtr<T, TCounter>& SIRBasicWeakPtr<T, TCounter>::operator=( const SIRBasicWeakPtr<U, TCounter>& rOther )
{
	SIRBasicWeakPtr copy( rOther );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
template <typename U, typename std::enable_if<std::is_convertible<U *, T *>::value, int>::type>
inline SIRBasicWeakPtr<T, TCounter>& SIRBasicWeakPtr<T, TCounter>::operator=( SIRBasicWeakPtr<U, TCounter>&& rOther )
{
	SIRBasicWeakPtr copy( std::move( rOther ) );
	swap( copy );
	return *this;
}

template <typename T, typename TCounter>
inline bool SIRBasicWeakPtr<T, TCounter>::try_lock( SIRBasicSharedPtr<T, TCounter>& rOutput ) const noexcept
{
	SIRBasicSharedPtr<T, TCounter> owner = lock();
	if ( owner.m_pControl == nullptr ) {
		return false;
	}
	rOutput.swap( owner );
	return true;
}

template <typename T, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter> SIRBasicWeakPtr<T, TCounter>::lock_checked( void ) const
{
	SIRBasicSharedPtr<T, TCounter> owner;
	SIR_CHECK( try_lock( owner ) && "SIRWeakPtr::lock_checked: expired ownership" );
	return owner;
}

template <typename T, typename TCounter>
class SIRBasicEnableSharedFromThis
{
public:
	SIRBasicSharedPtr<T, TCounter> shared_from_this( void )
	{
		return m_Weak.lock_checked();
	}

	SIRBasicSharedPtr<const T, TCounter> shared_from_this( void ) const
	{
		return m_Weak.lock_checked();
	}

	SIRBasicWeakPtr<T, TCounter> weak_from_this( void ) noexcept
	{
		return m_Weak;
	}

	SIRBasicWeakPtr<const T, TCounter> weak_from_this( void ) const noexcept
	{
		return m_Weak;
	}

	bool try_shared_from_this( SIRBasicSharedPtr<T, TCounter>& rOutput ) noexcept
	{
		return m_Weak.try_lock( rOutput );
	}

	bool try_shared_from_this( SIRBasicSharedPtr<const T, TCounter>& rOutput ) const noexcept;

protected:
	constexpr SIRBasicEnableSharedFromThis( void ) noexcept = default;
	constexpr SIRBasicEnableSharedFromThis( const SIRBasicEnableSharedFromThis& ) noexcept
	{
	}

	constexpr SIRBasicEnableSharedFromThis& operator=( const SIRBasicEnableSharedFromThis& ) noexcept
	{
		return *this;
	}

	~SIRBasicEnableSharedFromThis() = default;

private:
	friend class SIRSharedFactory;

	friend SIRBasicEnableSharedFromThis *sirSharedFromThisBase( SIRBasicEnableSharedFromThis *pBase ) noexcept
	{
		return pBase;
	}

	SIRBasicWeakPtr<T, TCounter> m_Weak;
};

template <typename T, typename TCounter>
inline bool SIRBasicEnableSharedFromThis<T, TCounter>::try_shared_from_this( SIRBasicSharedPtr<const T, TCounter>& rOutput ) const noexcept
{
	SIRBasicSharedPtr<T, TCounter> owner;
	if ( !m_Weak.try_lock( owner ) ) {
		return false;
	}
	rOutput = std::move( owner );
	return true;
}

class SIRSharedFactory
{
public:
	SIRSharedFactory( void ) = delete;

	template <typename T, typename TCounter, typename... TArgs>
	static bool try_create( const SIRSharedAllocationCallbacks& rCallbacks, SIRBasicSharedPtr<T, TCounter>& rOutput, TArgs&&...rArgs ) noexcept;

	template <typename T, typename TCounter, typename... TArgs>
	static SIRBasicSharedPtr<T, TCounter> create( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs ) noexcept;

	template <typename T, typename TCounter, typename TDeleter>
	static bool try_adopt( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, TDeleter&& rDeleter,
		SIRBasicSharedPtr<T, TCounter>& rOutput ) noexcept;

private:
	template <typename T, typename U, typename UCounter>
	static bool base_has_owner( SIRBasicEnableSharedFromThis<U, UCounter> *pBase, T * ) noexcept;

	static bool base_has_owner( ... ) noexcept
	{
		return false;
	}

	template <typename T, typename = decltype( sirSharedFromThisBase( std::declval<T *>() ) )>
	static bool has_owner( T *pObject, int ) noexcept
	{
		return base_has_owner( sirSharedFromThisBase( pObject ), pObject );
	}

	template <typename T>
	static bool has_owner( T *, ... ) noexcept
	{
		return false;
	}

	template <typename T, typename TCounter, typename U>
	static void bind_base( const SIRBasicSharedPtr<T, TCounter>& rOwner, SIRBasicEnableSharedFromThis<U, TCounter> *pBase ) noexcept;

	template <typename T, typename TCounter>
	static void bind_base( const SIRBasicSharedPtr<T, TCounter>&, ... ) noexcept
	{
	}

	template <typename T, typename TCounter, typename = decltype( sirSharedFromThisBase( std::declval<T *>() ) )>
	static void bind( const SIRBasicSharedPtr<T, TCounter>& rOwner, int ) noexcept
	{
		bind_base( rOwner, sirSharedFromThisBase( rOwner.get() ) );
	}

	template <typename T, typename TCounter>
	static void bind( const SIRBasicSharedPtr<T, TCounter>&, ... ) noexcept
	{
	}
};

template <typename T, typename TCounter, typename... TArgs>
inline bool SIRSharedFactory::try_create( const SIRSharedAllocationCallbacks& rCallbacks, SIRBasicSharedPtr<T, TCounter>& rOutput, TArgs&&...rArgs ) noexcept
{
	static_assert( std::is_nothrow_constructible<T, TArgs&&...>::value, "Shared construction must not throw" );
	static_assert( std::is_nothrow_destructible<T>::value, "Shared destruction must not throw" );
	if ( rCallbacks.pAllocate == nullptr || rCallbacks.pDeallocate == nullptr ) {
		return false;
	}
	using SIRBlock = SIRSharedObjectBlock<T, TCounter>;
	void *pStorage = rCallbacks.pAllocate( rCallbacks.pContext, sizeof( SIRBlock ), alignof( SIRBlock ) );
	if ( pStorage == nullptr ) {
		return false;
	}
	if ( reinterpret_cast<uintptr_t>( pStorage ) % alignof( SIRBlock ) != 0 ) {
		rCallbacks.pDeallocate( rCallbacks.pContext, pStorage );
		return false;
	}
	SIRBlock *pBlock = ::new ( pStorage ) SIRBlock( rCallbacks, std::forward<TArgs>( rArgs )... );
	SIRBasicSharedPtr<T, TCounter> owner( pBlock->get(), pBlock );
	bind( owner, 0 );
	rOutput.swap( owner );
	return true;
}

template <typename T, typename TCounter, typename... TArgs>
inline SIRBasicSharedPtr<T, TCounter> SIRSharedFactory::create( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs ) noexcept
{
	SIRBasicSharedPtr<T, TCounter> result;
	try_create( rCallbacks, result, std::forward<TArgs>( rArgs )... );
	return result;
}

template <typename T, typename TCounter, typename TDeleter>
inline bool SIRSharedFactory::try_adopt( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, TDeleter&& rDeleter,
	SIRBasicSharedPtr<T, TCounter>& rOutput ) noexcept
{
	using Deleter = typename std::decay<TDeleter>::type;
	static_assert( std::is_nothrow_constructible<Deleter, TDeleter&&>::value, "Shared deleter construction must not throw" );
	static_assert( std::is_nothrow_invocable<Deleter&, T *>::value, "Shared deletion must not throw" );
	static_assert( std::is_nothrow_destructible<Deleter>::value, "Shared deleter destruction must not throw" );
	if ( pObject == nullptr || rOutput.get() == pObject ) {
		return false;
	}
	if ( rCallbacks.pAllocate == nullptr || rCallbacks.pDeallocate == nullptr ) {
		return false;
	}
	if ( has_owner( pObject, 0 ) ) {
		return false;
	}
	using SIRBlock = SIRSharedExternalBlock<T, TCounter, Deleter>;
	void *pStorage = rCallbacks.pAllocate( rCallbacks.pContext, sizeof( SIRBlock ), alignof( SIRBlock ) );
	if ( pStorage == nullptr ) {
		return false;
	}
	if ( reinterpret_cast<uintptr_t>( pStorage ) % alignof( SIRBlock ) != 0 ) {
		rCallbacks.pDeallocate( rCallbacks.pContext, pStorage );
		return false;
	}
	SIRBlock *pBlock = ::new ( pStorage ) SIRBlock( pObject, rCallbacks, std::forward<TDeleter>( rDeleter ) );
	SIRBasicSharedPtr<T, TCounter> owner( pObject, pBlock );
	bind( owner, 0 );
	rOutput.swap( owner );
	return true;
}

template <typename T, typename U, typename UCounter>
inline bool SIRSharedFactory::base_has_owner( SIRBasicEnableSharedFromThis<U, UCounter> *pBase, T * ) noexcept
{
	if constexpr ( std::is_convertible<T *, U *>::value ) {
		return !pBase->m_Weak.expired();
	}
	return false;
}

template <typename T, typename TCounter, typename U>
inline void SIRSharedFactory::bind_base( const SIRBasicSharedPtr<T, TCounter>& rOwner, SIRBasicEnableSharedFromThis<U, TCounter> *pBase ) noexcept
{
	if constexpr ( std::is_convertible<T *, U *>::value ) {
		if ( pBase->m_Weak.expired() ) {
			pBase->m_Weak = rOwner;
		}
	}
}

template <typename T, typename TCounter>
template <typename... TArgs>
inline bool SIRBasicSharedPtr<T, TCounter>::try_reset( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs ) noexcept
{
	return SIRSharedFactory::try_create( rCallbacks, *this, std::forward<TArgs>( rArgs )... );
}

template <typename T>
using SIRSharedPtr = SIRBasicSharedPtr<T, SIRSharedAtomicCounter>;

template <typename T>
using SIRWeakPtr = SIRBasicWeakPtr<T, SIRSharedAtomicCounter>;

template <typename T>
using SIRLocalSharedPtr = SIRBasicSharedPtr<T, SIRSharedLocalCounter>;

template <typename T>
using SIRLocalWeakPtr = SIRBasicWeakPtr<T, SIRSharedLocalCounter>;

template <typename T, typename... TArgs>
SIRSharedPtr<T> SIRMakeShared( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs )
{
	SIRSharedPtr<T> result;
	SIR_CHECK( SIRSharedFactory::try_create( rCallbacks, result, std::forward<TArgs>( rArgs )... ) && "SIRMakeShared: allocation failed" );
	return result;
}

template <typename T, typename... TArgs>
SIRLocalSharedPtr<T> SIRMakeLocalShared( const SIRSharedAllocationCallbacks& rCallbacks, TArgs&&...rArgs )
{
	SIRLocalSharedPtr<T> result;
	SIR_CHECK( SIRSharedFactory::try_create( rCallbacks, result, std::forward<TArgs>( rArgs )... ) && "SIRMakeLocalShared: allocation failed" );
	return result;
}

template <typename T>
using SIREnableSharedFromThis = SIRBasicEnableSharedFromThis<T, SIRSharedAtomicCounter>;

template <typename T>
using SIREnableLocalSharedFromThis = SIRBasicEnableSharedFromThis<T, SIRSharedLocalCounter>;

template <typename T, typename... TArgs>
inline bool SIRTryMakeShared( const SIRSharedAllocationCallbacks& rCallbacks, SIRSharedPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRSharedFactory::try_create( rCallbacks, rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename... TArgs>
inline bool SIRTryMakeLocalShared( const SIRSharedAllocationCallbacks& rCallbacks, SIRLocalSharedPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRSharedFactory::try_create( rCallbacks, rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename TCounter, typename... TArgs>
bool SIRTryMakeShared( SIRBasicSharedPtr<T, TCounter>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRSharedFactory::try_create( getDefaultSharedAllocationCallbacks(), rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename... TArgs>
struct SIRSharedDefaultArguments : std::true_type
{
};

template <typename TFirst, typename... TArgs>
struct SIRSharedDefaultArguments<TFirst, TArgs...> : std::integral_constant<bool,
	!std::is_same<typename std::decay<TFirst>::type, SIRSharedAllocationCallbacks>::value &&
	!std::is_same<typename std::decay<TFirst>::type, SIRGeneralHeap>::value>
{
};

template <typename T, typename... TArgs, typename std::enable_if<SIRSharedDefaultArguments<TArgs...>::value &&
	std::is_nothrow_constructible<T, TArgs&&...>::value, int>::type = 0>
SIRSharedPtr<T> SIRMakeShared( TArgs&&...rArgs )
{
	SIRSharedPtr<T> result;
	SIR_CHECK( SIRTryMakeShared( result, std::forward<TArgs>( rArgs )... ) && "SIRMakeShared: default heap allocation failed" );
	return result;
}

template <typename T, typename... TArgs, typename std::enable_if<SIRSharedDefaultArguments<TArgs...>::value &&
	std::is_nothrow_constructible<T, TArgs&&...>::value, int>::type = 0>
SIRLocalSharedPtr<T> SIRMakeLocalShared( TArgs&&...rArgs )
{
	SIRLocalSharedPtr<T> result;
	SIR_CHECK( SIRTryMakeShared( result, std::forward<TArgs>( rArgs )... ) && "SIRMakeLocalShared: default heap allocation failed" );
	return result;
}

template <typename T, typename... TArgs>
bool SIRTryMakeLocalShared( SIRLocalSharedPtr<T>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRTryMakeShared( rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename TCounter, typename... TArgs>
bool SIRTryMakeSharedInHeap( SIRGeneralHeap& rHeap, SIRBasicSharedPtr<T, TCounter>& rOutput, TArgs&&...rArgs ) noexcept
{
	return SIRSharedFactory::try_create( getSharedAllocationCallbacks( rHeap ), rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename... TArgs>
SIRSharedPtr<T> SIRMakeShared( SIRGeneralHeap& rHeap, TArgs&&...rArgs )
{
	return SIRMakeShared<T>( getSharedAllocationCallbacks( rHeap ), std::forward<TArgs>( rArgs )... );
}

template <typename T, typename... TArgs>
SIRLocalSharedPtr<T> SIRMakeLocalShared( SIRGeneralHeap& rHeap, TArgs&&...rArgs )
{
	return SIRMakeLocalShared<T>( getSharedAllocationCallbacks( rHeap ), std::forward<TArgs>( rArgs )... );
}

// Split allocation releases the object at the final strong reference, while
// weak references retain only the external control block. Both heaps must
// outlive their respective allocations. Failed construction preserves output.
template <typename T, typename TCounter, typename... TArgs>
bool SIRTryMakeSeparateShared( SIRGeneralHeap& rObjectHeap, SIRGeneralHeap& rControlHeap,
	SIRBasicSharedPtr<T, TCounter>& rOutput, TArgs&&...rArgs ) noexcept
{
	if ( !sirPointerSameBudget( rObjectHeap, rControlHeap ) ) {
		return false;
	}
	T *pObject = sirConstructHeapObject<T>( rObjectHeap, std::forward<TArgs>( rArgs )... );
	if ( pObject == nullptr ) {
		return false;
	}
	if ( SIRSharedFactory::try_adopt( pObject, getSharedAllocationCallbacks( rControlHeap ), SIRHeapDeleter<T>{ &rObjectHeap }, rOutput ) ) {
		return true;
	}
	sirDestroyHeapObject<T>( &rObjectHeap, pObject );
	return false;
}

template <typename T, typename TCounter, typename... TArgs>
inline bool SIRTryMakeSeparateShared( SIRBasicSharedPtr<T, TCounter>& rOutput, TArgs&&...rArgs ) noexcept
{
	SIRGeneralHeap& rHeap = getDefaultHeap();
	return SIRTryMakeSeparateShared( rHeap, rHeap, rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename... TArgs>
SIRSharedPtr<T> SIRMakeSeparateShared( TArgs&&...rArgs )
{
	SIRSharedPtr<T> result;
	SIR_CHECK( SIRTryMakeSeparateShared( result, std::forward<TArgs>( rArgs )... ) && "Separate shared allocation failed" );
	return result;
}

template <typename T, typename... TArgs>
SIRLocalSharedPtr<T> SIRMakeSeparateLocalShared( TArgs&&...rArgs )
{
	SIRLocalSharedPtr<T> result;
	SIR_CHECK( SIRTryMakeSeparateShared( result, std::forward<TArgs>( rArgs )... ) && "Separate local shared allocation failed" );
	return result;
}

template <typename T, typename TCounter, typename... TArgs>
bool SIRTryMakeSharedWithFallback( SIRGeneralHeap& rPrimary, SIRGeneralHeap& rFallback, SIRBasicSharedPtr<T, TCounter>& rOutput,
	TArgs&&...rArgs ) noexcept
{
	if ( !sirPointerSameBudget( rPrimary, rFallback ) ) {
		return false;
	}
	if ( SIRSharedFactory::try_create( getSharedAllocationCallbacks( rPrimary ), rOutput, std::forward<TArgs>( rArgs )... ) ) {
		return true;
	}
	return SIRSharedFactory::try_create( getSharedAllocationCallbacks( rFallback ), rOutput, std::forward<TArgs>( rArgs )... );
}

template <typename T, typename TCounter, typename TDeleter>
inline bool SIRTryAdoptShared( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, TDeleter&& rDeleter,
	SIRBasicSharedPtr<T, TCounter>& rOutput ) noexcept
{
	return SIRSharedFactory::try_adopt( pObject, rCallbacks, std::forward<TDeleter>( rDeleter ), rOutput );
}

template <typename T, typename TCounter, typename TDeleter>
bool SIRTryAdoptShared( T *pObject, TDeleter&& rDeleter, SIRBasicSharedPtr<T, TCounter>& rOutput ) noexcept
{
	return SIRTryAdoptShared( pObject, getDefaultSharedAllocationCallbacks(), std::forward<TDeleter>( rDeleter ), rOutput );
}

template <typename T, typename TDeleter>
SIRSharedPtr<T> SIRAdoptShared( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, TDeleter&& rDeleter )
{
	SIRSharedPtr<T> result;
	SIR_CHECK( SIRTryAdoptShared( pObject, rCallbacks, std::forward<TDeleter>( rDeleter ), result ) && "SIRAdoptShared: adoption failed" );
	return result;
}

template <typename T, typename TDeleter>
inline bool SIRTryAdoptLocalShared( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, TDeleter&& rDeleter,
	SIRLocalSharedPtr<T>& rOutput ) noexcept
{
	return SIRTryAdoptShared( pObject, rCallbacks, std::forward<TDeleter>( rDeleter ), rOutput );
}

template <typename T, typename TDeleter>
SIRLocalSharedPtr<T> SIRAdoptLocalShared( T *pObject, const SIRSharedAllocationCallbacks& rCallbacks, TDeleter&& rDeleter )
{
	SIRLocalSharedPtr<T> result;
	SIR_CHECK( SIRTryAdoptShared( pObject, rCallbacks, std::forward<TDeleter>( rDeleter ), result ) && "SIRAdoptLocalShared: adoption failed" );
	return result;
}

template <typename T, typename U, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter> SIRStaticPointerCast( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
{
	return SIRBasicSharedPtr<T, TCounter>( rOther, static_cast<T *>( rOther.get() ) );
}

#if defined( __cpp_rtti ) || defined( _CPPRTTI )
template <typename T, typename U, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter> SIRDynamicPointerCast( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
{
	T *pObject = dynamic_cast<T *>( rOther.get() );
	return pObject != nullptr ? SIRBasicSharedPtr<T, TCounter>( rOther, pObject ) : SIRBasicSharedPtr<T, TCounter>();
}
#endif

template <typename T, typename U, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter> SIRConstPointerCast( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
{
	return SIRBasicSharedPtr<T, TCounter>( rOther, const_cast<T *>( rOther.get() ) );
}

template <typename T, typename U, typename TCounter>
inline SIRBasicSharedPtr<T, TCounter> SIRReinterpretPointerCast( const SIRBasicSharedPtr<U, TCounter>& rOther ) noexcept
{
	return SIRBasicSharedPtr<T, TCounter>( rOther, reinterpret_cast<T *>( rOther.get() ) );
}

template <typename TDeleter, typename T, typename TCounter>
inline TDeleter *SIRGetDeleter( const SIRBasicSharedPtr<T, TCounter>& rOwner ) noexcept
{
	return rOwner.template get_deleter<TDeleter>();
}

#endif // __SIR_SHAREDPTR_H__
