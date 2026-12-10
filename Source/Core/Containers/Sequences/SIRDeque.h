// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIRDEQUE_H__
#define __SIRDEQUE_H__

#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>
#include <Core/Containers/Detail/SIRSequenceOps.h>

#include <Core/Containers/Detail/SIRPackedStorageOps.h>
#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <new>
#include <cstring>
#include <type_traits>
#include <utility>

// Allocator-backed contiguous circular deque. O(1) amortized push/pop,
// with raw-element storage and no optional/presence overhead per slot.
template <typename T>
class SIRDeque
{
public:
	explicit SIRDeque( const SIRContainerAllocator *pAllocator ) noexcept
		: m_pAllocator( pAllocator )
	{
		static_assert( std::is_nothrow_move_constructible<T>::value, "Deque resize requires nonthrowing move" );
	}

	~SIRDeque( void ) noexcept
	{
		clear();
		SIRRawStorage::deallocate( m_pAllocator, m_pData, sizeof( T ) * m_nCapacity, alignof( T ) );
	}

	SIRDeque( const SIRDeque& ) = delete;
	SIRDeque& operator=( const SIRDeque& ) = delete;

	SIRDeque( SIRDeque&& other ) noexcept
		: m_pAllocator( other.m_pAllocator ),
		  m_pData( other.m_pData ),
		  m_nCapacity( other.m_nCapacity ),
		  m_pRead( other.m_pRead ),
		  m_pWrite( other.m_pWrite ),
		  m_pLimit( other.m_pLimit ),
		  m_nSize( other.m_nSize )
	{
		other.m_pData = nullptr;
		other.m_nCapacity = 0;
		other.m_pRead = nullptr;
		other.m_pWrite = nullptr;
		other.m_pLimit = nullptr;
		other.m_nSize = 0;
	}

	uint32_t size( void ) const noexcept
	{
		return m_nSize;
	}

	bool empty( void ) const noexcept
	{
		return m_nSize == 0;
	}

	uint32_t capacity( void ) const noexcept
	{
		return m_nCapacity;
	}

	T& front( void ) noexcept
	{
		SIR_ASSERT( m_nSize );
		return *m_pRead;
	}

	T& back( void ) noexcept
	{
		SIR_ASSERT( m_nSize );
		return *previous_cursor( m_pWrite );
	}

	const T& front( void ) const noexcept
	{
		SIR_ASSERT( m_nSize );
		return *m_pRead;
	}

	const T& back( void ) const noexcept
	{
		SIR_ASSERT( m_nSize );
		return *previous_cursor( m_pWrite );
	}

	T& operator[]( uint32_t iIndex ) noexcept
	{
		SIR_ASSERT( iIndex < m_nSize );
		return m_pData[physical( iIndex )];
	}

	const T& operator[]( uint32_t iIndex ) const noexcept
	{
		SIR_ASSERT( iIndex < m_nSize );
		return m_pData[physical( iIndex )];
	}

