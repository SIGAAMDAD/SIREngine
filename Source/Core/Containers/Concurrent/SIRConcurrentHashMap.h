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

#ifndef __SIR_CONCURRENT_HASH_MAP_H__
#define __SIR_CONCURRENT_HASH_MAP_H__

#include <Core/SIRPCH.h>
#include <Core/Hashing/SIRTypedHash.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <Core/Platform/Shared/Threading/SIRSyncAdvanced.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Containers/Detail/SIRConcurrentLockOps.h>

// Fixed per-shard budgets. Each shard owns two preallocated hash tables;
// the second is used only to rebuild tombstones without allocating. Readers
// copy values under a shared lock; no reference escapes the lock.
template <
	typename K,
	typename V,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	typename Lock = SIRReadMostlyMutex,
	bool Incremental = false>
class SIRConcurrentHashMap
{
	static_assert( std::is_trivially_copyable<K>::value && std::is_trivially_copyable<V>::value, "Initial bounded map requires trivial payloads" );
	static_assert(
		std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value && std::is_nothrow_copy_assignable<V>::value,
		"Map copies must not throw"
	);
	static_assert(
		std::is_nothrow_default_constructible<Hash>::value && std::is_nothrow_default_constructible<Equal>::value,
		"Stateless nonthrowing policies required"
	);
	static_assert( std::is_empty<Hash>::value && std::is_empty<Equal>::value, "Shard routing requires stateless policies" );

public:
	explicit SIRConcurrentHashMap( const SIRContainerAllocator *pAllocator ) noexcept
		: m_Shards( pAllocator )
	{
	}

	SIRConcurrentHashMap( const SIRConcurrentHashMap& ) = delete;
	SIRConcurrentHashMap& operator=( const SIRConcurrentHashMap& ) = delete;

	bool initialize( uint32_t nMaxEntries, uint32_t nShards ) noexcept
	{
		if ( nShards == 0 || nShards > nMaxEntries || ( nShards & ( nShards - 1 ) ) != 0 ) {
			return false;
		}
		const SIRContainerAllocator *pAllocator = m_Shards.get_allocator();
		bool eResult = m_Shards.initialize( nShards, pAllocator );
		if ( !eResult ) {
			return eResult;
		}
		for ( uint32_t i = 0; i < nShards; ++i ) {
			Shard& rShard = m_Shards[i];
			rShard.nQuota = nMaxEntries / nShards + ( i < nMaxEntries % nShards );
			uint32_t nReserve = rShard.nQuota;
			if constexpr ( Incremental ) {
				// Small tables require spare room during two maintenance steps.
				if ( nReserve < 64 ) {
					nReserve *= 2;
				}
			}
			eResult = rShard.Primary.reserve( nReserve );
			if ( eResult ) {
				eResult = rShard.Spare.reserve( nReserve );
			}
			if ( !eResult ) {
				m_Shards.clear();
				return eResult;
			}
		}
		return true;
	}

