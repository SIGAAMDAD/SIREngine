// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_RINGBUFFER_H__
#define __SIR_RINGBUFFER_H__

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>
#include <Core/Containers/Detail/SIRPackedStorageOps.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <Core/Containers/Views/SIRIndexedContainerIterator.h>
#include <iterator>
#include <string.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Memory/Storage/SIRRawStorage.h>
#include <new>
#include <type_traits>
#include <utility>

// Bounded, single-threaded FIFO. Full insertion fails without overwriting live elements.
template <typename T>
class SIRRingBuffer
{
public:
	using size_type = uint32_t;

	bool empty( void ) const noexcept
	{
		return size() == 0;
	}

	using value_type = T;
	using difference_type = ptrdiff_t;
	using reference = T&;
	using const_reference = const T&;
	using pointer = T *;
	using const_pointer = const T *;
	using iterator = SIRIndexedContainerIterator<SIRRingBuffer<T>, false>;
	using const_iterator = SIRIndexedContainerIterator<SIRRingBuffer<T>, true>;

	iterator begin( void ) noexcept
	{
		return { this, 0 };
	}

	iterator end( void ) noexcept
	{
		return { this, size() };
	}

	const_iterator begin( void ) const noexcept
	{
		return { this, 0 };
	}

	const_iterator end( void ) const noexcept
	{
		return { this, size() };
	}

	const_iterator cbegin( void ) const noexcept
	{
		return begin();
	}

	const_iterator cend( void ) const noexcept
	{
		return end();
	}

	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

	reverse_iterator rbegin( void ) noexcept
	{
		return reverse_iterator( end() );
	}

	reverse_iterator rend( void ) noexcept
	{
		return reverse_iterator( begin() );
	}

	const_reverse_iterator rbegin( void ) const noexcept
	{
		return const_reverse_iterator( end() );
	}

	const_reverse_iterator rend( void ) const noexcept
	{
		return const_reverse_iterator( begin() );
	}

	const_reverse_iterator crbegin( void ) const noexcept
	{
		return rbegin();
	}

