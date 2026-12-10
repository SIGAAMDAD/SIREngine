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

#ifndef __SIR_STRING_POOL_H__
#define __SIR_STRING_POOL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Containers/Detail/SIRIndexViewOps.h>
#include <type_traits>
#include <Core/Memory/Storage/SIRStorageTypes.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <atomic>
#include <stddef.h>
#include <stdint.h>

constexpr uint32_t SIR_STRING_TABLE_DEFAULT_SLOT_COUNT = 16384;
constexpr uint32_t SIR_STRING_TABLE_DEFAULT_BLOCK_SIZE = 1U << 20;
constexpr uint16_t SIR_STRING_CATALOG_VERSION = 1;
constexpr uint32_t SIR_STRING_CACHE_TIER_COUNT = 6;

/* Compile-time A/B switches for isolated hash experiments. */
#ifndef SIR_STRING_GROUPED_INDEX
#define SIR_STRING_GROUPED_INDEX 0
#endif
#ifndef SIR_STRING_ADAPTIVE_INDEX
#define SIR_STRING_ADAPTIVE_INDEX 0
#endif
#ifndef SIR_STRING_XXH3_HASH
// Enable only after the pinned xxHash submodule is wired into this target.
#define SIR_STRING_XXH3_HASH 0
#endif
/* Optional index occupancy experiment. Production default preserves 50%. */
#ifndef SIR_STRING_INDEX_TARGET_LOAD_PERCENT
#define SIR_STRING_INDEX_TARGET_LOAD_PERCENT 50
#endif

/* Identity copies never acquire or release decoded character storage. The
   IDs are allocated from a never-reused process-global range. Each pool
   maps its local immutable indices into that range. Zero is invalid. */
class SIRStringAtom
{
public:
	SIRStringAtom( void ) noexcept;
	explicit SIRStringAtom( uint32_t nId ) noexcept;

	operator bool( void ) const noexcept;
	bool operator==( const SIRStringAtom& other ) const noexcept;
	bool operator!=( const SIRStringAtom& other ) const noexcept;
	uintptr_t operator()( const SIRStringAtom& key ) const noexcept;

	uint32_t getId( void ) const noexcept;
	uint64_t hash( void ) const noexcept;
	bool isValid( void ) const noexcept;

	void reset( void ) noexcept;

protected:
private:
	uint32_t m_nId;
};

/* Out-of-class inline definitions follow the idTech-era header convention. */
inline SIRStringAtom::SIRStringAtom( void ) noexcept
	: m_nId( 0 )
{
}

inline SIRStringAtom::SIRStringAtom( uint32_t nId ) noexcept
	: m_nId( nId )
{
}

inline void SIRStringAtom::reset( void ) noexcept
{
	m_nId = 0;
}

inline uint32_t SIRStringAtom::getId( void ) const noexcept
{
	return m_nId;
}

inline uint64_t SIRStringAtom::hash( void ) const noexcept
{
	return static_cast<uint64_t>( m_nId );
}

inline bool SIRStringAtom::isValid( void ) const noexcept
{
	return m_nId != 0;
}

inline SIRStringAtom::operator bool( void ) const noexcept
{
	return m_nId != 0;
}

inline bool SIRStringAtom::operator==( const SIRStringAtom& other ) const noexcept
{
	return m_nId == other.m_nId;
}

inline bool SIRStringAtom::operator!=( const SIRStringAtom& other ) const noexcept
{
	return m_nId != other.m_nId;
}

inline uintptr_t SIRStringAtom::operator()( const SIRStringAtom& key ) const noexcept
{
	return key.m_nId;
}

typedef char sirStringAtomSizeCheck_t[sizeof( SIRStringAtom ) == 4 ? 1 : -1];
typedef char sirStringAtomCopyCheck_t[__is_trivially_copyable( SIRStringAtom ) ? 1 : -1];

class SIRStringPool;

struct SIRStringLeaseBinding
{
	uint32_t nSlot;
	uint32_t nAtomId;
	uint32_t nGeneration;
	const char *pData;
	uint32_t nBytes;
};

/* A lease owns either a decoded cache pin or stable dynamic-text storage.
   Release invalidates this lease and decrements one ownership count.
   Last release performs no cleanup; cached bytes remain until reuse. */
class SIRStringLease
{
public:
	SIRStringLease( void ) noexcept;
	SIRStringLease( const SIRStringLease& ) = delete;
	~SIRStringLease() noexcept;