	bool insert( const K& rKey, const V& rValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Shards.size() != 0, false );
		Shard& rShard = m_Shards[shard_index( rKey )];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		return insert_locked( rShard, rKey, rValue );
	}

	bool try_find( const K& rKey, V& rOutput ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Shards.size() != 0, false );
		const Shard& rShard = m_Shards[shard_index( rKey )];
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		const V *pValue = find_locked( rShard, rKey );
		if ( pValue == nullptr ) {
			return false;
		}
		rOutput = *pValue;
		return true;
	}

	bool erase( const K& rKey ) noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Shards.size() != 0, false );
		Shard& rShard = m_Shards[shard_index( rKey )];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		return erase_locked( rShard, rKey );
	}

	// Batch contract: every key belongs to iShard, results preserve input
	// order, and absent entries leave their value slot unchanged.
	uint32_t shard_index_for( const K& rKey ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Shards.size() != 0, uint32_t( 0 ) );
		return shard_index( rKey );
	}

	uint64_t shard_rebuild_count( uint32_t iShard ) const noexcept
	{
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), uint64_t( 0 ) );
		const Shard& rShard = m_Shards[iShard];
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		return rShard.nRebuilds;
	}

	struct BatchOutput
	{
		SIRSpan<V> rValues{};
		SIRSpan<uint8_t> rFound{};
	};

	bool try_find_batch_in_shard( uint32_t iShard, SIRSpan<const K> rKeys, BatchOutput output ) const noexcept
	{
		if ( output.rValues.size() < rKeys.size() || output.rFound.size() < rKeys.size() ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE( rKeys.empty() || ( rKeys.data() != nullptr && output.rValues.data() != nullptr && output.rFound.data() != nullptr ), false );
#if SIR_CONTAINER_VALIDATE
		for ( size_t i = 0; i < rKeys.size(); ++i ) {
			if ( shard_index( rKeys[i] ) != iShard ) {
				return false;
			}
		}
#endif
		const Shard& rShard = m_Shards[iShard];
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		SIRSpan<V> rValues = output.rValues;
		SIRSpan<uint8_t> rFound = output.rFound;
		for ( size_t i = 0; i < rKeys.size(); ++i ) {
			const V *pValue = find_locked( rShard, rKeys[i] );
			rFound[i] = pValue != nullptr;
			if ( pValue != nullptr ) {
				rValues[i] = *pValue;
			}
		}
		return true;
	}

	// Externally quiescent exclusive ownership of this shard is mandatory.
	// No other operations on the shard may overlap this phase.
	bool try_insert_owned_shard( uint32_t iShard, const K& rKey, const V& rValue ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE_EXPENSIVE( shard_index( rKey ) == iShard, false );
		return insert_locked( m_Shards[iShard], rKey, rValue );
	}

	bool erase_owned_shard( uint32_t iShard, const K& rKey ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE_EXPENSIVE( shard_index( rKey ) == iShard, false );
		return erase_locked( m_Shards[iShard], rKey );
	}

	struct MutationInput
	{
		SIRSpan<const K> rKeys{};
		SIRSpan<const V> rValues{};
		SIRSpan<bool> rResults{};
	};

	bool try_insert_batch_in_shard( uint32_t iShard, MutationInput input ) noexcept
	{
		if ( input.rKeys.size() != input.rValues.size() || input.rResults.size() < input.rKeys.size() ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE(
			input.rKeys.empty() || ( input.rKeys.data() != nullptr && input.rValues.data() != nullptr && input.rResults.data() != nullptr ), false
		);
#if SIR_CONTAINER_VALIDATE
		for ( const K& rKey : input.rKeys ) {
			if ( shard_index( rKey ) != iShard ) {
				return false;
			}
		}
#endif
		Shard& rShard = m_Shards[iShard];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		for ( size_t i = 0; i < input.rKeys.size(); ++i ) {
			input.rResults[i] = insert_locked( rShard, input.rKeys[i], input.rValues[i] );
		}
		return true;
	}

	bool try_erase_batch_in_shard( uint32_t iShard, SIRSpan<const K> rKeys, SIRSpan<uint8_t> rErased ) noexcept
	{
		if ( rErased.size() < rKeys.size() ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE( rKeys.empty() || ( rKeys.data() != nullptr && rErased.data() != nullptr ), false );
#if SIR_CONTAINER_VALIDATE
		for ( const K& rKey : rKeys ) {
			if ( shard_index( rKey ) != iShard ) {
				return false;
			}
		}
#endif
		Shard& rShard = m_Shards[iShard];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		for ( size_t i = 0; i < rKeys.size(); ++i ) {
			rErased[i] = erase_locked( rShard, rKeys[i] );
		}
		return true;
	}

	struct ReplaceBatchInput
	{
		SIRSpan<const K> rEraseKeys{};
		SIRSpan<uint8_t> rErased{};
		MutationInput insert;
	};

	bool try_erase_insert_batch_in_shard( uint32_t iShard, ReplaceBatchInput input ) noexcept
	{
		if ( input.rErased.size() < input.rEraseKeys.size() || input.insert.rKeys.size() != input.insert.rValues.size() ||
			 input.insert.rResults.size() < input.insert.rKeys.size() ) {
			return false;
		}
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE( input.rEraseKeys.empty() || ( input.rEraseKeys.data() != nullptr && input.rErased.data() != nullptr ), false );
		SIR_CONTAINER_REQUIRE(
			input.insert.rKeys.empty() ||
				( input.insert.rKeys.data() != nullptr && input.insert.rValues.data() != nullptr && input.insert.rResults.data() != nullptr ),
			false
		);
#if SIR_CONTAINER_VALIDATE
		for ( const K& rKey : input.rEraseKeys ) {
			if ( shard_index( rKey ) != iShard ) {
				return false;
			}
		}
		for ( const K& rKey : input.insert.rKeys ) {
			if ( shard_index( rKey ) != iShard ) {
				return false;
			}
		}
#endif
		Shard& rShard = m_Shards[iShard];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		for ( size_t i = 0; i < input.rEraseKeys.size(); ++i ) {
			input.rErased[i] = erase_locked( rShard, input.rEraseKeys[i] );
		}
		for ( size_t i = 0; i < input.insert.rKeys.size(); ++i ) {
			input.insert.rResults[i] = insert_locked( rShard, input.insert.rKeys[i], input.insert.rValues[i] );
		}
		return true;
	}

private:
	using Map = SIRFlatHashMap<K, V, Hash, Equal>;

	struct alignas( SIRConcurrentRingOps::CACHE_LINE ) Shard
	{
		explicit Shard( const SIRContainerAllocator *pAllocator ) noexcept
			: Primary( pAllocator ),
			  Spare( pAllocator )
		{
		}

		Map& active( void ) noexcept
		{
			return bSpareActive ? Spare : Primary;
		}

		const Map& active( void ) const noexcept
		{
			return bSpareActive ? Spare : Primary;
		}

		Map& inactive( void ) noexcept
		{
			return bSpareActive ? Primary : Spare;
		}

		const Map& inactive( void ) const noexcept
		{
			return bSpareActive ? Primary : Spare;
		}

		mutable Lock Mutex;
		Map Primary;
		Map Spare;
		uint32_t nQuota = 0;
		bool bSpareActive = false;
		bool bMigrating = false;
		bool bCleaning = false;
		uint32_t iMaintenance = 0;
		uint64_t nRebuilds = 0;
	};

	uint32_t shard_index( const K& rKey ) const noexcept
	{
		// Independently mixed shard hash; avoid correlating bucket and shard low bits.
		const size_t nHash = SIRHashMix::mixKey<SIRHashMixPolicy::FullAvalanche, K>( m_Hash, rKey );
		return ( uint32_t )( nHash ^ ( nHash >> ( sizeof( size_t ) * 4 ) ) ) & ( m_Shards.size() - 1 );
	}

	static constexpr uint32_t MAINTENANCE_BUDGET = 64;

	static const V *find_locked( const Shard& rShard, const K& rKey ) noexcept
	{
		const V *pValue = rShard.active().find( rKey );
		if constexpr ( Incremental ) {
			if ( pValue == nullptr && rShard.bMigrating ) {
				pValue = rShard.inactive().find( rKey );
			}
		}
		return pValue;
	}

	static bool advance_maintenance( Shard& rShard ) noexcept
	{
		if ( rShard.bMigrating ) {
			const bool eResult = rShard.active().template try_migrate_to<true>( rShard.inactive(), rShard.iMaintenance, MAINTENANCE_BUDGET );
			if ( !eResult ) {
				return eResult;
			}
			if ( rShard.iMaintenance == rShard.active().capacity() ) {
				rShard.bSpareActive = !rShard.bSpareActive;
				rShard.bMigrating = false;
				rShard.bCleaning = true;
				rShard.iMaintenance = 0;
			}
		} else if ( rShard.bCleaning ) {
			const bool eResult = rShard.inactive().try_reset_empty_range( rShard.iMaintenance, MAINTENANCE_BUDGET );
			if ( !eResult ) {
				return eResult;
			}
			if ( rShard.iMaintenance == rShard.inactive().capacity() ) {
				rShard.bCleaning = false;
				rShard.iMaintenance = 0;
			}
		}
		return true;
	}

	static bool erase_locked( Shard& rShard, const K& rKey ) noexcept
	{
		if constexpr ( Incremental ) {
			( void )advance_maintenance( rShard );
			if ( rShard.bMigrating && rShard.inactive().erase( rKey ) ) {
				return true;
			}
		}
		return rShard.active().erase( rKey );
	}

	static bool insert_incremental( Shard& rShard, const K& rKey, const V& rValue ) noexcept
	{
		const bool eMaintenance = advance_maintenance( rShard );
		if ( !eMaintenance ) {
			return eMaintenance;
		}
		const uint32_t nLive = rShard.active().size() + ( rShard.bMigrating ? rShard.inactive().size() : 0 );
		if ( nLive >= rShard.nQuota ) {
			return false;
		}
		if ( rShard.bMigrating && rShard.active().find( rKey ) != nullptr ) {
			return false;
		}
		bool bInserted = false;
		Map& rDestination = rShard.bMigrating ? rShard.inactive() : rShard.active();
		const bool eResult = rDestination.try_insert_reserved( rKey, rValue, &bInserted );
		if ( eResult ) {
			return bInserted ? eResult : false;
		}
		if ( rDestination.size() == UINT32_MAX || rShard.bMigrating || rShard.bCleaning ) {
			return eResult;
		}
		// Each mutation advances 64 slots, so migration and cleanup take
		// at most 2*ceil(capacity/64) mutations. The ordinary 7/8 live
		// limit leaves room for their tombstones below the 15/16 used limit.
		rShard.bMigrating = true;
		++rShard.nRebuilds;
		rShard.iMaintenance = 0;
		return rShard.inactive().try_insert_reserved( rKey, rValue, &bInserted );
	}

	static bool insert_locked( Shard& rShard, const K& rKey, const V& rValue ) noexcept
	{
		if constexpr ( Incremental ) {
			return insert_incremental( rShard, rKey, rValue );
		}
		Map& rActive = rShard.active();
		if ( rActive.size() == rShard.nQuota ) {
			return false;
		}
		bool bInserted = false;
		const bool eResult = rActive.try_insert_reserved( rKey, rValue, &bInserted );
		if ( !eResult && rActive.size() != UINT32_MAX ) {
			return rebuild_and_insert( rShard, rKey, rValue );
		}
		if ( eResult && !bInserted ) {
			return false;
		}
		return eResult;
	}

	static bool rebuild_and_insert( Shard& rShard, const K& rKey, const V& rValue ) noexcept
	{
		Map& rActive = rShard.active();
		Map& rSpare = rShard.inactive();
		for ( const typename Map::value_type& rEntry : rActive ) {
			const bool eResult = rSpare.try_insert_reserved( rEntry.first, rEntry.second );
			if ( !eResult ) {
				rSpare.clear();
				return eResult;
			}
		}
		bool bInserted = false;
		const bool eResult = rSpare.try_insert_reserved( rKey, rValue, &bInserted );
		if ( !eResult || !bInserted ) {
			rSpare.clear();
			return eResult ? false : eResult;
		}
		rActive.clear();
		rShard.bSpareActive = !rShard.bSpareActive;
		++rShard.nRebuilds;
		return true;
	}

	SIRConcurrentStorage<Shard> m_Shards;
	Hash m_Hash{};
};

#endif // __SIR_CONCURRENT_HASH_MAP_H__
