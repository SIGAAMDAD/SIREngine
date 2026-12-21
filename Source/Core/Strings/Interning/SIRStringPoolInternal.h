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

#ifndef __SIR_STRINGPOOLINTERNAL_H__
#define __SIR_STRINGPOOLINTERNAL_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Base/SIRHashOps.h>
#include <Core/Strings/Interning/SIRStringPool.h>
#include <Core/Strings/Storage/SIRStringWordCodec.h>
#include <Core/Base/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRStringOps.h>
#include <atomic>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <new>
#if SIR_STRING_GROUPED_INDEX && defined( _MSC_VER )
#include <intrin.h>
#endif
#if SIR_STRING_XXH3_HASH
#include <Core/Hashing/NonCryptographic/SIRXXHash.h>
#endif

static constexpr size_t SIR_COOKED_HEADER_BYTES = 48;
static constexpr uint32_t SIR_MAX_COOKED_TEXT_BYTES = 1024;
static constexpr uint32_t SIR_DIRECT_TEXT_SLOT = UINT32_MAX;
static constexpr uint32_t SIR_OWNED_TEXT_SLOT = UINT32_MAX - 1;
static constexpr uint32_t SIR_ENTRY_INDEX_MASK = 0x00ffffffU;
static constexpr uint32_t SIR_DEFAULT_CACHE_COUNTS[SIR_STRING_CACHE_TIER_COUNT] = { 512, 256, 128, 64, 24, 12 };
static constexpr uint32_t SIR_DEFAULT_CACHE_BYTES[SIR_STRING_CACHE_TIER_COUNT] = { 16, 64, 128, 256, 512, 1024 };
static constexpr uint32_t SIR_INITIAL_CACHE_COUNTS[SIR_STRING_CACHE_TIER_COUNT] = { 16, 8, 4, 2, 1, 1 };
#if SIR_STRING_GROUPED_INDEX
static constexpr uint64_t SIR_GROUP_EMPTY = 0x8080808080808080ULL;

static inline uint16_t groupMask( uint64_t lo, uint64_t hi, uint8_t value ) noexcept
{
	uint64_t szControl[2];
	SIRMemoryOps::writeLittle<uint64_t>( szControl, lo );
	SIRMemoryOps::writeLittle<uint64_t>( szControl + 1, hi );
	return static_cast<uint16_t>( SIRSIMDInline::matchMask( reinterpret_cast<const uint8_t *>( szControl ), 16, value ) );
}

#endif

/* Limits are admission budgets, not additional allocations. The caller
   reserves the hard maximum once so hot atom/lease addresses remain stable. */
static inline uint32_t initialBudget( uint32_t nMaximum, uint32_t nRequested, uint32_t nDefault ) noexcept
{
	const uint32_t nInitial = nRequested != 0 ? nRequested : nDefault;
	return nInitial < nMaximum ? nInitial : nMaximum;
}

static inline uint32_t grownBudget( uint32_t nActive, uint32_t nRequired, uint32_t nMaximum ) noexcept
{
	while ( nActive < nRequired && nActive < nMaximum ) {
		const uint64_t nDoubled = nActive == 0 ? 1u : static_cast<uint64_t>( nActive ) * 2u;
		nActive = nDoubled > nMaximum ? nMaximum : static_cast<uint32_t>( nDoubled );
	}
	return nActive;
}

static inline uint32_t nextPowerOfTwo( uint64_t value ) noexcept
{
	if ( value > 0x80000000ULL ) {
		return 0;
	}
	uint32_t n = 1;
	while ( n < value ) {
		n <<= 1;
	}
	return n;
}

struct SIRStringPoolCookedEntry
{
	uint32_t nOffset;
	uint16_t nLength;
	uint16_t nFlags;
};

struct SIRStringPoolDynamicEntry
{
	uint64_t nHash;
	uint64_t nLookupHash;
	uint32_t nOffset;
	uint32_t nLength;
	uint32_t nId;
	uint32_t nReferences;
	uint32_t iNextFree;
	uint32_t nHot;
	bool bPersistent;
	SIRStringEncoding eEncoding;
	union
	{
		SIRStringExternalStorage *pExternal;
		uint64_t nWord;
	};
	bool isEncoded( void ) const noexcept
	{
		return eEncoding != SIRStringEncoding::Raw && eEncoding != SIRStringEncoding::External;
	}
	const char *getData( const uint8_t *pArena ) const noexcept
	{
		if ( isEncoded() ) {
			return nullptr;
		}
		return eEncoding == SIRStringEncoding::External ? pExternal->pData : reinterpret_cast<const char *>( pArena ) + nOffset;
	}
};

struct SIRStringPoolFreeRange
{
	uint32_t iOffset;
	uint32_t nBytes;
};

class SIRStringRegistryGuard
{
public:
	explicit SIRStringRegistryGuard( SIRSpinLock& rLock ) noexcept : m_rLock( rLock ) { m_rLock.lock(); }
	~SIRStringRegistryGuard() noexcept { m_rLock.unlock(); }
	SIRStringRegistryGuard( const SIRStringRegistryGuard& ) = delete;
	SIRStringRegistryGuard& operator=( const SIRStringRegistryGuard& ) = delete;
	SIRStringRegistryGuard( SIRStringRegistryGuard&& ) = delete;
	SIRStringRegistryGuard& operator=( SIRStringRegistryGuard&& ) = delete;
private:
	SIRSpinLock& m_rLock;
};

struct SIRStringPoolCacheSlot
{
	SIRStringPoolCacheSlot( const SIRStringPoolCacheSlot& ) = delete;
	SIRStringPoolCacheSlot( SIRStringPoolCacheSlot&& ) = delete;
	SIRStringPoolCacheSlot& operator=( const SIRStringPoolCacheSlot& ) = delete;
	SIRStringPoolCacheSlot& operator=( SIRStringPoolCacheSlot&& ) = delete;
	~SIRStringPoolCacheSlot( void ) = default;

	std::atomic<uint32_t> nPins;
	std::atomic<uint32_t> nAtomId;
	uint32_t nGeneration;
	uint32_t nCapacity;
	uint32_t nBytes;
	char *pszData;

	SIRStringPoolCacheSlot( void ) noexcept
		: nPins( 0 ),
		  nAtomId( 0 ),
		  nGeneration( 0 ),
		  nCapacity( 0 ),
		  nBytes( 0 ),
		  pszData( NULL )
	{
	}
};

#endif // __SIR_STRINGPOOLINTERNAL_H__
