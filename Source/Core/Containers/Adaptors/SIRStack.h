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

#ifndef __SIR_STACK_H__
#define __SIR_STACK_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>


#include <Core/Base/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRVector.h>
#include <utility>
#include <Core/Containers/Detail/SIRLifetimeOps.h>
#include <Core/Containers/Detail/SIRAppendOps.h>

template <typename T>
class SIRStack
{
public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;

	explicit SIRStack( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_elements( pAllocator )
	{
	}

	SIRStack( const SIRStack& rOther ) = default;
	SIRStack( const SIRStack& rOther, const SIRContainerAllocator *pAllocator )
		: m_elements( rOther.m_elements, pAllocator )
	{
	}
	SIRStack( SIRStack&& rOther ) noexcept = default;
	SIRStack& operator=( const SIRStack& rOther ) = default;
	SIRStack& operator=( SIRStack&& rOther ) noexcept = default;
	~SIRStack( void ) noexcept = default;

	static constexpr bool CAN_FALLIBLE_COPY = SIRVector<T>::CAN_FALLIBLE_COPY;

	bool try_copy_from( const SIRStack& rOther ) noexcept
	{
		return m_elements.try_copy_from( rOther.m_elements );
	}

	static bool try_clone_construct( SIRStack *pDestination, const SIRStack& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRStack( rSource.m_elements.get_allocator() );
		if ( pDestination->try_copy_from( rSource ) ) {
			return true;
		}
		pDestination->~SIRStack();
		return false;
	}



	constexpr T *top( void ) noexcept
	{
		return peek();
	}

	constexpr const T *top( void ) const noexcept
	{
		return peek();
	}

	size_type capacity( void ) const noexcept
	{
		return m_elements.capacity();
	}

	bool reserve( uint32_t nCapacity )
	{
		return m_elements.reserve( nCapacity );
	}

	uint32_t size( void ) const noexcept
	{
		return m_elements.size();
	}

	constexpr const T *peek( void ) const noexcept
	{
		return m_elements.empty() ? nullptr : m_elements.end() - 1;
	}

	constexpr T *peek( void ) noexcept
	{
		return m_elements.empty() ? nullptr : m_elements.end() - 1;
	}

	// Reserved operations require one free slot or one live value, respectively.
	template <typename... Args>
	SIR_FORCEINLINE T& emplace_reserved( Args&&...args )
	{
		const bool bReady = m_elements.m_pEnd != m_elements.m_pLimit;
		SIR_ASSERT( ( bReady ) && "SIRStack::emplace_reserved: bReady" );
		SIR_ASSUME( bReady );
		return SIRAppendOps::append_cursor( m_elements.m_pEnd, std::forward<Args>( args )... );
	}

	SIR_FORCEINLINE T pop_reserved( void )
	{
		static_assert( std::is_nothrow_move_constructible<T>::value, "Reserved value pop requires noexcept movement" );
		const bool bReady = m_elements.m_pEnd != m_elements.m_pData;
		SIR_ASSERT( ( bReady ) && "SIRStack::pop_reserved: bReady" );
		SIR_ASSUME( bReady );
		T value( std::move( m_elements.m_pEnd[-1] ) );
		SIRAppendOps::pop_cursor( m_elements.m_pEnd );
		return value;
	}

	template <typename... Args>
	bool emplace( Args&&...args )
	{
		// This adapter exclusively owns the vector and never borrows its append cursor.
		if ( m_elements.m_pEnd != m_elements.m_pLimit ) {
			SIRAppendOps::append_cursor( m_elements.m_pEnd, std::forward<Args>( args )... );
			return true;
		}
		return m_elements.emplace_back( std::forward<Args>( args )... );
	}

	bool push( const T& value )
	{
		return emplace( value );
	}

	bool push( T&& value )
	{
		if ( m_elements.m_pEnd != m_elements.m_pLimit ) {
			SIRAppendOps::append_cursor( m_elements.m_pEnd, std::move( value ) );
			return true;
		}
		return m_elements.push_back( std::move( value ) );
	}

	// Capacity and construction are managed as one contiguous append rather
	// than a repeated checked push loop.
	bool try_push_range( const T *pValues, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value,
			"try_push_range: requires nonthrowing element operations" );
		static_assert( std::is_nothrow_copy_constructible<T>::value, "Stack batch push requires noexcept copying" );
		return m_elements.append_range( pValues, nCount );
	}

