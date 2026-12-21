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

#ifndef __SIR_CONCURRENTHASHMAP_H__
#define __SIR_CONCURRENTHASHMAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRTypedHash.h>


#include <Core/Containers/Associative/Hashed/SIRFlatHashMap.h>
#include <Core/Platform/Shared/Threading/SIRSyncAdvanced.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Containers/Detail/SIRHashProbe.h>
#include <Core/Containers/Detail/SIRConcurrentStorage.h>
#include <Core/Containers/Detail/SIRConcurrentRingOps.h>
#include <Core/Containers/Detail/SIRConcurrentReadGuard.h>
#include <Core/Containers/Detail/SIRContainerValidation.h>

// Fixed per-shard budgets. Default shards use one tombstone-free table.
// Incremental shards retain preallocated migration storage. Readers copy
// values under a shared lock; no reference escapes the lock.
template <typename K,
	typename V,
	typename Hash = SIRTypedHash<K>,
	typename Equal = std::equal_to<K>,
	typename Lock = SIRReadMostlyMutex,
	bool Incremental = false>
class SIRConcurrentHashMap
{
	static_assert( std::is_trivially_copyable<K>::value && std::is_trivially_copyable<V>::value, "Initial bounded map requires trivial payloads" );
	static_assert( std::is_nothrow_copy_constructible<K>::value && std::is_nothrow_copy_constructible<V>::value && std::is_nothrow_copy_assignable<V>::value,
		"Map copies must not throw" );
	static_assert( std::is_nothrow_default_constructible<Hash>::value && std::is_nothrow_default_constructible<Equal>::value,
		"Stateless nonthrowing policies required" );
	static_assert( std::is_empty<Hash>::value && std::is_empty<Equal>::value, "Shard routing requires stateless policies" );

public:
	explicit SIRConcurrentHashMap( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept
		: m_Shards( pAllocator )
	{
	}

	SIRConcurrentHashMap( const SIRConcurrentHashMap& ) = delete;
	SIRConcurrentHashMap& operator=( const SIRConcurrentHashMap& ) = delete;
	SIRConcurrentHashMap( SIRConcurrentHashMap&& ) = delete;
	SIRConcurrentHashMap& operator=( SIRConcurrentHashMap&& ) = delete;
	~SIRConcurrentHashMap( void ) = default;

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
			if constexpr ( Incremental ) {
				if ( eResult ) {
					eResult = rShard.Spare.reserve( nReserve );
				}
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
		const size_t nHash = mixed_hash( rKey );
		Shard& rShard = m_Shards[shard_index_mixed( nHash )];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		return insert_locked( rShard, rKey, rValue, nHash );
	}

	bool contains( const K& rKey ) const noexcept
	{
		if ( m_Shards.size() == 0 ) {
			return false;
		}
		const size_t nHash = mixed_hash( rKey );
		const Shard& rShard = m_Shards[shard_index_mixed( nHash )];
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		return find_locked( rShard, rKey, nHash ) != nullptr;
	}

	uint32_t count( const K& rKey ) const noexcept
	{
		return contains( rKey ) ? 1u : 0u;
	}

	V get_or( const K& rKey, const V& rFallback ) const noexcept
	{
		V value( rFallback );
		return try_find( rKey, value ) ? value : rFallback;
	}

	bool try_find( const K& rKey, V& rOutput ) const noexcept
	{
		SIR_CONTAINER_TRY_REQUIRE( m_Shards.size() != 0, false );
		const size_t nHash = mixed_hash( rKey );
		const Shard& rShard = m_Shards[shard_index_mixed( nHash )];
		SIRConcurrentReadGuard<Lock> lock( rShard.Mutex );
		const V *pValue = find_locked( rShard, rKey, nHash );
		if ( pValue == nullptr ) {
			return false;
		}
		rOutput = *pValue;
		return true;
	}

	bool erase( const K& rKey ) noexcept
	{
		SIR_CONTAINER_REQUIRE( m_Shards.size() != 0, false );
		const size_t nHash = mixed_hash( rKey );
		Shard& rShard = m_Shards[shard_index_mixed( nHash )];
		SIRScopedLock<Lock> lock( rShard.Mutex );
		return erase_locked( rShard, rKey, nHash );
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
		SIR_CONTAINER_TRY_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_TRY_REQUIRE( rKeys.empty() || ( rKeys.data() != nullptr && output.rValues.data() != nullptr && output.rFound.data() != nullptr ), false );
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
			const V *pValue = find_locked( rShard, rKeys[i], mixed_hash( rKeys[i] ) );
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
		SIR_CONTAINER_TRY_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_TRY_REQUIRE( shard_index( rKey ) == iShard, false );
		return insert_locked( m_Shards[iShard], rKey, rValue, mixed_hash( rKey ) );
	}

	bool erase_owned_shard( uint32_t iShard, const K& rKey ) noexcept
	{
		SIR_CONTAINER_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_REQUIRE_EXPENSIVE( shard_index( rKey ) == iShard, false );
		return erase_locked( m_Shards[iShard], rKey, mixed_hash( rKey ) );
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
		SIR_CONTAINER_TRY_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_TRY_REQUIRE(
			input.rKeys.empty() || ( input.rKeys.data() != nullptr && input.rValues.data() != nullptr && input.rResults.data() != nullptr ), false );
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
			input.rResults[i] = insert_locked( rShard, input.rKeys[i], input.rValues[i], mixed_hash( input.rKeys[i] ) );
		}
		return true;
	}

