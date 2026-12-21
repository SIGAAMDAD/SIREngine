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

#ifndef __SIR_PERFECT_HASH_H__
#define __SIR_PERFECT_HASH_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRHashOps.h>
#include <Core/Base/SIRStringView.h>
#include <Core/Containers/Sequences/SIRArray.h>

// A seeded policy must be deterministic, constexpr, noexcept, and hash equal
// keys identically for every seed. Hash the original key for each seed.
template <typename Key>
struct SIRPerfectHashPolicy
{
	static_assert( std::is_integral<Key>::value || std::is_enum<Key>::value, "Supply a constexpr seeded hash/equality policy" );
	static_assert( sizeof( Key ) <= sizeof( uint64_t ), "Integer key exceeds 64 bits" );

	static constexpr uint64_t hash( const Key& rKey, uint64_t nSeed ) noexcept
	{
		return SIRHashOps::singleMultiply( static_cast<uint64_t>( rKey ) ^ nSeed );
	}

	static constexpr bool equal( const Key& rLeft, const Key& rRight ) noexcept
	{
		return rLeft == rRight;
	}
};

template <>
struct SIRPerfectHashPolicy<SIRStringView>
{
	static constexpr uint64_t hash( const SIRStringView& rKey, uint64_t nSeed ) noexcept
	{
		return SIRHashOps::singleMultiply( SIRHashOps::fnv64( rKey.getData(), rKey.getSize(), SIRHashOps::FNV64_SEED ^ nSeed ) );
	}

	static constexpr bool equal( const SIRStringView& rLeft, const SIRStringView& rRight ) noexcept
	{
		if ( rLeft.getSize() != rRight.getSize() ) {
			return false;
		}
		for ( uint32_t i = 0; i < rLeft.getSize(); ++i ) {
			if ( rLeft.at( i ) != rRight.at( i ) ) {
				return false;
			}
		}
		return true;
	}
};

enum class SIRPerfectHashStrategy : uint8_t
{
	Empty,
	Singleton,
	Direct,
	Seeded,
	Displaced
};

enum class SIRPerfectHashStatus : uint8_t
{
	Success,
	DuplicateKey,
	SearchExhausted
};

// Compile-time scratch is never referenced by runtime lookup. Only Storage's
// selected planes are emitted. N is deliberately bounded to keep slot counts,
// bucket tags and arithmetic representable on 32-bit targets as well.
template <typename Key, size_t N, typename Policy = SIRPerfectHashPolicy<Key>, bool COMPACT = false>
class SIRPerfectHash final
{
public:
	static_assert( N <= ( UINT32_C( 1 ) << 29 ), "Perfect hash entry count exceeds representable capacity" );
	static_assert( noexcept( Policy::hash( std::declval<const Key&>(), uint64_t{} ) ), "Hash policy must be noexcept" );
	static_assert( noexcept( Policy::equal( std::declval<const Key&>(), std::declval<const Key&>() ) ), "Equality policy must be noexcept" );
	using index_type = std::conditional_t<( N <= UINT8_MAX ), uint8_t, std::conditional_t<( N <= std::numeric_limits<uint16_t>::max() ), uint16_t, uint32_t>>;
	static constexpr index_type INVALID = std::numeric_limits<index_type>::max();
	static constexpr uint32_t SINGLETON_TAG = UINT32_C( 0x80000000 );
	static constexpr uint32_t EMPTY_BUCKET = UINT32_MAX;

	static constexpr uint32_t power_of_two( uint32_t nValue ) noexcept
	{
		uint32_t nResult = 1;
		while ( nResult < nValue ) {
			nResult <<= 1;
		}
		return nResult;
	}

	static constexpr uint32_t SLOTS = COMPACT ? ( N == 0 ? 1 : static_cast<uint32_t>( N ) ) : power_of_two( static_cast<uint32_t>( N * 2 ) );
	static constexpr uint32_t BUCKETS = power_of_two( static_cast<uint32_t>( ( N + 1 ) / 2 ) );
	static constexpr uint32_t SEED_ATTEMPTS = N <= 32 ? 32 : 4;
	static constexpr uint32_t BUCKET_ATTEMPTS = 16;
	static constexpr uint32_t DISPLACEMENT_ATTEMPTS = 1024;

	struct Layout
	{
		const index_type *pIndices;
		const uint32_t *pDisplacements;
		uint64_t nSeed;
		uint64_t nBase;
		uint32_t nShift;
		SIRPerfectHashStrategy eStrategy;
	};

	struct BuildResult
	{
		SIRArray<index_type, SLOTS> indices{};
		SIRArray<uint32_t, BUCKETS> displacements{};
		uint64_t nSeed = 0;
		uint64_t nBase = 0;
		uint32_t nShift = 0;
		bool bIdentity = false;
		SIRPerfectHashStrategy eStrategy = SIRPerfectHashStrategy::Empty;
		SIRPerfectHashStatus eStatus = SIRPerfectHashStatus::SearchExhausted;
	};

