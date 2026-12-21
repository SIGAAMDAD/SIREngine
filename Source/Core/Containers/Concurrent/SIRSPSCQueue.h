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

#ifndef __SIR_SPSCQUEUE_H__
#define __SIR_SPSCQUEUE_H__

#include <Core/SIRPCH.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on


// Exactly one producer and one consumer. Single-release publication of a batch.
// Capacity is a power of two. Batch calls return OK for any nonzero transfer;
// nTransferred is authoritative, FULL/EMPTY mean zero transfer.
template <typename T>
class SIRSPSCQueue
{
	static_assert( std::is_trivially_copyable<T>::value && std::is_nothrow_default_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value,
		"Initial SPSC payload must be trivial and nonthrowing" );

public:
	explicit SIRSPSCQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Storage( pAllocator )
	{
	}

	SIRSPSCQueue( const SIRSPSCQueue& ) = delete;
	SIRSPSCQueue& operator=( const SIRSPSCQueue& ) = delete;
	SIRSPSCQueue( SIRSPSCQueue&& ) = delete;
	SIRSPSCQueue& operator=( SIRSPSCQueue&& ) = delete;
	~SIRSPSCQueue( void ) = default;

	bool initialize( uint32_t nCapacity ) noexcept
	{
		if ( !SIRConcurrentRingOps::valid_capacity( nCapacity ) ) {
			return false;
		}
		return m_Storage.initialize( nCapacity );
	}

	constexpr uint32_t capacity( void ) const noexcept
	{
		return m_Storage.size();
	}

	bool try_push( const T& rValue ) noexcept
	{
		return push( rValue );
	}

	bool try_pop( T& rValue ) noexcept
	{
		return pop( rValue );
	}

	bool push( const T& rValue ) noexcept
	{
		const uint32_t nCapacity = m_Storage.size();
		SIR_CONTAINER_REQUIRE( nCapacity != 0 && m_Producer.nOffered == 0, false );
		const uint64_t iWrite = m_Producer.nPosition.load( std::memory_order_relaxed );
		if ( iWrite - m_Producer.nCachedRemote == nCapacity ) {
			m_Producer.nCachedRemote = m_Consumer.nPosition.load( std::memory_order_acquire );
			if ( iWrite - m_Producer.nCachedRemote == nCapacity ) {
				return false;
			}
		}
		m_Storage.data()[( uint32_t )iWrite & ( nCapacity - 1 )] = rValue;
		m_Producer.nPosition.store( iWrite + 1, std::memory_order_release );
		return true;
	}

	bool pop( T& rValue ) noexcept
	{
		const uint32_t nCapacity = m_Storage.size();
		SIR_CONTAINER_REQUIRE( nCapacity != 0 && m_Consumer.nOffered == 0, false );
		const uint64_t iRead = m_Consumer.nPosition.load( std::memory_order_relaxed );
		if ( iRead == m_Consumer.nCachedRemote ) {
			m_Consumer.nCachedRemote = m_Producer.nPosition.load( std::memory_order_acquire );
			if ( iRead == m_Consumer.nCachedRemote ) {
				return false;
			}
		}
		rValue = m_Storage.data()[( uint32_t )iRead & ( nCapacity - 1 )];
		m_Consumer.nPosition.store( iRead + 1, std::memory_order_release );
		return true;
	}

	bool try_push_batch( SIRSpan<const T> rInput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Storage.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0 && m_Producer.nOffered == 0, false );
		if ( rInput.empty() ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( rInput.data() != nullptr, false );
		if ( rInput.size() == 1 ) {
			if ( !push( rInput[0] ) ) {
				return false;
			}
			nTransferred = 1;
			return true;
		}
		const uint64_t iWrite = m_Producer.nPosition.load( std::memory_order_relaxed );
		uint32_t nAvailable = nCapacity - ( uint32_t )( iWrite - m_Producer.nCachedRemote );
		if ( nAvailable < rInput.size() ) {
			m_Producer.nCachedRemote = m_Consumer.nPosition.load( std::memory_order_acquire );
			nAvailable = nCapacity - ( uint32_t )( iWrite - m_Producer.nCachedRemote );
		}
		nTransferred = ( uint32_t )std::min( size_t( nAvailable ), rInput.size() );
		if ( nTransferred == 0 ) {
			return false;
		}
		SIRConcurrentRingOps::write_batch(
			m_Storage.data(), nCapacity, ( uint32_t )iWrite & ( nCapacity - 1 ), SIRSpan<const T>( rInput.data(), nTransferred ) );
		m_Producer.nPosition.store( iWrite + nTransferred, std::memory_order_release );
		return true;
	}

