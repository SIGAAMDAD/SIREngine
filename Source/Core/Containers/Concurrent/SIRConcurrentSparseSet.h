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

#ifndef __SIR_CONCURRENTSPARSESET_H__
#define __SIR_CONCURRENTSPARSESET_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Sequences/SIRVector.h>
#include <Core/Platform/Shared/Threading/SIRSyncAdvanced.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRConcurrentReadGuard.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// Dense storage per shard and bounded direct key-to-dense mapping. A shard
// owns both index planes, so swap erasure cannot race a lookup. No unlocked
// reference or global contiguous view is exposed.
template <typename T, uint32_t ShardCount = 16, typename Lock = SIRReadMostlyMutex>
class SIRConcurrentSparseSet
{
	static_assert( ShardCount > 0 && ( ShardCount & ( ShardCount - 1 ) ) == 0, "Shard count must be a power of two" );
	static_assert( std::is_trivially_copyable<T>::value && std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_copy_assignable<T>::value,
		"Initial sparse-set payload must be trivial and nonthrowing" );

public:
	explicit SIRConcurrentSparseSet( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Shards( pAllocator )
	{
	}

	SIRConcurrentSparseSet( const SIRConcurrentSparseSet& ) = delete;
	SIRConcurrentSparseSet& operator=( const SIRConcurrentSparseSet& ) = delete;
	SIRConcurrentSparseSet( SIRConcurrentSparseSet&& ) = delete;
	SIRConcurrentSparseSet& operator=( SIRConcurrentSparseSet&& ) = delete;
	~SIRConcurrentSparseSet( void ) = default;

	bool initialize( uint32_t nKeys, uint32_t nMaxEntries ) noexcept
	{
		if ( nMaxEntries == 0 || nMaxEntries > nKeys ) {
			return false;
		}
		const uint32_t nLimit = std::min( ShardCount, nMaxEntries );
		uint32_t nShards = 1;
		uint32_t nShift = 0;
		while ( nShards <= nLimit / 2 ) {
			nShards *= 2;
			++nShift;
		}
		const SIRContainerAllocator *pAllocator = m_Shards.get_allocator();
		bool eResult = m_Shards.initialize( nShards, pAllocator );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nShards; ++i ) {
			Shard& rShard = m_Shards[i];
			const uint32_t nLocalKeys = nKeys / nShards + ( i < nKeys % nShards );
			rShard.nQuota = nMaxEntries / nShards + ( i < nMaxEntries % nShards );
			eResult = rShard.Sparse.reserve( nLocalKeys );
			if ( eResult ) {
				eResult = rShard.Sparse.resize( nLocalKeys );
			}
			if ( eResult ) {
				eResult = rShard.Dense.reserve( rShard.nQuota );
			}
			if ( !eResult ) {
				m_Shards.clear();
				return eResult;
			}
		}
		m_nKeys = nKeys;
		m_nShardMask = nShards - 1;
		m_nShardShift = nShift;
		return true;
	}

	bool insert( uint32_t iKey, const T& rValue ) noexcept
	{
		if ( iKey >= m_nKeys ) {
			return false;
		}
		Shard& rShard = m_Shards[iKey & m_nShardMask];
		const uint32_t iLocal = iKey >> m_nShardShift;
		SIRScopedLock<Lock> lock( rShard.Mutex );
		if ( rShard.Sparse[iLocal] != 0 ) {
			return false;
		}
		if ( rShard.Dense.size() == rShard.nQuota ) {
			return false;
		}
		rShard.Dense.emplace_back_reserved( Entry{ iLocal, rValue } );
		rShard.Sparse[iLocal] = rShard.Dense.size();
		return true;
	}

	bool contains( uint32_t iKey ) const noexcept
	{
		if ( iKey >= m_nKeys ) {
			return false;
		}
		const Shard& rShard = m_Shards[iKey & m_nShardMask];
		const uint32_t iLocal = iKey >> m_nShardShift;
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		return rShard.Sparse[iLocal] != 0;
	}

	uint32_t count( uint32_t iKey ) const noexcept
	{
		return contains( iKey ) ? 1u : 0u;
	}