	bool reserve( uint32_t nCapacity )
	{
		if ( nCapacity <= m_nCapacity ) {
			return true;
		}
		if ( nCapacity > SIZE_MAX / sizeof( T ) ) {
			return false;
		}
		if ( m_pData != nullptr && m_nSize <= static_cast<uint32_t>( m_pLimit - m_pRead ) ) {
			if ( SIRAppendOps::try_expand_storage( m_pAllocator, m_pData, m_nCapacity, nCapacity ) ) {
				m_pLimit = m_pData + nCapacity;
				m_pWrite = m_pRead + m_nSize;
				m_nCapacity = nCapacity;
				return true;
			}
		}
		if constexpr ( std::is_trivially_copyable<T>::value && std::is_trivially_destructible<T>::value ) {
			// Small copies are cheaper than allocator expansion bookkeeping.
			if ( size_t( m_nSize ) * sizeof( T ) >= 4096 && m_nSize > static_cast<uint32_t>( m_pLimit - m_pRead ) ) {
				const uint32_t nSuffix = static_cast<uint32_t>( m_pLimit - m_pRead );
				const uint32_t nPrefix = m_nSize - nSuffix;
				const uint32_t nExtra = nCapacity - m_nCapacity;
				if ( SIRAppendOps::try_expand_storage( m_pAllocator, m_pData, m_nCapacity, nCapacity ) ) {
					// Keep one live run in place. Move the prefix into the new tail
					// if it fits; otherwise slide the high run to the new end.
					if ( nPrefix <= nExtra && nPrefix <= nSuffix ) {
						SIRMemoryOps::moveBytes( m_pLimit, m_pData, size_t( nPrefix ) * sizeof( T ) );
						m_pWrite = m_pLimit + nPrefix;
						if ( m_pWrite == m_pData + nCapacity ) {
							m_pWrite = m_pData;
						}
					} else {
						SIRMemoryOps::moveBytes( m_pRead + nExtra, m_pRead, size_t( nSuffix ) * sizeof( T ) );
						m_pRead += nExtra;
					}
					m_nCapacity = nCapacity;
					m_pLimit = m_pData + nCapacity;
					return true;
				}
			}
		}
		void *pMemory = nullptr;
		bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, size_t( nCapacity ) * sizeof( T ), alignof( T ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}
		T *pNew = static_cast<T *>( pMemory );
		relocate_live( pNew );
		SIRRawStorage::deallocate( m_pAllocator, m_pData, sizeof( T ) * m_nCapacity, alignof( T ) );
		m_pData = pNew;
		m_nCapacity = nCapacity;
		m_pRead = pNew;
		m_pLimit = pNew + nCapacity;
		m_pWrite = m_nSize == nCapacity ? pNew : pNew + m_nSize;
		return true;
	}

	// Caller establishes one free slot; the existing allocation cannot grow.
	template <bool bFront = false, typename... Args>
	SIR_FORCEINLINE T& emplace_reserved( Args&&...args )
	{
		const bool bReady = m_nSize < m_nCapacity;
		SIR_ASSERT( bReady );
		SIR_ASSUME( bReady );
		T *pTarget = bFront ? previous_cursor( m_pRead ) : m_pWrite;
		SIRLifetimeOps<T>::construct( pTarget, std::forward<Args>( args )... );
		if constexpr ( bFront ) {
			m_pRead = pTarget;
		} else {
			m_pWrite = next_cursor( pTarget );
		}
		++m_nSize;
		return *pTarget;
	}

	// Caller establishes a nonempty deque. Preserve existing cursor semantics.
	template <bool bBack = false>
	SIR_FORCEINLINE T pop_reserved( void ) noexcept
	{
		static_assert( std::is_nothrow_move_constructible<T>::value, "Reserved value pop requires noexcept movement" );
		const bool bReady = m_nSize != 0;
		SIR_ASSERT( bReady );
		SIR_ASSUME( bReady );
		T *pTarget = bBack ? previous_cursor( m_pWrite ) : m_pRead;
		T value( std::move( *pTarget ) );
		SIRLifetimeOps<T>::destroy_one( pTarget );
		--m_nSize;
		if constexpr ( bBack ) {
			m_pWrite = pTarget;
			if ( m_nSize == 0 ) {
				m_pRead = m_pData;
				m_pWrite = m_pData;
			}
		} else {
			m_pRead = next_cursor( pTarget );
		}
		return value;
	}

	template <typename... Args>
	bool emplace_back( Args&&...args )
	{
		if ( m_nSize == m_nCapacity ) {
			if constexpr ( std::is_trivial<T>::value && std::is_trivially_constructible<T, Args...>::value ) {
				T staged( std::forward<Args>( args )... );
				const bool eResult = ensure_room();
				if ( !eResult ) {
					return eResult;
				}
				T *pWrite = m_pWrite;
				SIRLifetimeOps<T>::construct( pWrite, std::move( staged ) );
				m_pWrite = next_cursor( pWrite );
				++m_nSize;
				return true;
			} else {
				return grow_and_emplace<false>( std::forward<Args>( args )... );
			}
		}
		T *pWrite = m_pWrite;
		SIRLifetimeOps<T>::construct( pWrite, std::forward<Args>( args )... );
		m_pWrite = next_cursor( pWrite );
		++m_nSize;
		return true;
	}