	const_reverse_iterator crend( void ) const noexcept
	{
		return rend();
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		SIR_ASSERT( iIndex < size() );
		return m_pData[wrap_index( static_cast<uint64_t>( cursor_index( m_pRead ) ) + iIndex )];
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < size() );
		return m_pData[wrap_index( static_cast<uint64_t>( cursor_index( m_pRead ) ) + iIndex )];
	}

	T *try_at( uint32_t iIndex ) noexcept
	{
		return iIndex < size() ? m_pData + wrap_index( static_cast<uint64_t>( cursor_index( m_pRead ) ) + iIndex ) : nullptr;
	}

	const T *try_at( uint32_t iIndex ) const noexcept
	{
		return iIndex < size() ? m_pData + wrap_index( static_cast<uint64_t>( cursor_index( m_pRead ) ) + iIndex ) : nullptr;
	}

	explicit SIRRingBuffer( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator )
	{
	}

	~SIRRingBuffer() noexcept
	{
		clear_and_release();
	}

	SIRRingBuffer( const SIRRingBuffer& ) = delete;
	SIRRingBuffer& operator=( const SIRRingBuffer& ) = delete;
	SIRRingBuffer( SIRRingBuffer&& ) = delete;
	SIRRingBuffer& operator=( SIRRingBuffer&& ) = delete;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( m_nCapacity != 0 || nCapacity == 0 ) {
			return false;
		}
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( T ), &pMemory );
		if ( eResult ) {
			m_pData = static_cast<T *>( pMemory );
			m_pRead = m_pData;
			m_pWrite = m_pData;
			m_pLimit = m_pData + nCapacity;
			m_nCapacity = nCapacity;
		}
		return eResult;
	}

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	bool full( void ) const noexcept
	{
		return m_nSize == m_nCapacity && m_nCapacity != 0;
	}

	T *front( void ) noexcept
	{
		return m_nSize == 0 ? nullptr : m_pRead;
	}

	const T *front( void ) const noexcept
	{
		return m_nSize == 0 ? nullptr : m_pRead;
	}

	T *back( void ) noexcept
	{
		return m_nSize == 0 ? nullptr : previous_cursor( m_pWrite );
	}

	const T *back( void ) const noexcept
	{
		return m_nSize == 0 ? nullptr : previous_cursor( m_pWrite );
	}

	// Reserved operations require existing capacity and exclusive mutation.
	template <typename... Args>
	SIR_FORCEINLINE T& emplace_back_reserved( Args&&...args )
	{
		const bool bReady = m_nSize < m_nCapacity;
		SIR_ASSERT( bReady );
		SIR_ASSUME( bReady );
		T *pTarget = m_pWrite;
		new ( pTarget ) T( std::forward<Args>( args )... );
		m_pWrite = next_cursor( pTarget );
		++m_nSize;
		return *pTarget;
	}

	SIR_FORCEINLINE T pop_front_reserved( void ) noexcept
	{
		static_assert( std::is_nothrow_move_constructible<T>::value, "Reserved value pop requires noexcept movement" );
		const bool bReady = m_nSize != 0;
		SIR_ASSERT( bReady );
		SIR_ASSUME( bReady );
		T *pRead = m_pRead;
		T value( std::move( *pRead ) );
		pRead->~T();
		m_pRead = next_cursor( pRead );
		--m_nSize;
		return value;
	}

	template <typename... Args>
	bool emplace_front( Args&&...args )
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == m_nCapacity ), false );
		T *pTarget = previous_cursor( m_pRead );
		new ( pTarget ) T( std::forward<Args>( args )... );
		m_pRead = pTarget;
		++m_nSize;
		return true;
	}

	bool push_front( const T& value )
	{
		return emplace_front( value );
	}

	bool push_front( T&& value )
	{
		return emplace_front( std::move( value ) );
	}

	template <typename... Args>
	bool emplace_back( Args&&...args )
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == m_nCapacity ), false );
		T *pTarget = m_pWrite;
		new ( pTarget ) T( std::forward<Args>( args )... );
		m_pWrite = next_cursor( pTarget );
		++m_nSize;
		return true;
	}

	bool push_back( const T& value )
	{
		return emplace_back( value );
	}

	bool push_back( T&& value )
	{
		return emplace_back( std::move( value ) );
	}

	// Reserved producer/consumer transactions. Callbacks must not reenter or
	// mutate this ring; construction/consumption is completed before publishing
	// the cursor. No temporary output buffer or per-element occupancy update.
	template <typename Producer>
	bool try_produce( uint32_t nCount, Producer& rProducer ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( !( nCount > m_nCapacity - m_nSize ), false );
		const uint32_t iWrite = cursor_index( m_pWrite );
		const SIRSegmentedOps::SplitRun run = SIRSegmentedOps::split_run( m_nCapacity, iWrite, nCount );
		SIRLifetimeOps<T>::construct_generated( m_pWrite, run.nFirst, 0, rProducer );
		SIRLifetimeOps<T>::construct_generated( m_pData, run.nSecond, run.nFirst, rProducer );
		m_pWrite = m_pData + wrap_index( static_cast<uint64_t>( iWrite ) + nCount );
		m_nSize += nCount;
		return true;
	}

	template <typename Consumer>
	bool try_consume( uint32_t nCount, Consumer& rConsumer ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( !( nCount > m_nSize ), false );
		const uint32_t iRead = cursor_index( m_pRead );
		const SIRSegmentedOps::SplitRun run = SIRSegmentedOps::split_run( m_nCapacity, iRead, nCount );
		SIRLifetimeOps<T>::consume_generated( m_pRead, run.nFirst, rConsumer );
		SIRLifetimeOps<T>::consume_generated( m_pData, run.nSecond, rConsumer );
		m_pRead = m_pData + wrap_index( static_cast<uint64_t>( iRead ) + nCount );
		m_nSize -= nCount;
		return true;
	}

	// Batched API for trivially copyable elements. The entire operation either
	// succeeds or leaves the ring unchanged. Source/destination aliasing with
	// this ring's backing allocation is rejected before any modification.
	bool try_push_back_many( const T *pItems, uint32_t nCount ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Bulk push requires trivially copyable elements" );
		if ( nCount == 0 ) {
			return true;
		}
		if ( pItems == nullptr || m_nCapacity == 0 ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( !( nCount > m_nCapacity - m_nSize ), false );
		if ( overlaps_storage( pItems, nCount ) ) {
			return false;
		}

		if constexpr ( std::is_trivial<T>::value ) {
			if ( nCount == 1 ) {
				memcpy( m_pWrite, pItems, sizeof( T ) );
				m_pWrite = next_cursor( m_pWrite );
				++m_nSize;
				return true;
			}
		}
		const uint32_t iTail = cursor_index( m_pWrite );
		const SIRSegmentedOps::SplitRun run = SIRSegmentedOps::split_run( m_nCapacity, iTail, nCount );
		const uint32_t nFirst = run.nFirst;
		if constexpr ( std::is_trivial<T>::value ) {
			SIRMemoryOps::copyBytes( m_pData + iTail, pItems, static_cast<size_t>( nFirst ) * sizeof( T ) );
			if ( nFirst != nCount ) {
				SIRMemoryOps::copyBytes( m_pData, pItems + nFirst, static_cast<size_t>( nCount - nFirst ) * sizeof( T ) );
			}
		} else {
			for ( uint32_t iIndex = 0; iIndex < nFirst; ++iIndex ) {
				new ( m_pData + iTail + iIndex ) T( pItems[iIndex] );
			}
			for ( uint32_t iIndex = nFirst; iIndex < nCount; ++iIndex ) {
				new ( m_pData + iIndex - nFirst ) T( pItems[iIndex] );
			}
		}
		m_pWrite = m_pData + wrap_index( static_cast<uint64_t>( iTail ) + nCount );
		m_nSize += nCount;
		return true;
	}

	bool try_pop_front_many( T *pOutput, uint32_t nCount ) noexcept
	{
		static_assert( std::is_trivially_copyable<T>::value, "Bulk pop requires trivially copyable elements" );
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( !( pOutput == nullptr ), false );
		SIR_CONTAINER_REQUIRE( !( nCount > m_nSize ), false );
		if ( overlaps_storage( pOutput, nCount ) ) {
			return false;
		}

		if ( nCount == 1 ) {
			memcpy( pOutput, m_pRead, sizeof( T ) );
			m_pRead = next_cursor( m_pRead );
			--m_nSize;
			return true;
		}
		const SIRSegmentedOps::SplitRun run = SIRSegmentedOps::split_run( m_nCapacity, cursor_index( m_pRead ), nCount );
		const uint32_t nFirst = run.nFirst;
		SIRMemoryOps::copyBytes( pOutput, m_pRead, static_cast<size_t>( nFirst ) * sizeof( T ) );
		if ( nFirst != nCount ) {
			SIRMemoryOps::copyBytes( pOutput + nFirst, m_pData, static_cast<size_t>( nCount - nFirst ) * sizeof( T ) );
		}
		m_pRead = m_pData + wrap_index( static_cast<uint64_t>( cursor_index( m_pRead ) ) + nCount );
		m_nSize -= nCount;
		return true;
	}

	bool pop_front( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == 0 ), false );
		T *pRead = m_pRead;
		pRead->~T();
		m_pRead = next_cursor( pRead );
		--m_nSize;
		return true;
	}

	bool pop_back( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( m_nSize == 0 ), false );
		T *pLast = previous_cursor( m_pWrite );
		pLast->~T();
		m_pWrite = pLast;
		--m_nSize;
		return true;
	}

	// Destruct live elements in their logical order without repeatedly
	// updating the ring cursor. Trivial types require no element traversal.
	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			const uint32_t nFirst = SIRSegmentedOps::run_length( m_nSize, m_nCapacity - cursor_index( m_pRead ) );
			for ( uint32_t iValue = 0; iValue < nFirst; ++iValue ) {
				m_pRead[iValue].~T();
			}
			for ( uint32_t iValue = 0; iValue < m_nSize - nFirst; ++iValue ) {
				m_pData[iValue].~T();
			}
		}
		m_nSize = 0;
		m_pRead = m_pData;
		m_pWrite = m_pData;
	}

	void clear_and_release( void ) noexcept
	{
		clear();
		SIRRawStorage::deallocate( m_pAllocator, m_pData, static_cast<size_t>( m_nCapacity ) * sizeof( T ), alignof( T ) );
		m_pData = nullptr;
		m_pRead = nullptr;
		m_pWrite = nullptr;
		m_pLimit = nullptr;
		m_nCapacity = 0;
	}

	SIRContainerFootprint footprint( void ) const noexcept
	{
		return { 0, static_cast<uint64_t>( m_nCapacity ) * sizeof( T ), 0, 0, static_cast<uint64_t>( m_nSize * sizeof( T ) ) };
	}