	SIRStringLease& operator=( const SIRStringLease& ) = delete;

	const char *data( void ) const noexcept;
	uint32_t bytes( void ) const noexcept;
	bool isValid( void ) const noexcept;

	void release( void ) noexcept;

protected:
private:
	friend class SIRStringPool;
	void bind( SIRStringPool *pPool, const SIRStringLeaseBinding& binding ) noexcept;

	SIRStringPool *m_pPool;
	const char *m_pData;
	uint32_t m_nSlot;
	uint32_t m_nAtomId;
	uint32_t m_nGeneration;
	uint32_t m_nBytes;
};

enum class SIRStringStatus : uint8_t
{
	StringOk = 0,
	StringNotInitialized,
	StringInvalidAtom,
	StringInvalidArgument,
	StringCorruptCatalog,
	StringOutputTooSmall,
	StringAllSlotsPinned,
	StringCapacityExhausted
};

/* The whole registry, immutable catalog, mutable text arena and decoded cache
   are carved from one caller-owned contiguous memory span. No hot-path heap. */
struct SIRStringPoolConfig
{
	uint32_t nHashBuckets;
	uint32_t nMaxNames;
	uint32_t nDynamicTextBytes;
	uint32_t nShortSlots;
	uint32_t nLongSlots;
	uint32_t nShortBytes;
	uint32_t nLongBytes;
	/* Maximum capacities above stay hard bounds. Zero initial values select
	   conservative defaults. Adaptive budgets grow logically inside the
	   pre-reserved backing span; neither source pointers nor atom IDs move. */
	bool bAdaptiveBudgets;
	uint32_t nInitialNameBudget;
	uint32_t nInitialDynamicTextBytes;
	uint32_t nInitialShortSlots;
	uint32_t nInitialLongSlots;
	/* Six independently budgeted decoded-cache classes. Legacy two-tier
	   fields above remain valid when bTieredCache is false. */
	bool bTieredCache;
	uint32_t nTierSlots[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t nTierBytes[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t nInitialTierSlots[SIR_STRING_CACHE_TIER_COUNT];
};

/* On-disk SIRS v1 records are serialized as little-endian fields; do not
   reinterpret_cast packed input bytes to this structure. */
struct SIRCookedStringEntry
{
	uint32_t nOffset;
	uint16_t nDecodedBytes;
	uint16_t nEncodedBytesAndFlags;
};

typedef char sirCookedRecordSizeCheck_t[sizeof( SIRCookedStringEntry ) == 8 ? 1 : -1];

/* Persistent, lazily resolved text owner. set() does not touch characters.
   First data()/get() acquires ownership (decoding compressed text on a miss).
   Subsequent data()/get() calls read the same pointer without new atomics.
   Keep the owner alive for as long as its returned pointer is in use. */
class SIRStringTextRef
{
public:
	SIRStringTextRef( void ) noexcept;
	SIRStringTextRef( const SIRStringTextRef& ) = delete;
	~SIRStringTextRef() noexcept;

	SIRStringTextRef& operator=( const SIRStringTextRef& ) = delete;

	/* First call resolves/decompresses; later calls return the same pointer. */
	const char *data( void ) noexcept;
	uint32_t bytes( void ) noexcept;
	bool isPinned( void ) const noexcept;
	SIRStringStatus get( const char *& pText, uint32_t& nBytes ) noexcept;

	void set( SIRStringPool *pPool, SIRStringAtom atom ) noexcept;
	void release( void ) noexcept;

protected:
private:
	SIRStringPool *m_pPool;
	SIRStringAtom m_Atom;
	SIRStringLease m_Lease;
};

struct SIRStringPoolSpan
{
	void *pMemory;
	size_t nMemoryBytes;
	const void *pCooked;
	size_t nCookedBytes;
};

struct SIRStringPoolStats
{
	uint32_t nStringCount;
	uint32_t nSlotCount;
	uint32_t nBlockCount;
	uint64_t nReservedBytes;
	uint32_t nCachedStrings;
	uint32_t nPinnedLeases;
	uint32_t nDynamicTextBytes;
	uint32_t nDecodedSlotCount;
	uint32_t nActiveNameBudget;
	uint32_t nActiveDynamicTextBudget;
	uint32_t nActiveShortSlots;
	uint32_t nActiveLongSlots;
	uint32_t nActiveTierSlots[SIR_STRING_CACHE_TIER_COUNT];
};
struct SIRStringPoolCookedEntry;
struct SIRStringPoolDynamicEntry;
struct SIRStringPoolCacheSlot;

class SIRStringPool
{
public:
	SIRStringPool( void ) noexcept;
	SIRStringPool( const SIRStringPool& ) = delete;
	~SIRStringPool() noexcept;

	SIRStringPool& operator=( const SIRStringPool& ) = delete;

	bool isInitialized( void ) const noexcept;
	uint32_t getDecodedByteLength( SIRStringAtom atom ) const noexcept;
	uint64_t getContentHash( SIRStringAtom atom ) const noexcept;
	uint32_t getStringCount( void ) const noexcept;
	uint32_t getSlotCount( void ) const noexcept;
	uint32_t getBlockCount( void ) const noexcept;
	uint64_t getReservedBytes( void ) const noexcept;
	SIRStringPoolStats getStats( void ) const noexcept;

	static SIRStringPoolConfig defaultConfig( void ) noexcept;
	static size_t requiredBytes( const SIRStringPoolConfig& config, size_t nCookedBytes ) noexcept;
	static size_t requiredBytes( const SIRStringPoolConfig& config, const void *pCooked, size_t nCookedBytes ) noexcept;

	/* Preferred span comes from SIRMemoryManager; the caller owns it. */
	bool initialize( const SIRStringPoolSpan& span, const SIRStringPoolConfig& config ) noexcept;
	/* Explicit allocator path owns one SIRMemory domain allocation. */
	bool initialize( const SIRContainerAllocator *pAllocator, const SIRStringPoolConfig& config ) noexcept;
	/* Caller establishes exclusive shutdown/retirement. Live leases reject. */
	bool shutdown( void ) noexcept;
	bool retireScope( void ) noexcept;

	SIRStringAtom intern( const char *pszString ) noexcept;
	SIRStringAtom intern( const char *pszString, size_t nLength ) noexcept;
	SIRStringAtom find( const char *pszString ) const noexcept;
	SIRStringAtom find( const char *pszString, size_t nLength ) const noexcept;

	template <size_t N>
	inline SIRStringAtom internLiteral( const char ( &szString )[N] ) noexcept
	{
		return intern( szString, N - 1 );
	}

	template <size_t N>
	inline SIRStringAtom findLiteral( const char ( &szString )[N] ) const noexcept
	{
		return find( szString, N - 1 );
	}

	// Explicit scoped-enum extents preserve the ordinary deduced literal APIs.
	template <auto nExtent, typename std::enable_if<std::is_enum<decltype( nExtent )>::value, int>::type = 0>
	inline SIRStringAtom internLiteral( const char ( &szString )[SIRTemplateExtent<nExtent>::template as<size_t>()] ) noexcept
	{
		constexpr size_t N = SIRTemplateExtent<nExtent>::template as<size_t>();
		return intern( szString, N - 1 );
	}

	template <auto nExtent, typename std::enable_if<std::is_enum<decltype( nExtent )>::value, int>::type = 0>
	inline SIRStringAtom findLiteral( const char ( &szString )[SIRTemplateExtent<nExtent>::template as<size_t>()] ) const noexcept
	{
		constexpr size_t N = SIRTemplateExtent<nExtent>::template as<size_t>();
		return find( szString, N - 1 );
	}

	/* Reacquiring the same atom into the same live lease is idempotent. */
	SIRStringStatus acquire( SIRStringAtom atom, SIRStringLease& lease ) noexcept;

	/* Direct raw pointer remains valid only until pool retirement/shutdown.
	   Compressed cooked names return nullptr; use acquire() for those. */
	const char *peekRaw( SIRStringAtom atom, uint32_t& nBytes ) const noexcept;
	SIRStringStatus decodeInto( SIRStringAtom atom, char *pszOutput, size_t nCapacity, uint32_t& nWritten ) const noexcept;

	SIRStringAtom atomFromCookedOrdinal( uint32_t nOrdinal, uint64_t nExpectedCatalogHash ) const noexcept;

protected:
private:
	friend class SIRStringLease;
	friend class SIRStringPoolTestAccess;

	static uint16_t readU16( const uint8_t *pBytes ) noexcept;
	static uint32_t readU32( const uint8_t *pBytes ) noexcept;
	static uint64_t readU64( const uint8_t *pBytes ) noexcept;
	static bool isPowerOfTwo( uint32_t nValue ) noexcept;
	static uint64_t lookupHash( const char *pText, size_t nLength ) noexcept;
	void *carve( size_t nBytes, size_t nAlignment ) noexcept;
	bool loadCatalog( const uint8_t *pCooked, size_t nCookedBytes ) noexcept;
	bool decodeCooked( uint32_t nIndex, char *pOutput, size_t nCapacity, uint32_t& nWritten ) const noexcept;
	bool matchesCooked( uint32_t nIndex, const char *pText, size_t nBytes ) const noexcept;
	bool matchesDynamic( uint32_t nIndex, const char *pText, size_t nBytes ) const noexcept;
	uint32_t findLocal( const char *pText, size_t nLength, uint64_t nHash ) const noexcept;
	uint32_t findLocalFlat( const char *pText, size_t nLength, uint64_t nHash ) const noexcept;
	bool findInsertionSlot( uint64_t nHash, uint32_t& nSlot ) const noexcept;
	void publishIndex( uint32_t nSlot, uint64_t nHash, uint32_t nIndexPlus ) noexcept;
	SIRStringAtom makeAtom( uint32_t nLocalIndex ) const noexcept;
	bool resolveIndex( SIRStringAtom atom, uint32_t& nIndex ) const noexcept;
	bool tryAcquireHot( uint32_t nIndex, uint32_t nAtomId, SIRStringLease& lease ) const noexcept;
	SIRStringStatus acquireTiered( uint32_t nIndex, SIRStringAtom atom, SIRStringLease& lease ) noexcept;
	void releaseLease( uint32_t nSlot, uint32_t nGeneration ) noexcept;
	void resetState( void ) noexcept;

	uint8_t *m_pMemory;
	size_t m_nMemoryBytes;
	size_t m_nCursor;
	bool m_bOwnsMemory;
	SIRContainerAllocator m_Allocator;
	uint32_t m_nBaseId;
	uint64_t m_nCatalogHash;
	uint32_t m_nHashBuckets;
	uint32_t m_nMaxNames;
	uint32_t m_nCookedNames;
	uint32_t m_nDynamicTextCapacity;
	uint32_t m_nDynamicUsed;
	uint32_t m_nCacheCursor;
	uint32_t m_nCacheSlots;
	/* Monotonic, cache-lock-owned virgin cursors. A slot is counted as
	   initialized only after its first successful decoded publication. */
	uint32_t m_nNextUnusedShort;
	uint32_t m_nNextUnusedLong;
	uint32_t m_nShortBytes;
	uint32_t m_nLongBytes;
	uint32_t m_nShortSlots;
	uint32_t m_nLongSlots;
	bool m_bTieredCache;
	uint32_t m_nTierStart[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t m_nTierSlots[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t m_nTierBytes[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t m_nTierNext[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t m_nTierCursor[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t m_nInitialTierSlots[SIR_STRING_CACHE_TIER_COUNT];
	uint32_t m_nActiveTierSlots[SIR_STRING_CACHE_TIER_COUNT];
	bool m_bAdaptiveBudgets;
	uint32_t m_nInitialNameBudget;
	uint32_t m_nInitialDynamicTextBudget;
	uint32_t m_nInitialShortSlots;
	uint32_t m_nInitialLongSlots;
	uint32_t m_nActiveNameBudget;
	uint32_t m_nActiveDynamicTextBudget;
	uint32_t m_nActiveShortSlots;
	uint32_t m_nActiveLongSlots;
	std::atomic<uint32_t> m_nNames;
	std::atomic<uint32_t> m_nDirectLeases;
#if SIR_STRING_GROUPED_INDEX
	std::atomic<uint64_t> *m_pGroupControl;
	uint8_t *m_pGroupIndices;
#if SIR_STRING_ADAPTIVE_INDEX
	std::atomic<uint32_t> *m_pDynamicIndex;
	bool m_bGroupedIndex;
#endif
#else
	std::atomic<uint32_t> *m_pDynamicIndex;
#endif
	SIRStringPoolCookedEntry *m_pCooked;
	uint64_t *m_pCookedHashes;
	std::atomic<uint32_t> *m_pCookedHot;
	SIRStringPoolDynamicEntry *m_pDynamicEntries;
	SIRStringPoolCacheSlot *m_pCache;
	uint8_t *m_pDynamic;
	const uint8_t *m_pBlob;
	uint32_t m_nBlobBytes;
	mutable SIRSpinLock m_registryLock;
	mutable SIRSpinLock m_cacheLock;
};

#endif // __SIR_STRING_POOL_H__