	template <typename... Args>
	bool emplace_front( Args&&...args )
	{
		if ( m_nSize == m_nCapacity ) {
			if constexpr ( std::is_trivial<T>::value && std::is_trivially_constructible<T, Args...>::value ) {
				T staged( std::forward<Args>( args )... );
				const bool eResult = ensure_room();
				if ( !eResult ) {
					return eResult;
				}
				T *pRead = previous_cursor( m_pRead );
				SIRLifetimeOps<T>::construct( pRead, std::move( staged ) );
				m_pRead = pRead;
				++m_nSize;
				return true;
			} else {
				return grow_and_emplace<true>( std::forward<Args>( args )... );
			}
		}
		T *pRead = previous_cursor( m_pRead );
		SIRLifetimeOps<T>::construct( pRead, std::forward<Args>( args )... );
		m_pRead = pRead;
		++m_nSize;
		return true;
	}

	// Reserved producer/consumer transactions. The complete range must fit
	// in existing capacity; callbacks must not reenter or mutate this deque.
	template <bool bFront = false, typename Producer>
	bool try_produce( uint32_t nCount, Producer& rProducer ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( !( nCount > m_nCapacity - m_nSize ), false );
		uint32_t iStart = cursor_index( bFront ? m_pRead : m_pWrite );
		if constexpr ( bFront ) {
			iStart = iStart >= nCount ? iStart - nCount : m_nCapacity - ( nCount - iStart );
		}
		const SIRSegmentedOps::SplitRun run = SIRSegmentedOps::split_run( m_nCapacity, iStart, nCount );
		SIRLifetimeOps<T>::construct_generated( m_pData + iStart, run.nFirst, 0, rProducer );
		SIRLifetimeOps<T>::construct_generated( m_pData, run.nSecond, run.nFirst, rProducer );
		if constexpr ( bFront ) {
			m_pRead = m_pData + iStart;
		} else {
			m_pWrite = m_pData + SIRIndexOps::wrap_offset( iStart, nCount, m_nCapacity );
		}
		m_nSize += nCount;
		return true;
	}

	template <bool bBack = false, typename Consumer>
	bool try_consume( uint32_t nCount, Consumer& rConsumer ) noexcept
	{
		if ( nCount == 0 ) {
			return true;
		}
		SIR_CONTAINER_REQUIRE( !( nCount > m_nSize ), false );
		uint32_t iStart = cursor_index( bBack ? m_pWrite : m_pRead );
		if constexpr ( bBack ) {
			iStart = iStart >= nCount ? iStart - nCount : m_nCapacity - ( nCount - iStart );
		}
		const SIRSegmentedOps::SplitRun run = SIRSegmentedOps::split_run( m_nCapacity, iStart, nCount );
		if constexpr ( bBack ) {
			SIRLifetimeOps<T>::template consume_generated<true>( m_pData, run.nSecond, rConsumer );
			SIRLifetimeOps<T>::template consume_generated<true>( m_pData + iStart, run.nFirst, rConsumer );
			m_pWrite = m_pData + iStart;
		} else {
			SIRLifetimeOps<T>::consume_generated( m_pData + iStart, run.nFirst, rConsumer );
			SIRLifetimeOps<T>::consume_generated( m_pData, run.nSecond, rConsumer );
			m_pRead = m_pData + SIRIndexOps::wrap_offset( iStart, nCount, m_nCapacity );
		}
		m_nSize -= nCount;
		return true;
	}