	// Access::key(entry) returns the key by const reference. Entry order is
	// preserved: lookup returns the original input ordinal, not a hash slot.
	template <typename Access, typename Input, const Input& rInput>
	static constexpr BuildResult build( void ) noexcept
	{
		constexpr BuildResult result = build_impl<Access>( rInput );
		return result;
	}

	// Emit only the metadata used by this particular build. Direct ordered
	// integer sets and singleton/empty sets emit neither index nor bucket array.
	template <const BuildResult& rResult>
	class Storage final
	{
	public:
		static constexpr size_t INDEX_COUNT =
			rResult.eStrategy == SIRPerfectHashStrategy::Direct
				? ( rResult.bIdentity ? 0 : N )
				: ( rResult.eStrategy == SIRPerfectHashStrategy::Seeded || rResult.eStrategy == SIRPerfectHashStrategy::Displaced ? SLOTS : 0 );
		static constexpr size_t BUCKET_COUNT = rResult.eStrategy == SIRPerfectHashStrategy::Displaced ? BUCKETS : 0;

		static constexpr SIRArray<index_type, INDEX_COUNT> make_indices( void ) noexcept
		{
			SIRArray<index_type, INDEX_COUNT> result{};
			if constexpr ( INDEX_COUNT != 0 ) {
				for ( size_t i = 0; i < INDEX_COUNT; ++i ) {
					result.data()[i] = rResult.indices.data()[i];
				}
			}
			return result;
		}

		static constexpr SIRArray<uint32_t, BUCKET_COUNT> make_displacements( void ) noexcept
		{
			SIRArray<uint32_t, BUCKET_COUNT> result{};
			if constexpr ( BUCKET_COUNT != 0 ) {
				for ( size_t i = 0; i < BUCKET_COUNT; ++i ) {
					result.data()[i] = rResult.displacements.data()[i];
				}
			}
			return result;
		}

		inline static constexpr SIRArray<index_type, INDEX_COUNT> INDICES = make_indices();
		inline static constexpr SIRArray<uint32_t, BUCKET_COUNT> DISPLACEMENTS = make_displacements();

		static constexpr Layout make_layout( void ) noexcept
		{
			Layout layout{ nullptr, nullptr, rResult.nSeed, rResult.nBase, rResult.nShift, rResult.eStrategy };
			if constexpr ( INDEX_COUNT != 0 ) {
				layout.pIndices = INDICES.data();
			}
			if constexpr ( BUCKET_COUNT != 0 ) {
				layout.pDisplacements = DISPLACEMENTS.data();
			}
			return layout;
		}

		inline static constexpr Layout LAYOUT = make_layout();
	};

	static constexpr index_type candidate( const Layout& rLayout, const Key& rKey ) noexcept
	{
		if constexpr ( N == 0 ) {
			return INVALID;
		} else if constexpr ( N == 1 ) {
			return 0;
		} else {
			if constexpr ( std::is_integral<Key>::value || std::is_enum<Key>::value ) {
				if ( rLayout.eStrategy == SIRPerfectHashStrategy::Direct ) {
					const uint64_t nSlot = ( static_cast<uint64_t>( rKey ) - rLayout.nBase ) >> rLayout.nShift;
					if ( nSlot >= N ) {
						return INVALID;
					}
					return rLayout.pIndices == nullptr ? static_cast<index_type>( nSlot ) : rLayout.pIndices[nSlot];
				}
			}
			const uint64_t nHash = Policy::hash( rKey, rLayout.nSeed );
			if ( rLayout.eStrategy == SIRPerfectHashStrategy::Seeded ) {
				return rLayout.pIndices[slot( nHash )];
			}
			const uint32_t nDisplacement = rLayout.pDisplacements[bucket( nHash )];
			if ( nDisplacement == EMPTY_BUCKET ) {
				return INVALID;
			}
			if ( nDisplacement & SINGLETON_TAG ) {
				return static_cast<index_type>( nDisplacement & ~SINGLETON_TAG );
			}
			return rLayout.pIndices[displaced_slot( nHash, nDisplacement )];
		}
	}

private:
	template <typename Access, typename Input>
	static constexpr BuildResult build_impl( const Input& rInput ) noexcept
	{
		BuildResult result{};
		if constexpr ( N == 0 ) {
			result.eStatus = SIRPerfectHashStatus::Success;
		} else if constexpr ( N == 1 ) {
			result.eStrategy = SIRPerfectHashStrategy::Singleton;
			result.eStatus = SIRPerfectHashStatus::Success;
		} else {
			if constexpr ( std::is_same<Policy, SIRPerfectHashPolicy<Key>>::value && ( std::is_integral<Key>::value || std::is_enum<Key>::value ) ) {
				// The direct builder rejects every repeated index, proving uniqueness.
				if ( try_direct<Access>( rInput, result ) ) {
					return result;
				}
			}
			if ( has_duplicates<Access>( rInput ) ) {
				result.eStatus = SIRPerfectHashStatus::DuplicateKey;
				return result;
			}
			for ( uint32_t i = 0; i < SEED_ATTEMPTS; ++i ) {
				if ( try_seeded<Access>( rInput, result, seed( i ) ) ) {
					return result;
				}
			}
			for ( uint32_t i = 0; i < BUCKET_ATTEMPTS; ++i ) {
				if ( try_displaced<Access>( rInput, result, seed( i ) ) ) {
					return result;
				}
			}
		}
		return result;
	}