private:
	T *m_pData = nullptr;
	uint32_t m_nSize = 0;
	uint32_t m_nCapacity = 0;
	T *m_pRead = nullptr;
	T *m_pWrite = nullptr;
	T *m_pLimit = nullptr;
	const SIRContainerAllocator *m_pAllocator;

	uint32_t cursor_index( const T *pCursor ) const noexcept
	{
		return static_cast<uint32_t>( ( reinterpret_cast<uintptr_t>( pCursor ) - reinterpret_cast<uintptr_t>( m_pData ) ) / sizeof( T ) );
	}

	T *next_cursor( T *pCursor ) const noexcept
	{
		T *pNext = pCursor + 1;
		return pNext == m_pLimit ? m_pData : pNext;
	}

	T *previous_cursor( T *pCursor ) const noexcept
	{
		return pCursor == m_pData ? m_pLimit - 1 : pCursor - 1;
	}

	bool overlaps_storage( const T *pItems, uint32_t nCount ) const noexcept
	{
		const uintptr_t nStorage = reinterpret_cast<uintptr_t>( m_pData );
		const uintptr_t nInput = reinterpret_cast<uintptr_t>( pItems );
		const uint64_t nStorageBytes = static_cast<uint64_t>( m_nCapacity ) * sizeof( T );
		const uint64_t nInputBytes = static_cast<uint64_t>( nCount ) * sizeof( T );
		if ( nInput >= nStorage ) {
			return nInput - nStorage < nStorageBytes;
		}
		return nStorage - nInput < nInputBytes;
	}

	uint32_t wrap_index( uint64_t iIndex ) const noexcept
	{
		// All callers pass a bounded head plus offset; at most one wrap is possible.
		return SIRIndexOps::wrap_once( iIndex, m_nCapacity );
	}
};

#endif // __SIR_RINGBUFFER_H__
