// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_STACK_H__
#define __SIR_STACK_H__

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Containers/Sequences/SIRVector.h>
#include <utility>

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

	T *top( void ) noexcept
	{
		return peek();
	}

	const T *top( void ) const noexcept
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

	explicit SIRStack( const SIRContainerAllocator *pAllocator ) noexcept
		: m_elements( pAllocator )
	{
	}

	uint32_t size( void ) const noexcept
	{
		return m_elements.size();
	}

	const T *peek( void ) const noexcept
	{
		return m_elements.try_back();
	}

	T *peek( void ) noexcept
	{
		return m_elements.try_back();
	}

	// Reserved operations require one free slot or one live value, respectively.
	template <typename... Args>
	SIR_FORCEINLINE T& emplace_reserved( Args&&...args )
	{
		const bool bReady = m_elements.m_pEnd != m_elements.m_pLimit;
		SIR_ASSERT( bReady );
		SIR_ASSUME( bReady );
		return SIRAppendOps::append_cursor( m_elements.m_pEnd, std::forward<Args>( args )... );
	}

	SIR_FORCEINLINE T pop_reserved( void ) noexcept
	{
		static_assert( std::is_nothrow_move_constructible<T>::value, "Reserved value pop requires noexcept movement" );
		const bool bReady = m_elements.m_pEnd != m_elements.m_pData;
		SIR_ASSERT( bReady );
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
	bool try_push_range( const T *pValues, uint32_t nCount )
	{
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
	T *try_peek( void ) noexcept
	{
		return top();
	}

	const T *try_peek( void ) const noexcept
	{
		return top();
	}

	bool try_pop_value( T *pOutput ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Pop into value requires noexcept move assignment" );
		SIR_CONTAINER_REQUIRE( !( pOutput == nullptr ), false );
		SIR_CONTAINER_REQUIRE( !( m_elements.m_pEnd == m_elements.m_pData ), false );
		*pOutput = std::move( m_elements.m_pEnd[-1] );
		SIRAppendOps::pop_cursor( m_elements.m_pEnd );
		return true;
	}

	// Exchange the top with an external value without changing stack depth.
	bool try_exchange_top( T& rValue ) noexcept
	{
		static_assert( std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value, "Stack exchange requires noexcept movement" );
		T *pTop = top();
		SIR_CONTAINER_REQUIRE( !( pTop == nullptr ), false );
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
		SIR_CONTAINER_REQUIRE( !( nCount > capacity() - size() ), false );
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
		SIR_CONTAINER_REQUIRE( !( nCount > size() ), false );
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
		SIR_CONTAINER_REQUIRE( !( pOutput == nullptr ), false );
		SIR_CONTAINER_REQUIRE( !( nCount > size() ), false );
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