	static constexpr uint64_t seed( uint32_t i ) noexcept
	{
		return SIRHashOps::splitMixFinal( UINT64_C( 0x9e3779b97f4a7c15 ) * ( uint64_t( i ) + 1 ) );
	}

	static constexpr uint32_t slot( uint64_t nHash ) noexcept
	{
		if constexpr ( COMPACT ) {
			return static_cast<uint32_t>( nHash % SLOTS );
		}
		return static_cast<uint32_t>( nHash & ( SLOTS - 1 ) );
	}

	static constexpr uint32_t bucket( uint64_t nHash ) noexcept
	{
		return static_cast<uint32_t>( ( nHash >> 32 ) & ( BUCKETS - 1 ) );
	}

	static constexpr uint32_t displaced_slot( uint64_t nHash, uint32_t nDisplacement ) noexcept
	{
		return slot( SIRHashOps::saltedSplitMix( nHash, nDisplacement ) );
	}

	static constexpr void reset_indices( BuildResult& rResult ) noexcept
	{
		for ( uint32_t i = 0; i < SLOTS; ++i ) {
			rResult.indices.data()[i] = INVALID;
		}
	}

	template <typename Access, typename Input>
	static constexpr bool has_duplicates( const Input& rInput ) noexcept
	{
		// Compile-time-only open addressing. Never part of runtime lookup.
		SIRArray<index_type, power_of_two( static_cast<uint32_t>( N * 2 ) )> seen{};
		const uint32_t nMask = static_cast<uint32_t>( seen.size() - 1 );
		for ( size_t i = 0; i < seen.size(); ++i ) {
			seen.data()[i] = INVALID;
		}
		for ( size_t i = 0; i < N; ++i ) {
			const Key& rKey = Access::key( rInput.data()[i] );
			uint32_t iSlot = static_cast<uint32_t>( Policy::hash( rKey, seed( 0 ) ) ) & nMask;
			while ( seen.data()[iSlot] != INVALID ) {
				if ( Policy::equal( rKey, Access::key( rInput.data()[seen.data()[iSlot]] ) ) ) {
					return true;
				}
				iSlot = ( iSlot + 1 ) & nMask;
			}
			seen.data()[iSlot] = static_cast<index_type>( i );
		}
		return false;
	}

	template <typename Access, typename Input>
	static constexpr bool try_direct( const Input& rInput, BuildResult& rResult ) noexcept
	{
		Key minimum = Access::key( rInput.data()[0] );
		for ( size_t i = 1; i < N; ++i ) {
			if ( Access::key( rInput.data()[i] ) < minimum ) {
				minimum = Access::key( rInput.data()[i] );
			}
		}
		const uint64_t nBase = static_cast<uint64_t>( minimum );
		uint64_t nBits = 0;
		for ( size_t i = 0; i < N; ++i ) {
			nBits |= static_cast<uint64_t>( Access::key( rInput.data()[i] ) ) - nBase;
		}
		if ( nBits == 0 ) {
			return false;
		}
		uint32_t nShift = 0;
		while ( ( nBits & 1 ) == 0 ) {
			++nShift;
			nBits >>= 1;
		}
		reset_indices( rResult );
		bool bIdentity = true;
		for ( size_t i = 0; i < N; ++i ) {
			const uint64_t nIndex = ( static_cast<uint64_t>( Access::key( rInput.data()[i] ) ) - nBase ) >> nShift;
			if ( nIndex >= N || rResult.indices.data()[nIndex] != INVALID ) {
				return false;
			}
			rResult.indices.data()[nIndex] = static_cast<index_type>( i );
			bIdentity = bIdentity && nIndex == i;
		}
		rResult.nBase = nBase;
		rResult.nShift = nShift;
		rResult.bIdentity = bIdentity;
		rResult.eStrategy = SIRPerfectHashStrategy::Direct;
		rResult.eStatus = SIRPerfectHashStatus::Success;
		return true;
	}

