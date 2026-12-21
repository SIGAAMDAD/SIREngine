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

#ifndef __SIR_CONCURRENTAPPENDBUFFER_H__
#define __SIR_CONCURRENTAPPENDBUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRAssertCore.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>



// Append-only producer phase followed by externally synchronized seal/read
// phase. Caller joins all producers before seal, and all readers before reset.
// A reservation count is never used as evidence that construction has finished.
template <typename T>
class SIRConcurrentAppendBuffer
{
	static_assert( std::is_trivially_copyable<T>::value && std::is_nothrow_default_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value,
		"Initial concurrent append payload must be trivial and nonthrowing" );

public:
	explicit SIRConcurrentAppendBuffer( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Storage( pAllocator )
	{
	}

	SIRConcurrentAppendBuffer( const SIRConcurrentAppendBuffer& ) = delete;
	SIRConcurrentAppendBuffer& operator=( const SIRConcurrentAppendBuffer& ) = delete;
	SIRConcurrentAppendBuffer( SIRConcurrentAppendBuffer&& ) = delete;
	SIRConcurrentAppendBuffer& operator=( SIRConcurrentAppendBuffer&& ) = delete;
	~SIRConcurrentAppendBuffer( void ) = default;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		return m_Storage.initialize( nCapacity );
	}

	// Successful reservations cannot be cancelled: the caller must finish every
	// reserved slot and release the span before the producer barrier and seal.
	bool try_reserve_range( uint32_t nCount, SIRSpan<T>& rOutput ) noexcept
	{
		rOutput = SIRSpan<T>();
		if ( m_bSealed.load( std::memory_order_acquire ) ) {
			return false;
		}
		if ( nCount == 0 ) {
			return true;
		}
		uint32_t iBegin = m_nClaimed.load( std::memory_order_relaxed );
		for ( uint32_t i = 0; i < SIRConcurrentRingOps::RETRY_LIMIT; ++i ) {
			if ( nCount > m_Storage.size() - iBegin ) {
				return false;
			}
			if ( m_nClaimed.compare_exchange_weak( iBegin, iBegin + nCount, std::memory_order_relaxed ) ) {
				rOutput = SIRSpan<T>( m_Storage.data() + iBegin, nCount );
				return true;
			}
		}
		return false;
	}

