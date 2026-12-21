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

#ifndef __SIR_LINEARALLOCATOR_H__
#define __SIR_LINEARALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <cstdint>
#include <new>
#include <type_traits>
#include <Core/Base/SIRSpan.h>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Base/SIRArithmeticOps.h>

class SIRMemorySegment;
struct SIRLifetimeLayout;
class SIRMemoryManager;
class SIRLinearAllocator;

// A reserved, disjoint range. The parent owns backing and lifetime; one worker
// owns the cursor. Finish after synchronization, before resetting the parent.
class SIRLinearRange
{
public:
	SIRLinearRange( void ) = default;
	SIRLinearRange( const SIRLinearRange& ) = delete;
	SIRLinearRange& operator=( const SIRLinearRange& ) = delete;
	SIRLinearRange( SIRLinearRange&& ) = delete;
	SIRLinearRange& operator=( SIRLinearRange&& ) = delete;

	template <size_t N, size_t A = 16>
	void *allocFixed( void ) noexcept
	{
		static_assert( N > 0 && N <= UINTPTR_MAX );
		static_assert( A > 0 && ( A & ( A - 1 ) ) == 0 && A <= UINTPTR_MAX );
		const uintptr_t nPadding = -m_nCursor & ( A - 1 );
		const uintptr_t nRemaining = m_nEnd - m_nCursor;
		if constexpr ( N <= UINTPTR_MAX - ( A - 1 ) ) {
			if ( nPadding + N > nRemaining ) {
				return nullptr;
			}
		} else if ( nPadding > nRemaining || N > nRemaining - nPadding ) {
			return nullptr;
		}
		const uintptr_t nAddress = m_nCursor + nPadding;
		m_nCursor = nAddress + N;
		return reinterpret_cast<void *>( nAddress );
	}

	// The caller maintains this alignment invariant between aligned allocations.
	// The alignment check also rejects a cursor changed by a different stride.
	template <size_t N, size_t A = 16>
	void *allocAlignedFixed( void ) noexcept
	{
		static_assert( N > 0 && N <= UINTPTR_MAX );
		static_assert( A > 0 && ( A & ( A - 1 ) ) == 0 && N % A == 0 );
		if ( N > m_nEnd - m_nCursor || ( m_nCursor & ( A - 1 ) ) != 0 ) {
			return nullptr;
		}
		const uintptr_t nAddress = m_nCursor;
		m_nCursor += N;
		return reinterpret_cast<void *>( nAddress );
	}

	template <size_t N, size_t Stride, size_t A = 16>
	void *allocArray( void ) noexcept
	{
		static_assert( N > 0 && Stride > 0 && N <= UINTPTR_MAX / Stride );
		static_assert( A > 0 && Stride % A == 0 );
		return allocFixed<N * Stride, A>();
	}

	uintptr_t getMark( void ) const noexcept
	{
		return m_nCursor - m_nStart;
	}

	bool rewind( uintptr_t nMark ) noexcept
	{
		if ( m_pOwner == nullptr || nMark > getMark() ) {
			return false;
		}
		m_nCursor = m_nStart + nMark;
		return true;
	}

private:
	friend class SIRLinearAllocator;
	uintptr_t m_nCursor = 0;
	uintptr_t m_nEnd = 0;
	uintptr_t m_nStart = 0;
	SIRLinearAllocator *m_pOwner = nullptr;
	uint64_t m_nGeneration = 0;
};

// One-owner bump allocator. Does not call the general-purpose heap.
// Marks rewind logical allocations; trimTo() returns unused trailing pages.
class SIRLinearAllocator
{
public:
	SIRLinearAllocator( void );
	SIRLinearAllocator( const SIRLinearAllocator& ) = delete;
	SIRLinearAllocator& operator=( const SIRLinearAllocator& ) = delete;

	bool init( SIRMemorySegment *pSegment, uint64_t nCommitIncrementBytes = 0, uint64_t nUsableBytes = 0 );

	void *alloc( uint64_t nBytes, uint64_t nAlignment = 16 )
	{
		if ( m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
			return nullptr;
		}
		const uintptr_t nAddress = m_nBase + m_nUsedBytes;
		if ( nAlignment > UINTPTR_MAX || nAddress > UINTPTR_MAX - ( nAlignment - 1 ) ) {
			return nullptr;
		}
		const uintptr_t nAligned = SIR_ALIGN_UP( nAddress, nAlignment );
		const uintptr_t nOffset = nAligned - m_nBase;
		if ( nBytes > UINTPTR_MAX - nOffset ) {
			return nullptr;
		}
		const uintptr_t nEnd = nOffset + static_cast<uintptr_t>( nBytes );
		if ( nEnd > m_nCommittedPrefixBytes && !precommit( nEnd ) ) {
			return nullptr;
		}
		m_nUsedBytes = nEnd;
		return reinterpret_cast<void *>( nAligned );
	}

	void *allocArray( uint64_t nCount, uint64_t nStride, uint64_t nAlignment = 16 )
	{
		if ( nCount == 0 || nStride == 0 || nCount > UINT64_MAX / nStride ) {
			return nullptr;
		}
		if ( !SIR_IS_POWER_OF_TWO( nAlignment ) || ( nStride & ( nAlignment - 1 ) ) != 0 ) {
			return nullptr;
		}
		return alloc( nCount * nStride, nAlignment );
	}

