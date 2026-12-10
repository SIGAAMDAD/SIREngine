// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_QUEUE_H__
#define __SIR_QUEUE_H__

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Adaptors/SIRRingBuffer.h>
#include <utility>

// Bounded FIFO adapter. Capacity is explicit and fixed after initialization.
template <typename T>
class SIRQueue
{
public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;

	bool full( void ) const noexcept
	{
		return m_ring.full();
	}

	T *back( void ) noexcept
	{
		return m_ring.back();
	}

	const T *back( void ) const noexcept
	{
		return m_ring.back();
	}

	explicit SIRQueue( const SIRContainerAllocator *pAllocator ) noexcept
		: m_ring( pAllocator )
	{
	}

	bool initialize( uint32_t nCapacity ) noexcept
	{
		return m_ring.initialize( nCapacity );
	}

	uint32_t size( void ) const noexcept
	{
		return m_ring.size();
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_ring.capacity();
	}

	const T *front( void ) const noexcept
	{
		return m_ring.front();
	}

	T *front( void ) noexcept
	{
		return m_ring.front();
	}

	// Caller establishes free capacity / nonempty storage before use.
	template <typename... Args>
	SIR_FORCEINLINE T& emplace_reserved( Args&&...args )
	{
		return m_ring.emplace_back_reserved( std::forward<Args>( args )... );
	}

	SIR_FORCEINLINE T pop_reserved( void ) noexcept
	{
		return m_ring.pop_front_reserved();
	}

	template <typename... Args>
	bool emplace( Args&&...args )
	{
		return m_ring.emplace_back( std::forward<Args>( args )... );
	}

	bool push( const T& value )
	{
		return m_ring.push_back( value );
	}

	bool push( T&& value )
	{
		return m_ring.push_back( std::move( value ) );
	}

	template <typename Producer>
	bool try_produce( uint32_t nCount, Producer& rProducer ) noexcept
	{
		return m_ring.try_produce( nCount, rProducer );
	}

	template <typename Consumer>
	bool try_consume( uint32_t nCount, Consumer& rConsumer ) noexcept
	{
		return m_ring.try_consume( nCount, rConsumer );
	}

	bool try_push_many( const T *pItems, uint32_t nCount ) noexcept
	{
		return m_ring.try_push_back_many( pItems, nCount );
	}

	bool try_pop_many( T *pOutput, uint32_t nCount ) noexcept
	{
		return m_ring.try_pop_front_many( pOutput, nCount );
	}

	bool pop( void ) noexcept
	{
		return m_ring.pop_front();
	}

	void clear_and_release( void ) noexcept
	{
		m_ring.clear_and_release();
	}

	// Non-owning peek; nullptr signifies an empty adapter.
	T *try_peek( void ) noexcept
	{
		return front();
	}

	const T *try_peek( void ) const noexcept
	{
		return front();
	}

	bool try_pop_value( T *pOutput ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Pop into value requires noexcept move assignment" );
		SIR_CONTAINER_REQUIRE( !( pOutput == nullptr ), false );
		T *pValue = front();
		SIR_CONTAINER_REQUIRE( !( pValue == nullptr ), false );
		*pOutput = std::move( *pValue );
		return pop();
	}

	void clear( void ) noexcept
	{
		m_ring.clear();
	}

private:
	SIRRingBuffer<T> m_ring;
};

#endif // __SIR_QUEUE_H__