	bool append_range( SIRSpan<const T> rInput ) noexcept
	{
		if ( rInput.size() > UINT32_MAX ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( rInput.empty() || rInput.data() != nullptr, false );
		SIRSpan<T> output{};
		const bool eResult = try_reserve_range( ( uint32_t )rInput.size(), output );
		if ( eResult && !output.empty() ) {
			memcpy( output.data(), rInput.data(), output.size_bytes() );
		}
		return eResult;
	}

	// A worker-local staging cache for unknown output counts. Failed flushes
	// retain the pending values; a successful append accepts exactly one value.
	template <uint32_t Capacity = 64>
	class WriterCache
	{
		static_assert( Capacity != 0, "Nonzero cache capacity required" );

	public:
		explicit WriterCache( SIRConcurrentAppendBuffer& rOwner ) noexcept
			: m_rOwner( rOwner )
		{
		}

		WriterCache( const WriterCache& ) = delete;
		WriterCache& operator=( const WriterCache& ) = delete;
		WriterCache( WriterCache&& ) = delete;
		WriterCache& operator=( WriterCache&& ) = delete;
		~WriterCache( void ) = default;

		bool append( const T& rValue ) noexcept
		{
			if ( m_nPending == Capacity ) {
				const bool eResult = flush();
				if ( !eResult ) {
					return eResult;
				}
			}
			m_szValues[m_nPending++] = rValue;
			return true;
		}

		bool flush( void ) noexcept
		{
			if ( m_nPending == 0 ) {
				return true;
			}
			const bool eResult = m_rOwner.append_range( SIRSpan<const T>( m_szValues, m_nPending ) );
			if ( eResult ) {
				m_nPending = 0;
			}
			return eResult;
		}

		constexpr uint32_t pending( void ) const noexcept
		{
			return m_nPending;
		}

	private:
		SIRConcurrentAppendBuffer& m_rOwner;
		T m_szValues[Capacity];
		uint32_t m_nPending = 0;
	};

	template <uint32_t Capacity = 256>
	class AdaptiveWriterCache
	{
		static_assert( Capacity != 0, "Nonzero staging capacity" );

	public:
		explicit AdaptiveWriterCache( SIRConcurrentAppendBuffer& rOwner, uint32_t nInitial = 16 ) noexcept
			: m_rOwner( rOwner ),
			  m_nLimit( std::max( uint32_t( 1 ), std::min( nInitial, Capacity ) ) )
		{
		}

		AdaptiveWriterCache( const AdaptiveWriterCache& ) = delete;
		AdaptiveWriterCache& operator=( const AdaptiveWriterCache& ) = delete;
		AdaptiveWriterCache( AdaptiveWriterCache&& ) = delete;
		AdaptiveWriterCache& operator=( AdaptiveWriterCache&& ) = delete;
		~AdaptiveWriterCache( void ) = default;

		bool append( const T& rValue ) noexcept
		{
			if ( m_nPending == m_nLimit ) {
				const bool eResult = flush();
				if ( !eResult ) {
					return eResult;
				}
				m_nLimit += std::min( m_nLimit, Capacity - m_nLimit );
			}
			m_szValues[m_nPending++] = rValue;
			return true;
		}

		bool flush( void ) noexcept
		{
			if ( m_nPending == 0 ) {
				return true;
			}
			const bool eResult = m_rOwner.append_range( SIRSpan<const T>( m_szValues, m_nPending ) );
			if ( eResult ) {
				m_nPending = 0;
			}
			return eResult;
		}

	private:
		SIRConcurrentAppendBuffer& m_rOwner;
		T m_szValues[Capacity];
		uint32_t m_nPending = 0;
		uint32_t m_nLimit;
	};

	struct ReservationHole
	{
		uint32_t iOffset = 0;
		uint32_t nCount = 0;
	};

	// One cache per producer, exclusive writer ownership. Capacity must account
	// for up to Capacity-1 unused slots per producer. Finish emits that tail;
	// the barrier owner calls trySealCompacted with all emitted holes.
	template <uint32_t Capacity = 64>
	class DirectWriterCache
	{
		static_assert( Capacity != 0, "Nonzero cache capacity required" );

	public:
		explicit DirectWriterCache( SIRConcurrentAppendBuffer& rOwner ) noexcept
			: m_rOwner( rOwner )
		{
		}

		DirectWriterCache( const DirectWriterCache& ) = delete;
		DirectWriterCache& operator=( const DirectWriterCache& ) = delete;
		DirectWriterCache( DirectWriterCache&& ) = delete;
		DirectWriterCache& operator=( DirectWriterCache&& ) = delete;
		~DirectWriterCache( void ) = default;

		bool append( const T& rValue ) noexcept
		{
			if ( m_bFinished ) {
				return false;
			}
			if ( m_nWritten == m_nCapacity ) {
				SIRSpan<T> rRange{};
				const bool eResult = m_rOwner.try_reserve_range( Capacity, rRange );
				if ( !eResult ) {
					return eResult;
				}
				m_pData = rRange.data();
				m_nCapacity = ( uint32_t )rRange.size();
				m_nWritten = 0;
			}
			m_pData[m_nWritten++] = rValue;
			return true;
		}

		ReservationHole finish( void )
		{
			SIR_ASSERT( ( !m_bFinished ) && "SIRConcurrentAppendBuffer::finish: !m_bFinished" );
			m_bFinished = true;
			if ( m_nWritten == m_nCapacity ) {
				return {};
			}
			return { ( uint32_t )( m_pData - m_rOwner.m_Storage.data() ) + m_nWritten, m_nCapacity - m_nWritten };
		}

	private:
		SIRConcurrentAppendBuffer& m_rOwner;
		T *m_pData = nullptr;
		uint32_t m_nCapacity = 0;
		uint32_t m_nWritten = 0;
		bool m_bFinished = false;
	};

	// After the producer barrier, pass every nonempty hole in ascending offset
	// order. Zero-size entries are ignored. Preserve global reservation order
	// of live values and seal only after the entire compaction is complete.
	bool try_seal_compacted( SIRSpan<const ReservationHole> rHoles ) noexcept
	{
		if ( m_bSealed.load( std::memory_order_relaxed ) ) {
			return false;
		}
		const uint32_t nClaimed = m_nClaimed.load( std::memory_order_relaxed );
		uint32_t nPrevious = 0;
		for ( const ReservationHole& rHole : rHoles ) {
			if ( rHole.nCount == 0 ) {
				continue;
			}
			if ( rHole.iOffset < nPrevious || rHole.iOffset > nClaimed || rHole.nCount > nClaimed - rHole.iOffset ) {
				return false;
			}
			nPrevious = rHole.iOffset + rHole.nCount;
		}
		uint32_t iRead = 0;
		uint32_t iWrite = 0;
		for ( const ReservationHole& rHole : rHoles ) {
			if ( rHole.nCount == 0 ) {
				continue;
			}
			const uint32_t nLive = rHole.iOffset - iRead;
			if ( iRead != iWrite && nLive != 0 ) {
				memmove( m_Storage.data() + iWrite, m_Storage.data() + iRead, size_t( nLive ) * sizeof( T ) );
			}
			iWrite += nLive;
			iRead = rHole.iOffset + rHole.nCount;
		}
		const uint32_t nTail = nClaimed - iRead;
		if ( iWrite != iRead && nTail != 0 ) {
			memmove( m_Storage.data() + iWrite, m_Storage.data() + iRead, size_t( nTail ) * sizeof( T ) );
		}
		m_nClaimed.store( iWrite + nTail, std::memory_order_relaxed );
		m_bSealed.store( true, std::memory_order_release );
		return true;
	}

	// Unordered output: fill holes below the compacted size from the live
	// suffix. All producers must be joined and holes sorted as for ordered seal.
	bool try_seal_compacted_unordered( SIRSpan<const ReservationHole> rHoles ) noexcept
	{
		if ( m_bSealed.load( std::memory_order_relaxed ) ) {
			return false;
		}
		const uint32_t nClaimed = m_nClaimed.load( std::memory_order_relaxed );
		uint32_t nPrevious = 0;
		uint32_t nLive = nClaimed;
		for ( const ReservationHole& rHole : rHoles ) {
			if ( rHole.nCount == 0 ) {
				continue;
			}
			if ( rHole.iOffset < nPrevious || rHole.iOffset > nClaimed || rHole.nCount > nClaimed - rHole.iOffset ) {
				return false;
			}
			nPrevious = rHole.iOffset + rHole.nCount;
			nLive -= rHole.nCount;
		}
		size_t iReverse = rHoles.size();
		uint32_t iRead = nClaimed;
		for ( const ReservationHole& rHole : rHoles ) {
			if ( rHole.iOffset >= nLive || rHole.nCount == 0 ) {
				continue;
			}
			uint32_t iWrite = rHole.iOffset;
			uint32_t nRemaining = std::min( rHole.nCount, nLive - iWrite );
			while ( nRemaining != 0 ) {
				while ( iReverse != 0 && rHoles[iReverse - 1].nCount == 0 ) {
					--iReverse;
				}
				const uint32_t iLimit = iReverse == 0 ? nLive : std::max( nLive, rHoles[iReverse - 1].iOffset + rHoles[iReverse - 1].nCount );
				if ( iRead <= iLimit && iReverse != 0 ) {
					iRead = rHoles[--iReverse].iOffset;
					continue;
				}
				const uint32_t nCopy = std::min( nRemaining, iRead - iLimit );
				SIR_ASSUME( nCopy != 0 );
				iRead -= nCopy;
				memcpy( m_Storage.data() + iWrite, m_Storage.data() + iRead, size_t( nCopy ) * sizeof( T ) );
				iWrite += nCopy;
				nRemaining -= nCopy;
			}
		}
		m_nClaimed.store( nLive, std::memory_order_relaxed );
		m_bSealed.store( true, std::memory_order_release );
		return true;
	}

	// Exclusive pre-producer phase. Assign exact worker partitions in one
	// prefix-sum pass; worker writes require no atomic reservation. All
	// counts must be filled before the existing producer barrier and seal.
	bool try_prepare_partitions( SIRSpan<const uint32_t> rCounts, SIRSpan<SIRSpan<T>> rPartitions ) noexcept
	{
		if ( rCounts.size() != rPartitions.size() || m_bSealed.load( std::memory_order_relaxed ) || m_nClaimed.load( std::memory_order_relaxed ) != 0 ) {
			return false;
		}
		SIR_CONTAINER_TRY_REQUIRE( rCounts.empty() || ( rCounts.data() != nullptr && rPartitions.data() != nullptr ), false );
		uint64_t nTotal = 0;
		for ( uint32_t nCount : rCounts ) {
			nTotal += nCount;
			if ( nTotal > m_Storage.size() ) {
				return false;
			}
		}
		uint32_t iStart = 0;
		for ( size_t i = 0; i < rCounts.size(); ++i ) {
			rPartitions[i] = SIRSpan<T>( rCounts[i] == 0 ? nullptr : m_Storage.data() + iStart, rCounts[i] );
			iStart += rCounts[i];
		}
		m_nClaimed.store( iStart, std::memory_order_relaxed );
		return true;
	}

	void seal( void ) noexcept
	{
		m_bSealed.store( true, std::memory_order_release );
	}

	SIRSpan<const T> view( void ) const noexcept
	{
		if ( !m_bSealed.load( std::memory_order_acquire ) ) {
			return SIRSpan<const T>();
		}
		return SIRSpan<const T>( m_Storage.data(), m_nClaimed.load( std::memory_order_relaxed ) );
	}

	void reset( void ) noexcept
	{
		m_nClaimed.store( 0, std::memory_order_relaxed );
		m_bSealed.store( false, std::memory_order_release );
	}

private:
	SIRConcurrentStorage<T> m_Storage;
	alignas( SIRConcurrentRingOps::CACHE_LINE ) std::atomic<uint32_t> m_nClaimed{ 0 };
	std::atomic<bool> m_bSealed{ false };
};

#endif // __SIR_CONCURRENTAPPENDBUFFER_H__