	T get_or( uint32_t iKey, const T& rFallback ) const noexcept
	{
		T value( rFallback );
		return try_find( iKey, value ) ? value : rFallback;
	}

	bool try_find( uint32_t iKey, T& rValue ) const noexcept
	{
		if ( iKey >= m_nKeys ) {
			return false;
		}
		const Shard& rShard = m_Shards[iKey & m_nShardMask];
		const uint32_t iLocal = iKey >> m_nShardShift;
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		const uint32_t iStored = rShard.Sparse[iLocal];
		if ( iStored == 0 ) {
			return false;
		}
		rValue = rShard.Dense[iStored - 1].value;
		return true;
	}

	bool erase( uint32_t iKey ) noexcept
	{
		if ( iKey >= m_nKeys ) {
			return false;
		}
		Shard& rShard = m_Shards[iKey & m_nShardMask];
		const uint32_t iLocal = iKey >> m_nShardShift;
		SIRScopedLock<Lock> lock( rShard.Mutex );
		const uint32_t iStored = rShard.Sparse[iLocal];
		if ( iStored == 0 ) {
			return false;
		}
		const uint32_t iLast = rShard.Dense.size() - 1;
		if ( iStored - 1 != iLast ) {
			rShard.Sparse[rShard.Dense[iLast].iKey] = iStored;
		}
		( void )rShard.Dense.try_erase_swap( iStored - 1 );
		rShard.Sparse[iLocal] = 0;
		return true;
	}

	// Batch contract: every key belongs to iShard, results preserve input
	// order, and absent entries leave their value slot unchanged.
	uint32_t shard_index_for( const uint32_t& rKey ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Shards.size() != 0, uint32_t( 0 ) );
		return rKey & m_nShardMask;
	}

	struct BatchOutput
	{
		SIRSpan<T> rValues{};
		SIRSpan<uint8_t> rFound{};
	};

	bool try_find_batch_in_shard( uint32_t iShard, SIRSpan<const uint32_t> rKeys, BatchOutput output ) const noexcept
	{
		if ( output.rValues.size() < rKeys.size() || output.rFound.size() < rKeys.size() ) {
			return false;
		}
		SIR_CONTAINER_TRY_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_TRY_REQUIRE( rKeys.empty() || ( rKeys.data() != nullptr && output.rValues.data() != nullptr && output.rFound.data() != nullptr ), false );
#if SIR_CONTAINER_VALIDATE
		for ( size_t i = 0; i < rKeys.size(); ++i ) {
			if ( rKeys[i] >= m_nKeys || ( rKeys[i] & m_nShardMask ) != iShard ) {
				return false;
			}
		}
#endif
		const Shard& rShard = m_Shards[iShard];
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		SIRSpan<T> rValues = output.rValues;
		SIRSpan<uint8_t> rFound = output.rFound;
		for ( size_t i = 0; i < rKeys.size(); ++i ) {
			const uint32_t iStored = rShard.Sparse[rKeys[i] >> m_nShardShift];
			rFound[i] = iStored != 0;
			if ( iStored != 0 ) {
				rValues[i] = rShard.Dense[iStored - 1].value;
			}
		}
		return true;
	}

private:
	struct Entry
	{
		uint32_t iKey;
		T value;
	};

	struct alignas( SIRConcurrentRingOps::CACHE_LINE ) Shard
	{
		explicit Shard( const SIRContainerAllocator *pAllocator ) noexcept
			: Sparse( pAllocator ),
			  Dense( pAllocator )
		{
		}
		Shard( const Shard& ) = delete;
		Shard& operator=( const Shard& ) = delete;
		Shard( Shard&& ) = delete;
		Shard& operator=( Shard&& ) = delete;
		~Shard( void ) = default;

		mutable Lock Mutex;
		SIRVector<uint32_t> Sparse;
		SIRVector<Entry> Dense;
		uint32_t nQuota = 0;
	};

	SIRConcurrentStorage<Shard> m_Shards;
	uint32_t m_nKeys = 0;
	uint32_t m_nShardMask = 0;
	uint32_t m_nShardShift = 0;
};

#endif // __SIR_CONCURRENTSPARSESET_H__