	bool try_erase_batch_in_shard( uint32_t iShard, SIRSpan<const K> rKeys, SIRSpan<uint8_t> rErased ) noexcept
	{
		if ( rErased.size() < rKeys.size() ) {
			return false;
		}
		SIR_CONTAINER_TRY_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_TRY_REQUIRE( rKeys.empty() || ( rKeys.data() != nullptr && rErased.data() != nullptr ), false );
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
			rErased[i] = erase_locked( rShard, rKeys[i], mixed_hash( rKeys[i] ) );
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
		SIR_CONTAINER_TRY_REQUIRE( iShard < m_Shards.size(), false );
		SIR_CONTAINER_TRY_REQUIRE( input.rEraseKeys.empty() || ( input.rEraseKeys.data() != nullptr && input.rErased.data() != nullptr ), false );
		SIR_CONTAINER_TRY_REQUIRE( input.insert.rKeys.empty() || ( input.insert.rKeys.data() != nullptr && input.insert.rValues.data() != nullptr &&
																 input.insert.rResults.data() != nullptr ),
			false );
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
			input.rErased[i] = erase_locked( rShard, input.rEraseKeys[i], mixed_hash( input.rEraseKeys[i] ) );
		}
		for ( size_t i = 0; i < input.insert.rKeys.size(); ++i ) {
			input.insert.rResults[i] = insert_locked( rShard, input.insert.rKeys[i], input.insert.rValues[i], mixed_hash( input.insert.rKeys[i] ) );
		}
		return true;
	}