	// Runtime-sized admission within precommitted storage. Owner-exclusive.
	void *allocCommitted( size_t nBytes, size_t nAlignment ) noexcept
	{
		if ( m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
			return nullptr;
		}
		const uintptr_t nAddress = m_nBase + m_nUsedBytes;
		const uintptr_t nPadding = -nAddress & ( nAlignment - 1 );
		const uintptr_t nRemaining = m_nCommittedPrefixBytes - m_nUsedBytes;
		if ( nPadding > nRemaining || nBytes > nRemaining - nPadding ) {
			return nullptr;
		}
		m_nUsedBytes += nPadding + nBytes;
		return reinterpret_cast<void *>( nAddress + nPadding );
	}

	template <typename T>
	SIRSpan<T> allocCommittedArray( uint32_t nCount ) noexcept
	{
		static_assert( std::is_trivially_destructible<T>::value, "Arena arrays must be trivially destructible" );
		if ( nCount == 0 || nCount > SIZE_MAX / sizeof( T ) ) {
			return {};
		}
		T *pStorage = static_cast<T *>( allocCommitted( size_t( nCount ) * sizeof( T ), alignof( T ) ) );
		if ( pStorage == nullptr ) {
			return {};
		}
		for ( uint32_t i = 0; i < nCount; ++i ) {
			::new ( static_cast<void *>( pStorage + i ) ) T{};
		}
		return SIRSpan<T>( pStorage, nCount );
	}

	template <size_t N, size_t A = 16>
	void *allocCommittedFixed( void ) noexcept
	{
		static_assert( N > 0 && N <= UINTPTR_MAX );
		static_assert( A > 0 && ( A & ( A - 1 ) ) == 0 && A <= UINTPTR_MAX );
		const uintptr_t nAddress = m_nBase + m_nUsedBytes;
		const uintptr_t nPadding = -nAddress & ( A - 1 );
		const uintptr_t nRemaining = m_nCommittedPrefixBytes - m_nUsedBytes;
		if constexpr ( N <= UINTPTR_MAX - ( A - 1 ) ) {
			if ( nPadding + N > nRemaining ) {
				return nullptr;
			}
		} else if ( nPadding > nRemaining || N > nRemaining - nPadding ) {
			return nullptr;
		}
		m_nUsedBytes += nPadding + N;
		return reinterpret_cast<void *>( nAddress + nPadding );
	}

	template <size_t N, size_t Stride, size_t A = 16>
	void *allocCommittedArray( void ) noexcept
	{
		static_assert( N > 0 && Stride > 0 && N <= UINTPTR_MAX / Stride );
		static_assert( A > 0 && Stride % A == 0 );
		return allocCommittedFixed<N * Stride, A>();
	}

	template <size_t Bytes, size_t A = 16>
	bool reserveCommittedRange( SIRLinearRange& rRange ) noexcept
	{
		if ( rRange.m_pOwner != nullptr || m_nLiveRanges == UINT32_MAX ) {
			return false;
		}
		void *pMemory = allocCommittedFixed<Bytes, A>();
		if ( pMemory == nullptr ) {
			return false;
		}
		const uintptr_t nStart = reinterpret_cast<uintptr_t>( pMemory );
		rRange.m_nStart = nStart;
		rRange.m_nCursor = nStart;
		rRange.m_nEnd = nStart + Bytes;
		rRange.m_pOwner = this;
		rRange.m_nGeneration = m_nLifetimeGeneration;
		++m_nLiveRanges;
		return true;
	}

	// The descriptor and arena must outlive all users. Reclaim collectively
	// after destroying every container using the descriptor.
	SIRContainerAllocator committedAdapter( uint32_t nDomainId, uint32_t nOwnerTag ) noexcept
	{
		return { this, &allocateAdapter, &deallocateAdapter, nDomainId, nOwnerTag, nullptr };
	}

	bool finishRange( SIRLinearRange& rRange ) noexcept;

	bool hasLiveRanges( void ) const noexcept
	{
		return m_nLiveRanges != 0;
	}

	void *allocPlanned( const SIRLifetimeLayout& layout );
	void *allocPlannedCommitted( const SIRLifetimeLayout& layout ) noexcept;
	bool precommit( uint64_t nBytes );
	uint64_t getMark( void ) const;
	bool rewind( uint64_t nMark );
	bool reset( bool bDecommit = false );
	bool shutdown( void );
	bool trimTo( uint64_t nKeepBytes );

	uint64_t getLifetimeGeneration( void ) const;

	uint64_t getUsedBytes( void ) const
	{
		return m_nUsedBytes;
	}

	uint64_t getCommittedPrefixBytes( void ) const;
	uint64_t getCapacity( void ) const;
	SIRMemorySegment *getSegment( void ) const;

private:
	static void *allocateAdapter( void *pContext, size_t nBytes, size_t nAlignment ) noexcept
	{
		return static_cast<SIRLinearAllocator *>( pContext )->allocCommitted( nBytes, nAlignment );
	}

	static void deallocateAdapter( void *, void *, size_t, size_t ) noexcept
	{
	}

	SIRMemorySegment *m_pSegment;
	uintptr_t m_nBase = 0;
	uintptr_t m_nUsedBytes;
	uint64_t m_nLifetimeGeneration;
	uintptr_t m_nCommittedPrefixBytes;
	uintptr_t m_nCapacity;
	uintptr_t m_nCommitIncrementBytes;
	uint32_t m_nLiveRanges = 0;
};

#endif // __SIR_LINEARALLOCATOR_H__