	// Bulk append commits once, and copies at most two contiguous ring spans.
	// The source must not overlap the deque's owned storage: growth may move it.
	bool append_range( const T *pValues, uint32_t nCount )
	{
		static_assert( std::is_nothrow_copy_constructible<T>::value, "Bulk deque append requires nonthrowing copy construction" );
		if ( nCount == 0 ) {
			return true;
		}
		if ( pValues == nullptr ) {
			return false;
		}
		if ( nCount > UINT32_MAX - m_nSize ) {
			return false;
		}

		const size_t nInputBytes = static_cast<size_t>( nCount ) * sizeof( T );
		const uintptr_t nSource = reinterpret_cast<uintptr_t>( pValues );
		const uintptr_t nOwned = reinterpret_cast<uintptr_t>( m_pData );
		const size_t nOwnedBytes = static_cast<size_t>( m_nCapacity ) * sizeof( T );
		if ( m_pData != nullptr ) {
			const bool bSourceInside = nSource >= nOwned && nSource - nOwned < nOwnedBytes;
			const bool bSourceCrosses = nSource < nOwned && nOwned - nSource < nInputBytes;
			if ( bSourceInside || bSourceCrosses ) {
				return false;
			}
		}

		const uint32_t nRequired = m_nSize + nCount;
		if ( nRequired > m_nCapacity ) {
			uint32_t nCapacity = m_nCapacity == 0 ? 8 : m_nCapacity;
			while ( nCapacity < nRequired ) {
				if ( nCapacity > UINT32_MAX / 2 ) {
					nCapacity = nRequired;
					break;
				}
				nCapacity *= 2;
			}
			const bool eResult = reserve( nCapacity );
			if ( !eResult ) {
				return eResult;
			}
		}

		const uint32_t iWrite = cursor_index( m_pWrite );
		const uint32_t nFirst = SIRSegmentedOps::run_length( nCount, m_nCapacity - iWrite );
		SIRLifetimeOps<T>::copy_construct_range( m_pData + iWrite, pValues, nFirst );
		if ( nFirst != nCount ) {
			SIRLifetimeOps<T>::copy_construct_range( m_pData, pValues + nFirst, nCount - nFirst );
		}
		m_pWrite = m_pData + SIRIndexOps::wrap_offset( iWrite, nCount, m_nCapacity );
		m_nSize = nRequired;
		return true;
	}

	// Pop a batch without repeating capacity tests or ring-index updates.
	uint32_t pop_front_range( uint32_t nCount ) noexcept
	{
		const uint32_t nRemoved = nCount < m_nSize ? nCount : m_nSize;
		if ( nRemoved == 0 ) {
			return 0;
		}

		const uint32_t nFirst = SIRSegmentedOps::run_length( nRemoved, m_nCapacity - cursor_index( m_pRead ) );
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			for ( uint32_t iIndex = 0; iIndex < nFirst; ++iIndex ) {
				SIRLifetimeOps<T>::destroy_one( m_pRead + iIndex );
			}
			for ( uint32_t iIndex = 0; iIndex < nRemoved - nFirst; ++iIndex ) {
				SIRLifetimeOps<T>::destroy_one( m_pData + iIndex );
			}
		}

		m_nSize -= nRemoved;
		if ( m_nSize == 0 ) {
			m_pRead = m_pData;
			m_pWrite = m_pData;
		} else {
			m_pRead = m_pData + SIRIndexOps::wrap_offset( cursor_index( m_pRead ), nRemoved, m_nCapacity );
		}
		return nRemoved;
	}

	bool pop_front( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( empty() ), false );
		T *pRead = m_pRead;
		SIRLifetimeOps<T>::destroy_one( pRead );
		m_pRead = next_cursor( pRead );
		--m_nSize;
		return true;
	}

	bool pop_back( void ) noexcept
	{
		SIR_CONTAINER_REQUIRE( !( empty() ), false );
		T *pLast = previous_cursor( m_pWrite );
		SIRLifetimeOps<T>::destroy_one( pLast );
		m_pWrite = pLast;
		--m_nSize;
		if ( m_nSize == 0 ) {
			m_pRead = m_pData;
			m_pWrite = m_pData;
		}
		return true;
	}

	void clear( void ) noexcept
	{
		if constexpr ( !std::is_trivially_destructible<T>::value ) {
			if ( m_nSize != 0 ) {
				const uint32_t nFirst = SIRSegmentedOps::run_length( m_nSize, m_nCapacity - cursor_index( m_pRead ) );
				for ( uint32_t i = 0; i < nFirst; ++i ) {
					SIRLifetimeOps<T>::destroy_one( m_pRead + i );
				}
				for ( uint32_t i = 0; i < m_nSize - nFirst; ++i ) {
					SIRLifetimeOps<T>::destroy_one( m_pData + i );
				}
			}
		}
		m_pRead = m_pData;
		m_pWrite = m_pData;
		m_nSize = 0;
	}