private:
	using Map = SIRFlatHashMap<K,
		V,
		Hash,
		Equal,
		false,
		true,
		0,
		SIRHashMixPolicy::FullAvalanche,
		Incremental ? SIRHashProbePolicy::Adaptive : SIRHashProbePolicy::Linear>;

	struct NoSpare
	{
		explicit NoSpare( const SIRContainerAllocator * ) noexcept
		{
		}
	};

	struct alignas( SIRConcurrentRingOps::CACHE_LINE ) Shard
	{
		explicit Shard( const SIRContainerAllocator *pAllocator ) noexcept
			: Primary( pAllocator ),
			  Spare( pAllocator )
		{
		}
		Shard( const Shard& ) = delete;
		Shard& operator=( const Shard& ) = delete;
		Shard( Shard&& ) = delete;
		Shard& operator=( Shard&& ) = delete;
		~Shard( void ) = default;

		Map& active( void ) noexcept
		{
			if constexpr ( Incremental ) {
				return bSpareActive ? Spare : Primary;
			}
			return Primary;
		}

		const Map& active( void ) const noexcept
		{
			if constexpr ( Incremental ) {
				return bSpareActive ? Spare : Primary;
			}
			return Primary;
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
		std::conditional_t<Incremental, Map, NoSpare> Spare;
		uint32_t nQuota = 0;
		bool bSpareActive = false;
		bool bMigrating = false;
		bool bCleaning = false;
		uint32_t iMaintenance = 0;
		uint64_t nRebuilds = 0;
	};

	size_t mixed_hash( const K& rKey ) const noexcept
	{
		return SIRHashMix::mixKey<SIRHashMixPolicy::FullAvalanche, K>( m_Hash, rKey );
	}

	uint32_t shard_index_mixed( size_t nHash ) const noexcept
	{
		return ( uint32_t )( nHash ^ ( nHash >> ( sizeof( size_t ) * 4 ) ) ) & ( m_Shards.size() - 1 );
	}

	uint32_t shard_index( const K& rKey ) const noexcept
	{
		return shard_index_mixed( mixed_hash( rKey ) );
	}

	static constexpr uint32_t MAINTENANCE_BUDGET = 64;

	static const V *find_locked( const Shard& rShard, const K& rKey, size_t nHash ) noexcept
	{
		const V *pValue = rShard.active().find_mixed( rKey, nHash );
		if constexpr ( Incremental ) {
			if ( pValue == nullptr && rShard.bMigrating ) {
				pValue = rShard.inactive().find_mixed( rKey, nHash );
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

	static bool erase_locked( Shard& rShard, const K& rKey, size_t nHash ) noexcept
	{
		if constexpr ( Incremental ) {
			( void )advance_maintenance( rShard );
			if ( rShard.bMigrating && rShard.inactive().erase_mixed( rKey, nHash ) ) {
				return true;
			}
			return rShard.active().erase_mixed( rKey, nHash );
		} else {
			return rShard.Primary.erase_backshift_mixed( rKey, nHash );
		}
	}

	static bool insert_incremental( Shard& rShard, const K& rKey, const V& rValue, size_t nHash ) noexcept
	{
		const bool eMaintenance = advance_maintenance( rShard );
		if ( !eMaintenance ) {
			return eMaintenance;
		}
		const uint32_t nLive = rShard.active().size() + ( rShard.bMigrating ? rShard.inactive().size() : 0 );
		if ( nLive >= rShard.nQuota ) {
			return false;
		}
		if ( rShard.bMigrating && rShard.active().find_mixed( rKey, nHash ) != nullptr ) {
			return false;
		}
		bool bInserted = false;
		Map& rDestination = rShard.bMigrating ? rShard.inactive() : rShard.active();
		const bool eResult = rDestination.try_insert_reserved_mixed( rKey, rValue, nHash, &bInserted );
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
		return rShard.inactive().try_insert_reserved_mixed( rKey, rValue, nHash, &bInserted );
	}

	static bool insert_locked( Shard& rShard, const K& rKey, const V& rValue, size_t nHash ) noexcept
	{
		if constexpr ( Incremental ) {
			return insert_incremental( rShard, rKey, rValue, nHash );
		} else {
			if ( rShard.Primary.size() == rShard.nQuota ) {
				return false;
			}
			bool bInserted = false;
			return rShard.Primary.try_insert_reserved_mixed( rKey, rValue, nHash, &bInserted ) && bInserted;
		}
	}

	SIRConcurrentStorage<Shard> m_Shards;
	Hash m_Hash{};
};

#endif // __SIR_CONCURRENTHASHMAP_H__