	bool try_pop_batch( SIRSpan<T> rOutput, uint32_t& nTransferred ) noexcept
	{
		nTransferred = 0;
		const uint32_t nCapacity = m_Storage.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0 && m_Consumer.nOffered == 0, false );
		if ( rOutput.empty() ) {
			return true;
		}
		SIR_CONTAINER_TRY_REQUIRE( rOutput.data() != nullptr, false );
		if ( rOutput.size() == 1 ) {
			if ( !pop( rOutput[0] ) ) {
				return false;
			}
			nTransferred = 1;
			return true;
		}
		const uint64_t iRead = m_Consumer.nPosition.load( std::memory_order_relaxed );
		uint32_t nAvailable = ( uint32_t )( m_Consumer.nCachedRemote - iRead );
		if ( nAvailable < rOutput.size() ) {
			m_Consumer.nCachedRemote = m_Producer.nPosition.load( std::memory_order_acquire );
			nAvailable = ( uint32_t )( m_Consumer.nCachedRemote - iRead );
		}
		nTransferred = ( uint32_t )std::min( size_t( nAvailable ), rOutput.size() );
		if ( nTransferred == 0 ) {
			return false;
		}
		SIRConcurrentRingOps::read_batch( m_Storage.data(), nCapacity, ( uint32_t )iRead & ( nCapacity - 1 ), SIRSpan<T>( rOutput.data(), nTransferred ) );
		m_Consumer.nPosition.store( iRead + nTransferred, std::memory_order_release );
		return true;
	}

	// At most one outstanding borrow per role. Do not interleave scalar or
	// batch operations of that same role before committing the view.
	bool try_acquire_write( uint32_t nRequested, SIRSpan<T>& rOutput, uint32_t nReserve = 0 ) noexcept
	{
		rOutput = SIRSpan<T>();
		const uint32_t nCapacity = m_Storage.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0 && m_Producer.nOffered == 0 && nRequested != 0, false );
		const uint64_t iWrite = m_Producer.nPosition.load( std::memory_order_relaxed );
		uint32_t nFree = nCapacity - ( uint32_t )( iWrite - m_Producer.nCachedRemote );
		if ( nFree < nRequested || nFree - nRequested < nReserve ) {
			m_Producer.nCachedRemote = m_Consumer.nPosition.load( std::memory_order_acquire );
			nFree = nCapacity - ( uint32_t )( iWrite - m_Producer.nCachedRemote );
		}
		if ( nFree <= nReserve ) {
			return false;
		}
		const uint32_t iSlot = ( uint32_t )iWrite & ( nCapacity - 1 );
		m_Producer.nOffered = std::min( std::min( nRequested, nFree - nReserve ), nCapacity - iSlot );
		rOutput = SIRSpan<T>( m_Storage.data() + iSlot, m_Producer.nOffered );
		return true;
	}

	bool commit_write( uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Producer.nOffered != 0 && nCount <= m_Producer.nOffered, false );
		const uint64_t iWrite = m_Producer.nPosition.load( std::memory_order_relaxed );
		m_Producer.nOffered = 0;
		m_Producer.nPosition.store( iWrite + nCount, std::memory_order_release );
		return true;
	}

	bool try_acquire_read( uint32_t nRequested, SIRSpan<const T>& rOutput ) noexcept
	{
		rOutput = SIRSpan<const T>();
		const uint32_t nCapacity = m_Storage.size();
		SIR_CONTAINER_TRY_REQUIRE( nCapacity != 0 && m_Consumer.nOffered == 0 && nRequested != 0, false );
		const uint64_t iRead = m_Consumer.nPosition.load( std::memory_order_relaxed );
		uint32_t nReady = ( uint32_t )( m_Consumer.nCachedRemote - iRead );
		if ( nReady < nRequested ) {
			m_Consumer.nCachedRemote = m_Producer.nPosition.load( std::memory_order_acquire );
			nReady = ( uint32_t )( m_Consumer.nCachedRemote - iRead );
		}
		if ( nReady == 0 ) {
			return false;
		}
		const uint32_t iSlot = ( uint32_t )iRead & ( nCapacity - 1 );
		m_Consumer.nOffered = std::min( std::min( nRequested, nReady ), nCapacity - iSlot );
		rOutput = SIRSpan<const T>( m_Storage.data() + iSlot, m_Consumer.nOffered );
		return true;
	}

	bool commit_read( uint32_t nCount ) noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Consumer.nOffered != 0 && nCount <= m_Consumer.nOffered, false );
		const uint64_t iRead = m_Consumer.nPosition.load( std::memory_order_relaxed );
		m_Consumer.nOffered = 0;
		m_Consumer.nPosition.store( iRead + nCount, std::memory_order_release );
		return true;
	}

private:
	struct alignas( SIRConcurrentRingOps::CACHE_LINE ) Cursor
	{
		Cursor( void ) noexcept = default;
		Cursor( const Cursor& ) = delete;
		Cursor& operator=( const Cursor& ) = delete;
		Cursor( Cursor&& ) = delete;
		Cursor& operator=( Cursor&& ) = delete;
		~Cursor( void ) = default;

		std::atomic<uint64_t> nPosition{ 0 };
		uint64_t nCachedRemote = 0;
		uint32_t nOffered = 0;
	};

	SIRConcurrentStorage<T> m_Storage;
	Cursor m_Producer;
	Cursor m_Consumer;
};

#endif // __SIR_SPSCQUEUE_H__
