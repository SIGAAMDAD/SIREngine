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

#ifndef __SIR_FUNCTION_H__
#define __SIR_FUNCTION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Base/SIRAssertCore.h>

// Callable with bounded inline storage and explicit allocation fallback.
// Copying is explicit and fallible; noncopyable targets remain supported.
// Assignment failure leaves the previous target intact.
template <typename Signature, size_t InlineBytes = 32>
class SIRFunction;

template <size_t InlineBytes, typename R, typename... Args>
class SIRFunction<R( Args... ), InlineBytes>
{
	struct Operations
	{
		R ( *pfnCall )( void *, Args&&... );
		void ( *pfnDestroy )( void * ) noexcept;
		void ( *pfnMove )( void *, void * ) noexcept;
		bool ( *pfnCopy )( void *, const void * ) noexcept;
#if SIR_COMPILER_RTTI
		const std::type_info& ( *pfnType )( void ) noexcept;
#endif
		const void *pTypeToken;
		size_t nBytes;
		size_t nAlignment;
	};

	template <typename F>
	static R call( void *pTarget, Args&&...args )
	{
		if constexpr ( std::is_void<R>::value ) {
			std::invoke( *static_cast<F *>( pTarget ), std::forward<Args>( args )... );
		} else {
			return std::invoke( *static_cast<F *>( pTarget ), std::forward<Args>( args )... );
		}
	}

	template <typename F>
	static void destroy( void *pTarget ) noexcept
	{
		static_cast<F *>( pTarget )->~F();
	}

	template <typename F>
	static void move_target( void *pDestination, void *pSource ) noexcept
	{
		new ( pDestination ) F( std::move( *static_cast<F *>( pSource ) ) );
		destroy<F>( pSource );
	}

	template <typename F>
	static bool copy_target( void *pDestination, const void *pSource ) noexcept
	{
		if constexpr ( std::is_nothrow_copy_constructible<F>::value ) {
			new ( pDestination ) F( *static_cast<const F *>( pSource ) );
			return true;
		} else {
			return false;
		}
	}
#if SIR_COMPILER_RTTI
	template <typename F>
	static const std::type_info& type( void ) noexcept
	{
		return typeid( F );
	}
#endif

	template <typename F>
	static const void *type_token( void ) noexcept
	{
		static const unsigned char s_nToken = 0;
		return &s_nToken;
	}

	template <typename F>
	static const Operations *operations( void ) noexcept
	{
		static const Operations s_operations{ call<F>,
			destroy<F>,
			move_target<F>,
			copy_target<F>,
#if SIR_COMPILER_RTTI
			type<F>,
#endif
			type_token<F>(),
			sizeof( F ),
			alignof( F ) };
		return &s_operations;
	}

public:
	explicit SIRFunction( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_pAllocator( pAllocator )
	{
	}

	~SIRFunction( void ) noexcept
	{
		reset();
	}

	SIRFunction( const SIRFunction& ) = delete;
	SIRFunction& operator=( const SIRFunction& ) = delete;

	SIRFunction( SIRFunction&& rOther ) noexcept
		: m_pAllocator( rOther.m_pAllocator )
	{
		take( rOther );
	}

	SIRFunction& operator=( SIRFunction&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			reset();
			m_pAllocator = rOther.m_pAllocator;
			take( rOther );
		}
		return *this;
	}

	template <typename F>
	bool assign( F&& rFunction ) noexcept
	{
		using T = typename std::decay<F>::type;
		static_assert( std::is_nothrow_constructible<T, F>::value, "Callable construction must not throw" );
		static_assert( std::is_nothrow_move_constructible<T>::value, "Callable move must not throw" );
		static_assert( std::is_nothrow_destructible<T>::value, "Callable destruction must not throw" );
		static_assert( std::is_invocable_r<R, T&, Args...>::value, "Incompatible callable" );
		if constexpr ( std::is_pointer<T>::value || std::is_member_pointer<T>::value ) {
			if ( rFunction == nullptr ) {
				reset();
				return true;
			}
		}
		SIRFunction staged( m_pAllocator );
		if constexpr ( sizeof( T ) <= InlineBytes && alignof( T ) <= alignof( max_align_t ) ) {
			staged.m_pTarget = staged.m_szInline;
		} else {
			if ( !SIRRawStorage::tryAllocate( m_pAllocator, sizeof( T ), alignof( T ), &staged.m_pTarget ) ) {
				return false;
			}
		}
		new ( staged.m_pTarget ) T( std::forward<F>( rFunction ) );
		staged.m_pOperations = operations<T>();
		*this = std::move( staged );
		return true;
	}

