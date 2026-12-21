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

#ifndef __SIR_PRIORITYQUEUE_H__
#define __SIR_PRIORITYQUEUE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Algorithms/SIRAlgorithms.h>


#include <Core/Containers/Sequences/SIRVector.h>
#include <functional>
#include <type_traits>
#include <utility>

// The highest-priority element (according to Compare) is stored at index zero.
template <typename T, typename Compare = SIRPriorityLess<T>>
class SIRPriorityQueue
{
public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;

	explicit SIRPriorityQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator(), Compare compare = Compare() )
		: m_values( pAllocator ),
		  m_compare( std::move( compare ) )
	{
	}

	static constexpr bool CAN_FALLIBLE_COPY = SIRVector<T>::CAN_FALLIBLE_COPY && std::is_nothrow_copy_constructible<Compare>::value && std::is_nothrow_move_constructible<Compare>::value && std::is_nothrow_move_assignable<Compare>::value;
	using CopyArgument = typename SIRLifetimeCopyArgument<SIRPriorityQueue, CAN_FALLIBLE_COPY>::Type;

	SIRPriorityQueue( CopyArgument rOther )
		: SIRPriorityQueue( rOther, rOther.m_values.get_allocator() )
	{
	}

	SIRPriorityQueue( CopyArgument rOther, const SIRContainerAllocator *pAllocator )
		: SIRPriorityQueue( pAllocator, rOther.m_compare )
	{
		SIR_CHECK( m_values.try_copy_from( rOther.m_values ) );
	}

	SIRPriorityQueue& operator=( CopyArgument rOther )
	{
		SIR_CHECK( try_copy_from( rOther ) );
		return *this;
	}

	SIRPriorityQueue( SIRPriorityQueue&& rOther ) noexcept( std::is_nothrow_move_constructible<Compare>::value ) = default;
	SIRPriorityQueue& operator=( SIRPriorityQueue&& rOther ) noexcept( std::is_nothrow_move_assignable<Compare>::value ) = default;
	~SIRPriorityQueue( void ) noexcept = default;

	bool try_copy_from( const SIRPriorityQueue& rOther ) noexcept
	{
		static_assert( CAN_FALLIBLE_COPY, "Heap clone needs non-failing comparator transfer" );
		if ( this == &rOther ) {
			return true;
		}
		Compare compare( rOther.m_compare );
		if ( !m_values.try_copy_from( rOther.m_values ) ) {
			return false;
		}
		m_compare = std::move( compare );
		return true;
	}

	static bool try_clone_construct( SIRPriorityQueue *pDestination, const SIRPriorityQueue& rSource ) noexcept
	{
		::new ( static_cast<void *>( pDestination ) ) SIRPriorityQueue( rSource.m_values.get_allocator(), rSource.m_compare );
		if ( pDestination->m_values.try_copy_from( rSource.m_values ) ) {
			return true;
		}
		pDestination->~SIRPriorityQueue();
		return false;
	}



	size_type capacity( void ) const noexcept
	{
		return m_values.capacity();
	}

	uint32_t size( void ) const noexcept
	{
		return m_values.size();
	}

	const T *top( void ) const noexcept
	{
		return m_values.empty() ? nullptr : m_values.data();
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return m_values.footprint();
	}

	bool reserve( uint32_t nCapacity )
	{
		return m_values.reserve( nCapacity );
	}

	template <typename... Args>
	SIR_FORCEINLINE bool emplace( Args&&...args )
	{
		bool eResult = m_values.emplace_back( std::forward<Args>( args )... );
		if ( eResult ) {
			SIRAlgorithms::siftUp( m_values.data(), m_values.size() - 1, m_compare );
		}
		return eResult;
	}

	SIR_FORCEINLINE bool push( const T& value )
	{
		bool eResult = m_values.push_back( value );
		if ( eResult ) {
			SIRAlgorithms::siftUp( m_values.data(), m_values.size() - 1, m_compare );
		}
		return eResult;
	}

	// Append a batch after one capacity decision. Small batches repair the
	// appended paths; large batches rebuild the heap bottom-up in linear time.
	bool try_push_range( const T *pItems, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_destructible<T>::value && std::is_nothrow_copy_constructible<Compare>::value,
			"Heap repair requires nonthrowing destruction and comparator copies" );
		static_assert( std::is_nothrow_copy_constructible<T>::value, "Priority queue batch insertion requires noexcept copying" );
		if ( nCount != 0 && pItems == nullptr ) {
			return false;
		}
		if ( nCount == 0 ) {
			return true;
		}

		const uint32_t iFirst = m_values.size();
		const bool eResult = m_values.append_range( pItems, nCount );
		if ( !eResult ) {
			return eResult;
		}

		// Incremental repair is cheaper when the existing heap dwarfs the batch.
		// Compare worst-case inserted path lengths with the linear heapify bound.
		uint32_t nHeight = 0;
		for ( uint32_t nNodes = m_values.size(); nNodes > 1; nNodes = ( nNodes - 1 ) / 4 ) {
			++nHeight;
		}
		const uint64_t nRepairCost = static_cast<uint64_t>( nCount ) * nHeight;
		if ( nRepairCost < m_values.size() ) {
			for ( uint32_t iItem = iFirst; iItem < m_values.size(); ++iItem ) {
				SIRAlgorithms::siftUp( m_values.data(), iItem, m_compare );
			}
		} else {
			heapify();
		}
		return true;
	}

	// Construct a replacement heap in linear time after reserving its storage.
	// The original heap remains untouched if allocation or copying fails.
	bool try_build( const T *pItems, uint32_t nCount ) noexcept
	{
		static_assert( std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_destructible<T>::value,
			"Bulk build requires nonthrowing copies and destruction" );
		static_assert( std::is_nothrow_copy_constructible<Compare>::value && std::is_nothrow_move_constructible<Compare>::value,
			"Staging requires nonthrowing comparator copies and moves" );
		static_assert( std::is_copy_constructible<T>::value, "Bulk build requires copy constructible values" );
		if ( pItems == nullptr && nCount != 0 ) {
			return false;
		}

		SIRPriorityQueue<T, Compare> staged( m_values.get_allocator(), m_compare );
		bool eResult = staged.reserve( nCount );
		if ( !eResult ) {
			return eResult;
		}
		if constexpr ( std::is_nothrow_copy_constructible<T>::value ) {
			eResult = staged.m_values.append_range( pItems, nCount );
			if ( !eResult ) {
				return eResult;
			}
		} else {
			for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) {
				eResult = staged.m_values.emplace_back( pItems[iItem] );
				if ( !eResult ) {
					return eResult;
				}
			}
		}
		staged.heapify();

		m_values = std::move( staged.m_values );
		return true;
	}

	bool pop( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( m_values.empty() ), false );
		bool eResult = m_values.try_erase_swap( 0 );
		if ( eResult && !m_values.empty() ) {
			SIRAlgorithms::siftDown( m_values.data(), m_values.size(), 0, m_compare );
		}
		return eResult;
	}

	// Replace the highest-priority value without removing and appending a slot.
	bool try_replace_top( T value ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Root replacement requires noexcept move assignment" );
		SIR_CONTAINER_TRY_REQUIRE( !( m_values.empty() ), false );
		m_values[0] = std::move( value );
		SIRAlgorithms::siftDown( m_values.data(), m_values.size(), 0, m_compare );
		return true;
	}

	bool shrink_to_fit( void )
	{
		return m_values.shrink_to_fit();
	}

	bool try_peek( const T *& rpValue ) const noexcept
	{
		rpValue = top();
		return rpValue != nullptr;
	}

	bool try_pop_value( T *pOutput ) noexcept
	{
		static_assert( std::is_nothrow_move_assignable<T>::value, "Pop into value requires noexcept move assignment" );
		SIR_CONTAINER_TRY_REQUIRE( !( pOutput == nullptr ), false );
		SIR_CONTAINER_TRY_REQUIRE( !( m_values.empty() ), false );
		*pOutput = std::move( m_values[0] );
		return pop();
	}

	void clear( void ) noexcept
	{
		m_values.clear();
	}

private:
	void heapify( void ) noexcept
	{
		const uint32_t nCount = m_values.size();
		T *pValues = m_values.data();
		for ( uint32_t i = nCount / 4 + ( nCount % 4 > 1 ); i != 0; --i ) {
			SIRAlgorithms::siftDown( pValues, nCount, i - 1, m_compare );
		}
	}

	static_assert( std::is_nothrow_move_constructible<T>::value && std::is_nothrow_move_assignable<T>::value,
		"Priority queue updates require noexcept movable values" );
	static_assert( std::is_nothrow_invocable_r<bool, Compare, const T&, const T&>::value, "Priority comparisons must be noexcept" );

	SIRVector<T> m_values;
	Compare m_compare;
};

#endif // __SIR_PRIORITYQUEUE_H__