	template <typename Access, typename Input>
	static constexpr bool try_seeded( const Input& rInput, BuildResult& rResult, uint64_t nSeed ) noexcept
	{
		reset_indices( rResult );
		for ( size_t i = 0; i < N; ++i ) {
			const uint32_t iSlot = slot( Policy::hash( Access::key( rInput.data()[i] ), nSeed ) );
			if ( rResult.indices.data()[iSlot] != INVALID ) {
				return false;
			}
			rResult.indices.data()[iSlot] = static_cast<index_type>( i );
		}
		rResult.nSeed = nSeed;
		rResult.eStrategy = SIRPerfectHashStrategy::Seeded;
		rResult.eStatus = SIRPerfectHashStatus::Success;
		return true;
	}

	struct BucketScratch
	{
		SIRArray<uint64_t, N> hashes{};
		SIRArray<uint32_t, N> next{};
		SIRArray<uint32_t, BUCKETS> heads{};
		SIRArray<uint32_t, BUCKETS> counts{};
		SIRArray<uint32_t, BUCKETS> order{};
		SIRArray<uint32_t, N> trialSlots{};
	};

	static constexpr bool place_bucket( BucketScratch& rScratch, BuildResult& rResult, uint32_t iBucket ) noexcept
	{
		const uint32_t iHead = rScratch.heads.data()[iBucket];
		const uint32_t nCount = rScratch.counts.data()[iBucket];
		if ( nCount == 0 ) {
			return true;
		}
		if ( nCount == 1 ) {
			rResult.displacements.data()[iBucket] = SINGLETON_TAG | iHead;
			return true;
		}
		for ( uint32_t nDisplacement = 1; nDisplacement <= DISPLACEMENT_ATTEMPTS; ++nDisplacement ) {
			uint32_t nPlaced = 0;
			uint32_t i = iHead;
			while ( i != UINT32_MAX ) {
				const uint32_t iSlot = displaced_slot( rScratch.hashes.data()[i], nDisplacement );
				if ( rResult.indices.data()[iSlot] != INVALID ) {
					break;
				}
				rResult.indices.data()[iSlot] = static_cast<index_type>( i );
				rScratch.trialSlots.data()[nPlaced++] = iSlot;
				i = rScratch.next.data()[i];
			}
			if ( nPlaced == nCount ) {
				rResult.displacements.data()[iBucket] = nDisplacement;
				return true;
			}
			for ( uint32_t j = 0; j < nPlaced; ++j ) {
				rResult.indices.data()[rScratch.trialSlots.data()[j]] = INVALID;
			}
		}
		return false;
	}

	template <typename Access, typename Input>
	static constexpr bool try_displaced( const Input& rInput, BuildResult& rResult, uint64_t nSeed ) noexcept
	{
		BucketScratch scratch{};
		reset_indices( rResult );
		for ( uint32_t i = 0; i < BUCKETS; ++i ) {
			scratch.heads.data()[i] = UINT32_MAX;
			rResult.displacements.data()[i] = EMPTY_BUCKET;
			scratch.order.data()[i] = i;
		}
		for ( uint32_t i = 0; i < N; ++i ) {
			const uint64_t nHash = Policy::hash( Access::key( rInput.data()[i] ), nSeed );
			const uint32_t iBucket = bucket( nHash );
			scratch.hashes.data()[i] = nHash;
			// Equal full digests within a bucket cannot be separated by displacement.
			for ( uint32_t j = scratch.heads.data()[iBucket]; j != UINT32_MAX; j = scratch.next.data()[j] ) {
				if ( scratch.hashes.data()[j] == nHash ) {
					return false;
				}
			}
			scratch.next.data()[i] = scratch.heads.data()[iBucket];
			scratch.heads.data()[iBucket] = i;
			++scratch.counts.data()[iBucket];
		}
		// Stable counting sort by descending bucket size (linear scratch work).
		SIRArray<uint32_t, N + 1> offsets{};
		for ( uint32_t i = 0; i < BUCKETS; ++i ) {
			++offsets.data()[scratch.counts.data()[i]];
		}
		uint32_t nOffset = 0;
		for ( size_t i = N + 1; i != 0; --i ) {
			const uint32_t nCount = offsets.data()[i - 1];
			offsets.data()[i - 1] = nOffset;
			nOffset += nCount;
		}
		for ( uint32_t i = 0; i < BUCKETS; ++i ) {
			scratch.order.data()[offsets.data()[scratch.counts.data()[i]]++] = i;
		}
		for ( uint32_t i = 0; i < BUCKETS; ++i ) {
			if ( !place_bucket( scratch, rResult, scratch.order.data()[i] ) ) {
				return false;
			}
		}
		rResult.nSeed = nSeed;
		rResult.eStrategy = SIRPerfectHashStrategy::Displaced;
		rResult.eStatus = SIRPerfectHashStatus::Success;
		return true;
	}
};

#endif // __SIR_PERFECT_HASH_H__