private:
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

	uint32_t physical( uint32_t iOffset ) const noexcept
	{
		return SIRIndexOps::wrap_offset( cursor_index( m_pRead ), iOffset, m_nCapacity );
	}

	bool ensure_room( void )
	{
		if ( m_nCapacity > UINT32_MAX / 2 ) {
			return false;
		}
		if constexpr ( std::is_trivially_copyable<T>::value && sizeof( T ) <= 16 ) {
			if ( m_nCapacity == 0 ) {
				const bool eResult = reserve( 32 );
				if ( eResult ) {
					return eResult;
				}
			}
		}
		return reserve( m_nCapacity == 0 ? 8 : m_nCapacity * 2 );
	}

	static void relocate_run( T *pDestination, T *pSource, uint32_t nCount ) noexcept
	{
		if constexpr ( std::is_trivially_copyable<T>::value && std::is_trivially_destructible<T>::value ) {
			if ( nCount != 0 ) {
				SIRMemoryOps::copyBytes( pDestination, pSource, static_cast<size_t>( nCount ) * sizeof( T ) );
			}
		} else {
			for ( uint32_t iItem = 0; iItem < nCount; ++iItem ) {
				SIRLifetimeOps<T>::construct( pDestination + iItem, std::move( pSource[iItem] ) );
				SIRLifetimeOps<T>::destroy_one( pSource + iItem );
			}
		}
	}

	void relocate_live( T *pDestination ) noexcept
	{
		if ( m_nSize == 0 ) {
			return;
		}
		const SIRSegmentedOps::SplitRun runs = SIRSegmentedOps::split_run( m_nCapacity, cursor_index( m_pRead ), m_nSize );
		relocate_run( pDestination, m_pRead, runs.nFirst );
		relocate_run( pDestination + runs.nFirst, m_pData, runs.nSecond );
	}

	template <bool FRONT, typename... Args>
#if defined( __GNUC__ ) || defined( __clang__ )
	__attribute__( ( noinline ) )
#elif defined( _MSC_VER )
	__declspec( noinline )
#endif
	bool grow_and_emplace( Args&&...args )
	{
		if ( m_nCapacity > UINT32_MAX / 2 ) {
			return false;
		}
		const uint32_t nCapacity = m_nCapacity == 0 ? 8 : m_nCapacity * 2;
		size_t nBytes = 0;
		if ( !SIRArithmeticOps::checkedMultiply( nCapacity, sizeof( T ), &nBytes ) ) {
			return false;
		}
		void *pMemory = nullptr;
		const bool eResult = SIRRawStorage::tryAllocate( m_pAllocator, nBytes, alignof( T ), &pMemory );
		if ( !eResult ) {
			return eResult;
		}

		struct PendingAllocation
		{
			const SIRContainerAllocator *pAllocator;
			void *pMemory;
			size_t nBytes;

			~PendingAllocation( void ) noexcept
			{
				SIRRawStorage::deallocate( pAllocator, pMemory, nBytes, alignof( T ) );
			}
		} pending{ m_pAllocator, pMemory, nBytes };

		T *pNew = static_cast<T *>( pMemory );
		SIRLifetimeOps<T>::construct( pNew + ( FRONT ? 0 : m_nSize ), std::forward<Args>( args )... );
		relocate_live( pNew + ( FRONT ? 1 : 0 ) );
		SIRRawStorage::deallocate( m_pAllocator, m_pData, static_cast<size_t>( m_nCapacity ) * sizeof( T ), alignof( T ) );
		pending.pMemory = nullptr;

		m_pData = pNew;
		m_pRead = pNew;
		m_nCapacity = nCapacity;
		++m_nSize;
		m_pWrite = pNew + m_nSize;
		m_pLimit = pNew + nCapacity;
		return true;
	}
	const SIRContainerAllocator *m_pAllocator;
	T *m_pData = nullptr;
	uint32_t m_nCapacity = 0;
	T *m_pRead = nullptr;
	T *m_pWrite = nullptr;
	T *m_pLimit = nullptr;
	uint32_t m_nSize = 0;
};
#endif // __SIRDEQUE_H__