	bool try_copy_from( const SIRFunction& rOther ) noexcept
	{
		if ( this == &rOther ) {
			return true;
		}
		if ( !rOther ) {
			reset();
			return true;
		}
		const Operations *pOperations = rOther.m_pOperations;
		SIRFunction staged( m_pAllocator );
		void *pMemory = staged.m_szInline;
		const bool bHeap = pOperations->nBytes > InlineBytes || pOperations->nAlignment > alignof( max_align_t );
		if ( bHeap && !SIRRawStorage::tryAllocate( m_pAllocator, pOperations->nBytes, pOperations->nAlignment, &pMemory ) ) {
			return false;
		}
		if ( !pOperations->pfnCopy( pMemory, rOther.m_pTarget ) ) {
			if ( bHeap ) {
				SIRRawStorage::deallocate( m_pAllocator, pMemory, pOperations->nBytes, pOperations->nAlignment );
			}
			return false;
		}
		staged.m_pTarget = pMemory;
		staged.m_pOperations = pOperations;
		*this = std::move( staged );
		return true;
	}

	SIRFunction& operator=( std::nullptr_t ) noexcept
	{
		reset();
		return *this;
	}

	template <typename F>
	F *target( void ) noexcept
	{
		return m_pOperations != nullptr && m_pOperations->pTypeToken == type_token<F>() ? static_cast<F *>( m_pTarget ) : nullptr;
	}

	template <typename F>
	const F *target( void ) const noexcept
	{
		return m_pOperations != nullptr && m_pOperations->pTypeToken == type_token<F>() ? static_cast<const F *>( m_pTarget ) : nullptr;
	}

#if SIR_COMPILER_RTTI
	const std::type_info& target_type( void ) const noexcept
	{
		return m_pOperations != nullptr ? m_pOperations->pfnType() : typeid( void );
	}
#endif

	void swap( SIRFunction& rOther ) noexcept
	{
		if ( this != &rOther ) {
			SIRFunction staged( std::move( rOther ) );
			rOther = std::move( *this );
			*this = std::move( staged );
		}
	}

	bool operator==( std::nullptr_t ) const noexcept
	{
		return !*this;
	}

	bool operator!=( std::nullptr_t ) const noexcept
	{
		return bool( *this );
	}

	explicit operator bool( void ) const noexcept
	{
		return m_pTarget != nullptr;
	}

	R operator()( Args... args ) const
	{
		SIR_CHECK( m_pTarget != nullptr );
		return m_pOperations->pfnCall( m_pTarget, std::forward<Args>( args )... );
	}

	void reset( void ) noexcept
	{
		if ( m_pTarget == nullptr ) {
			return;
		}
		m_pOperations->pfnDestroy( m_pTarget );
		if ( m_pTarget != m_szInline ) {
			SIRRawStorage::deallocate( m_pAllocator, m_pTarget, m_pOperations->nBytes, m_pOperations->nAlignment );
		}
		m_pTarget = nullptr;
		m_pOperations = nullptr;
	}

private:
	void take( SIRFunction& rOther ) noexcept
	{
		m_pOperations = rOther.m_pOperations;
		if ( rOther.m_pTarget == rOther.m_szInline ) {
			m_pTarget = m_szInline;
			m_pOperations->pfnMove( m_pTarget, rOther.m_pTarget );
		} else {
			m_pTarget = rOther.m_pTarget;
		}
		rOther.m_pOperations = nullptr;
		rOther.m_pTarget = nullptr;
	}

	const SIRContainerAllocator *m_pAllocator;
	const Operations *m_pOperations = nullptr;
	void *m_pTarget = nullptr;
	alignas( max_align_t ) unsigned char m_szInline[InlineBytes > 0 ? InlineBytes : 1];
};
#endif // __SIR_FUNCTION_H__