	uint32_t pop_range( uint32_t nCount ) noexcept
	{
		return m_elements.pop_back_range( nCount );
	}

	bool pop( void ) noexcept
	{
		return SIRAppendOps::try_pop_cursor( m_elements.m_pData, m_elements.m_pEnd );
	}

	bool shrink_to_fit( void )
	{
		return m_elements.shrink_to_fit();
	}

	// Non-owning peek; nullptr signifies an empty adapter.
	constexpr bool try_peek( T *& rpValue ) noexcept
	{
		rpValue = top();
		return rpValue != nullptr;
	}

	constexpr bool try_peek( const T *& rpValue ) const noexcept
	{
		rpValue = top();
		return rpValue != nullptr;
	}

	bool try_pop_value( T *pOutput ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Pop into value requires noexcept move assignment" );
		SIR_CONTAINER_TRY_REQUIRE( !( pOutput == nullptr ), false );
		SIR_CONTAINER_TRY_REQUIRE( !( m_elements.m_pEnd == m_elements.m_pData ), false );
		*pOutput = std::move( m_elements.m_pEnd[-1] );
		SIRAppendOps::pop_cursor( m_elements.m_pEnd );
		return true;
	}

	// Exchange the top with an external value without changing stack depth.
	bool try_exchange_top( T& rValue ) noexcept
	{
		static_assert( std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value, "Stack exchange requires noexcept movement" );
		T *pTop = top();
		SIR_CONTAINER_TRY_REQUIRE( !( pTop == nullptr ), false );
		if ( pTop != &rValue ) {
			T value( std::move( rValue ) );
			rValue = std::move( *pTop );
			*pTop = std::move( value );
		}
		return true;
	}

	// Reserved batch construction and LIFO consumption. Callbacks must not
	// reenter this stack; the cursor is published once after the entire range.
	template <typename Producer>
	bool try_produce( uint32_t nCount, Producer& rProducer ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( !( nCount > capacity() - size() ), false );
		SIRLifetimeOps<T>::construct_generated( m_elements.m_pEnd, nCount, 0, rProducer );
		m_elements.m_pEnd += nCount;
		return true;
	}

	template <typename Consumer>
	bool try_consume( uint32_t nCount, Consumer& rConsumer ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( !( nCount > size() ), false );
		T *pFirst = m_elements.m_pEnd - nCount;
		SIRLifetimeOps<T>::template consume_generated<true>( pFirst, nCount, rConsumer );
		m_elements.m_pEnd = pFirst;
		return true;
	}

	// Copy the top n values in LIFO order, then retire the entire run.
	// Output storage must not overlap the stack allocation.
	bool try_pop_many( T *pOutput, uint32_t nCount ) noexcept
	{
		static_assert( std::is_trivial<T>::value, "Bulk output requires trivial values" );
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( !( pOutput == nullptr ), false );
		SIR_CONTAINER_TRY_REQUIRE( !( nCount > size() ), false );
		if ( SIRMemoryOps::rangesOverlap( m_elements.m_pData, size_t( capacity() ) * sizeof( T ), pOutput, size_t( nCount ) * sizeof( T ) ) ) {
			return false;
		}
		T *pEnd = m_elements.m_pEnd;
		for ( uint32_t i = 0; i < nCount; ++i ) {
			pOutput[i] = pEnd[-1 - static_cast<ptrdiff_t>( i )];
		}
		m_elements.m_pEnd = pEnd - nCount;
		return true;
	}

	void clear( void ) noexcept
	{
		m_elements.clear();
	}

private:
	SIRVector<T> m_elements;
};

#endif // __SIR_STACK_H__
