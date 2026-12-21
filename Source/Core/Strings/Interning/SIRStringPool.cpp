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

#include <Core/Base/SIRByteOps.h>
#include <Core/Memory/Storage/SIRRawStorage.h>
#include <Core/Strings/Interning/SIRStringPoolInternal.h>

static std::atomic<uint64_t> s_nNextAtomId( 1 );
static std::atomic<SIRStringPool *> s_pProcessPool( nullptr );

bool SIRStringPool::reserveAtomIds( uint32_t count, uint32_t& baseId ) noexcept
{
	uint64_t first = s_nNextAtomId.load( std::memory_order_relaxed );
	for ( ;; ) {
		if ( first > UINT32_MAX || count > static_cast<uint64_t>( UINT32_MAX ) + 1 - first ) {
			return false;
		}
		if ( s_nNextAtomId.compare_exchange_weak( first, first + count, std::memory_order_acq_rel, std::memory_order_relaxed ) ) {
			baseId = static_cast<uint32_t>( first );
			return true;
		}
	}
}

SIRStringLease::SIRStringLease( void ) noexcept
	: m_pPool( NULL ),
	  m_pData( NULL ),
	  m_nSlot( 0 ),
	  m_nAtomId( 0 ),
	  m_nGeneration( 0 ),
	  m_nBytes( 0 )
{
}

SIRStringLease::SIRStringLease( SIRStringLease&& rOther ) noexcept
	: SIRStringLease()
{
	*this = std::move( rOther );
}

SIRStringLease& SIRStringLease::operator=( SIRStringLease&& rOther ) noexcept
{
	if ( this != &rOther ) {
		release();
		m_pPool = std::exchange( rOther.m_pPool, nullptr );
		m_pData = std::exchange( rOther.m_pData, nullptr );
		m_nSlot = std::exchange( rOther.m_nSlot, 0u );
		m_nAtomId = std::exchange( rOther.m_nAtomId, 0u );
		m_nGeneration = std::exchange( rOther.m_nGeneration, 0u );
		m_nBytes = std::exchange( rOther.m_nBytes, 0u );
	}
	return *this;
}

void SIRStringLease::bind( SIRStringPool *pPool, const SIRStringLeaseBinding& binding ) noexcept
{
	m_pPool = pPool;
	m_pData = binding.pData;
	m_nSlot = binding.nSlot;
	m_nAtomId = binding.nAtomId;
	m_nGeneration = binding.nGeneration;
	m_nBytes = binding.nBytes;
}

SIRStringLease::~SIRStringLease() noexcept
{
	release();
}

void SIRStringLease::release( void ) noexcept
{
	SIRStringPool *pPool = m_pPool;
	if ( pPool == NULL ) {
		return;
	}
	const uint32_t slot = m_nSlot;
	const uint32_t generation = m_nGeneration;
	m_pPool = NULL;
	m_pData = NULL;
	m_nBytes = 0;
	m_nSlot = 0;
	m_nAtomId = 0;
	m_nGeneration = 0;
	pPool->releaseLease( slot, generation );
}

const char *SIRStringLease::data( void ) const noexcept
{
	return m_pData;
}

uint32_t SIRStringLease::bytes( void ) const noexcept
{
	return m_nBytes;
}

bool SIRStringLease::isValid( void ) const noexcept
{
	return m_pPool != NULL;
}

SIRStringPool::SIRStringPool( void ) noexcept
	: m_pMemory( NULL ),
	  m_nMemoryBytes( 0 ),
	  m_nCursor( 0 ),
	  m_bOwnsMemory( false ),
	  m_Allocator(),
	  m_nBaseId( 0 ),
	  m_nCatalogHash( 0 ),
	  m_nHashBuckets( 0 ),
	  m_nMaxNames( 0 ),
	  m_nCookedNames( 0 ),
	  m_nDynamicTextCapacity( 0 ),
	  m_nDynamicUsed( 0 ),
	  m_nCacheCursor( 0 ),
	  m_nCacheSlots( 0 ),
	  m_nNextUnusedShort( 0 ),
	  m_nNextUnusedLong( 0 ),
	  m_nShortBytes( 0 ),
	  m_nLongBytes( 0 ),
	  m_nShortSlots( 0 ),
	  m_nLongSlots( 0 ),
	  m_bTieredCache( false ),
	  m_bAdaptiveBudgets( false ),
	  m_nInitialNameBudget( 0 ),
	  m_nInitialDynamicTextBudget( 0 ),
	  m_nInitialShortSlots( 0 ),
	  m_nInitialLongSlots( 0 ),
	  m_nActiveNameBudget( 0 ),
	  m_nActiveDynamicTextBudget( 0 ),
	  m_nActiveShortSlots( 0 ),
	  m_nActiveLongSlots( 0 ),
	  m_nNames( 0 ),
	  m_nDirectLeases( 0 ),
#if SIR_STRING_GROUPED_INDEX
	  m_pGroupControl( NULL ),
	  m_pGroupIndices( NULL ),
#if SIR_STRING_ADAPTIVE_INDEX
	  m_pDynamicIndex( NULL ),
	  m_bGroupedIndex( false ),
#endif
#else
	  m_pDynamicIndex( NULL ),
#endif
	  m_pCooked( NULL ),
	  m_pCookedHashes( NULL ),
	  m_pCookedHot( NULL ),
	  m_pDynamicEntries( NULL ),
	  m_pCache( NULL ),
	  m_pDynamic( NULL ),
	  m_pBlob( NULL ),
	  m_nBlobBytes( 0 )
{
}

SIRStringPool::~SIRStringPool() noexcept
{
	SIR_CHECK( shutdown() && "SIRStringPool destroyed with live owners" );
}

SIRStringPoolConfig SIRStringPool::defaultConfig( void ) noexcept
{
	SIRStringPoolConfig config;
	memset( &config, 0, sizeof( config ) );
	config.nHashBuckets = SIR_STRING_TABLE_DEFAULT_SLOT_COUNT;
	config.nMaxNames = 8192;
	config.nDynamicTextBytes = SIR_STRING_TABLE_DEFAULT_BLOCK_SIZE;
	config.nShortSlots = 16;
	config.nLongSlots = 4;
	config.nShortBytes = 128;
	config.nLongBytes = 1024;
	config.bAdaptiveBudgets = true;
	config.bTieredCache = true;
	for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
		config.nTierSlots[iTier] = SIR_DEFAULT_CACHE_COUNTS[iTier];
		config.nTierBytes[iTier] = SIR_DEFAULT_CACHE_BYTES[iTier];
	}
	return config;
}

size_t SIRStringPool::requiredBytes( const SIRStringPoolConfig& config, size_t cookedBytes ) noexcept
{
	if ( SIR_STRING_INDEX_TARGET_LOAD_PERCENT < 25 || SIR_STRING_INDEX_TARGET_LOAD_PERCENT > 85 || !isPowerOfTwo( config.nHashBuckets ) ||
		 config.nMaxNames == 0 || config.nMaxNames > SIR_ENTRY_INDEX_MASK || ( cookedBytes != 0 && cookedBytes < SIR_COOKED_HEADER_BYTES ) ||
		 ( config.bAdaptiveBudgets && ( config.nInitialNameBudget > config.nMaxNames || config.nInitialDynamicTextBytes > config.nDynamicTextBytes ) ) ) {
		return 0;
	}
	uint64_t nCacheSlots = 0;
	if ( config.bTieredCache ) {
		uint32_t nPreviousBytes = 0;
		for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
			if ( config.nTierBytes[iTier] <= nPreviousBytes || ( config.bAdaptiveBudgets && config.nInitialTierSlots[iTier] > config.nTierSlots[iTier] ) ) {
				return 0;
			}
			nPreviousBytes = config.nTierBytes[iTier];
			nCacheSlots += config.nTierSlots[iTier];
		}
		if ( nCacheSlots > UINT32_MAX || nPreviousBytes < SIR_MAX_COOKED_TEXT_BYTES ) {
			return 0;
		}
	} else {
		if ( config.nLongBytes < config.nShortBytes || config.nLongBytes < SIR_MAX_COOKED_TEXT_BYTES ||
			 ( config.bAdaptiveBudgets && ( config.nInitialShortSlots > config.nShortSlots || config.nInitialLongSlots > config.nLongSlots ) ) ) {
			return 0;
		}
		nCacheSlots = static_cast<uint64_t>( config.nShortSlots ) + config.nLongSlots;
		if ( nCacheSlots > UINT32_MAX ) {
			return 0;
		}
	}
	uint64_t requiredSlots =
		( static_cast<uint64_t>( config.nMaxNames ) * 100 + SIR_STRING_INDEX_TARGET_LOAD_PERCENT - 1 ) / SIR_STRING_INDEX_TARGET_LOAD_PERCENT;
#if SIR_STRING_GROUPED_INDEX && !SIR_STRING_ADAPTIVE_INDEX
	if ( requiredSlots < 16 ) {
		requiredSlots = 16;
	}
#endif
	const uint32_t slots = nextPowerOfTwo( requiredSlots );
	if ( slots == 0 ) {
		return 0;
	}
	const size_t cookedUpper = cookedBytes ? ( cookedBytes - 48 ) / 8 < config.nMaxNames ? ( cookedBytes - 48 ) / 8 : config.nMaxNames : 0;
	size_t total = 0, bytes = 0;
#if SIR_STRING_GROUPED_INDEX
	/* 1 control byte + 3 immutable index bytes per slot, equal to the
	   4-byte packed tag footprint of the original table. */
	if ( !SIRArithmeticOps::checkedMultiply( slots, 4, &bytes ) || !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ) {
		return 0;
	}
#else
	if ( !SIRArithmeticOps::checkedMultiply( slots, sizeof( std::atomic<uint32_t> ), &bytes ) || !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ) {
		return 0;
	}
#endif
	if ( !SIRArithmeticOps::checkedMultiply( slots, sizeof( uint32_t ), &bytes ) || !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ||
		 !SIRArithmeticOps::checkedMultiply( static_cast<size_t>( config.nMaxNames ) + 1, sizeof( SIRStringPoolFreeRange ), &bytes ) ||
		 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ||
		 !SIRArithmeticOps::checkedMultiply( cookedUpper, sizeof( uint32_t ), &bytes ) || !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ) {
		return 0;
	}
	if ( !SIRArithmeticOps::checkedMultiply( config.nMaxNames, sizeof( SIRStringPoolDynamicEntry ), &bytes ) ||
		 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ||
		 !SIRArithmeticOps::checkedMultiply( cookedUpper, sizeof( SIRStringPoolCookedEntry ) + sizeof( uint64_t ) + sizeof( std::atomic<uint32_t> ), &bytes ) ||
		 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ||
		 !SIRArithmeticOps::checkedMultiply( static_cast<size_t>( nCacheSlots ), sizeof( SIRStringPoolCacheSlot ), &bytes ) ||
		 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ||
		 !SIRArithmeticOps::checkedAdd( total, static_cast<size_t>( config.nDynamicTextBytes ) + 1, &total ) ||
		 !SIRArithmeticOps::checkedAdd( total, cookedBytes, &total ) ) {
		return 0;
	}
	if ( config.bTieredCache ) {
		for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
			if ( !SIRArithmeticOps::checkedMultiply( config.nTierSlots[iTier], static_cast<size_t>( config.nTierBytes[iTier] ) + 1, &bytes ) ||
				 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ) {
				return 0;
			}
		}
	} else {
		if ( !SIRArithmeticOps::checkedMultiply( config.nShortSlots, static_cast<size_t>( config.nShortBytes ) + 1, &bytes ) ||
			 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ||
			 !SIRArithmeticOps::checkedMultiply( config.nLongSlots, static_cast<size_t>( config.nLongBytes ) + 1, &bytes ) ||
			 !SIRArithmeticOps::checkedAdd( total, bytes, &total ) ) {
			return 0;
		}
	}
	return SIRArithmeticOps::checkedAdd( total, 8 * 64, &total ) ? total : 0;
}

size_t SIRStringPool::requiredBytes( const SIRStringPoolConfig& config, const void *pCooked, size_t cookedBytes ) noexcept
{
	if ( cookedBytes && ( !pCooked || cookedBytes < 48 || !SIRMemoryOps::equalBytes( pCooked, "SIRS", 4 ) ||
							SIRByteOps::readLittle<uint16_t>( static_cast<const uint8_t *>( pCooked ) + 4 ) != SIR_STRING_CATALOG_VERSION ) ) {
		return 0;
	}
	const size_t conservative = requiredBytes( config, cookedBytes );
	if ( !conservative || !cookedBytes ) {
		return conservative;
	}
	const size_t cookedUpper = ( cookedBytes - 48 ) / 8 < config.nMaxNames ? ( cookedBytes - 48 ) / 8 : config.nMaxNames;
	const uint32_t cooked = SIRByteOps::readLittle<uint32_t>( static_cast<const uint8_t *>( pCooked ) + 8 );
	if ( cooked > cookedUpper ) {
		return 0;
	}
	/* Every cooked record replaces a 16-byte dynamic descriptor and adds
	   an 8-byte descriptor, 8-byte hash and 4-byte hint: net +4 bytes. */
	return conservative - ( cookedUpper - cooked ) * 24 - static_cast<size_t>( cooked ) * sizeof( SIRStringPoolDynamicEntry );
}

void *SIRStringPool::carve( size_t nBytes, size_t nAlignment ) noexcept
{
	if ( m_pMemory == NULL || nAlignment == 0 || ( nAlignment & ( nAlignment - 1 ) ) != 0 ) {
		return NULL;
	}
	const uintptr_t base = reinterpret_cast<uintptr_t>( m_pMemory );
	if ( m_nCursor > UINTPTR_MAX - base || base + m_nCursor > UINTPTR_MAX - ( nAlignment - 1 ) ) {
		return NULL;
	}
	const uintptr_t start = ( base + m_nCursor + nAlignment - 1 ) & ~( static_cast<uintptr_t>( nAlignment ) - 1 );
	const size_t offset = static_cast<size_t>( start - base );
	if ( offset > m_nMemoryBytes || nBytes > m_nMemoryBytes - offset ) {
		return NULL;
	}
	m_nCursor = offset + nBytes;
	return reinterpret_cast<void *>( start );
}

void SIRStringPool::resetState( void ) noexcept
{
	m_pMemory = NULL;
	m_nMemoryBytes = m_nCursor = 0;
	m_bOwnsMemory = false;
	memset( &m_Allocator, 0, sizeof( m_Allocator ) );
	m_nBaseId = 0;
	m_nCatalogHash = 0;
	m_nHashBuckets = m_nMaxNames = m_nCookedNames = 0;
	m_nDynamicTextCapacity = m_nDynamicUsed = m_nCacheCursor = m_nCacheSlots = 0;
	m_nNextUnusedShort = m_nNextUnusedLong = 0;
	m_nShortSlots = m_nLongSlots = m_nShortBytes = m_nLongBytes = 0;
	m_bTieredCache = false;
	memset( m_nTierStart, 0, sizeof( m_nTierStart ) );
	memset( m_nTierSlots, 0, sizeof( m_nTierSlots ) );
	memset( m_nTierBytes, 0, sizeof( m_nTierBytes ) );
	memset( m_nTierNext, 0, sizeof( m_nTierNext ) );
	memset( m_nTierCursor, 0, sizeof( m_nTierCursor ) );
	memset( m_nInitialTierSlots, 0, sizeof( m_nInitialTierSlots ) );
	memset( m_nActiveTierSlots, 0, sizeof( m_nActiveTierSlots ) );
	m_bAdaptiveBudgets = false;
	m_nInitialNameBudget = m_nInitialDynamicTextBudget = m_nInitialShortSlots = m_nInitialLongSlots = 0;
	m_nActiveNameBudget = m_nActiveDynamicTextBudget = m_nActiveShortSlots = m_nActiveLongSlots = 0;
	m_nBlobBytes = 0;
	m_nNames.store( 0, std::memory_order_relaxed );
	m_nDirectLeases.store( 0, std::memory_order_relaxed );
#if SIR_STRING_GROUPED_INDEX
	m_pGroupControl = NULL;
	m_pGroupIndices = NULL;
#if SIR_STRING_ADAPTIVE_INDEX
	m_pDynamicIndex = NULL;
	m_bGroupedIndex = false;
#endif
#else
	m_pDynamicIndex = NULL;
#endif
	m_pCooked = NULL;
	m_pCookedHashes = NULL;
	m_pCookedHot = NULL;
	m_pDynamicEntries = NULL;
	m_pCache = NULL;
	m_pDynamic = NULL;
	m_pBlob = NULL;
	m_eScope = SIRStringPoolScope::Process;
	m_nLiveNames = m_nOwnedReferences = m_nFreeRanges = 0;
	m_nFreeEntry = UINT32_MAX;
	m_pszIdIndex = nullptr;
	m_pszCookedReferences = nullptr;
	m_pszFreeRanges = nullptr;
}

bool SIRStringPool::initialize( const SIRStringPoolSpan& span, const SIRStringPoolConfig& config ) noexcept
{
	void *pMemory = span.pMemory;
	size_t nMemoryBytes = span.nMemoryBytes;
	const void *pCooked = span.pCooked;
	size_t nCookedBytes = span.nCookedBytes;
	if ( m_pMemory != NULL || pMemory == NULL || ( pCooked == NULL && nCookedBytes != 0 ) ) {
		return false;
	}
	if ( config.eScope != SIRStringPoolScope::Process && config.eScope != SIRStringPoolScope::ScopedBlob ) {
		return false;
	}
	if ( config.eScope == SIRStringPoolScope::ScopedBlob && nCookedBytes != 0 ) {
		return false;
	}
	/* Preflight the cooked count before carving, without trusting offsets. */
	uint32_t cooked = 0;
	if ( nCookedBytes != 0 ) {
		if ( nCookedBytes < SIR_COOKED_HEADER_BYTES || !SIRMemoryOps::equalBytes( pCooked, "SIRS", 4 ) ||
			 SIRByteOps::readLittle<uint16_t>( static_cast<const uint8_t *>( pCooked ) + 4 ) != SIR_STRING_CATALOG_VERSION ) {
			return false;
		}
		cooked = SIRByteOps::readLittle<uint32_t>( static_cast<const uint8_t *>( pCooked ) + 8 );
	}
	const size_t required = requiredBytes( config, pCooked, nCookedBytes );
	if ( required == 0 || nMemoryBytes < required || cooked > config.nMaxNames ) {
		return false;
	}
	if ( span.pStorageAllocator ) {
		if ( !SIRRawStorage::isValidAllocator( span.pStorageAllocator ) ) {
			return false;
		}
		m_Allocator = *span.pStorageAllocator;
	}
	m_pMemory = static_cast<uint8_t *>( pMemory );
	m_nMemoryBytes = nMemoryBytes;
	m_nCursor = 0;
	uint64_t requiredSlots =
		( static_cast<uint64_t>( config.nMaxNames ) * 100 + SIR_STRING_INDEX_TARGET_LOAD_PERCENT - 1 ) / SIR_STRING_INDEX_TARGET_LOAD_PERCENT;
#if SIR_STRING_GROUPED_INDEX && !SIR_STRING_ADAPTIVE_INDEX
	if ( requiredSlots < 16 ) {
		requiredSlots = 16;
	}
#endif
	m_nHashBuckets = nextPowerOfTwo( requiredSlots );
	m_nMaxNames = config.nMaxNames;
	m_eScope = config.eScope;
	m_nDynamicTextCapacity = config.nDynamicTextBytes;
	m_nShortSlots = config.nShortSlots;
	m_nLongSlots = config.nLongSlots;
	m_nShortBytes = config.nShortBytes;
	m_nLongBytes = config.nLongBytes;
	m_bTieredCache = config.bTieredCache;
	m_nCacheSlots = m_bTieredCache ? 0 : m_nShortSlots + m_nLongSlots;
	m_bAdaptiveBudgets = config.bAdaptiveBudgets;
	for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
		m_nTierStart[iTier] = m_nCacheSlots;
		m_nTierSlots[iTier] = 0;
		m_nTierBytes[iTier] = 0;
		m_nTierNext[iTier] = 0;
		m_nTierCursor[iTier] = 0;
		m_nInitialTierSlots[iTier] = 0;
		m_nActiveTierSlots[iTier] = 0;
		if ( m_bTieredCache ) {
			m_nTierSlots[iTier] = config.nTierSlots[iTier];
			m_nTierBytes[iTier] = config.nTierBytes[iTier];
			m_nInitialTierSlots[iTier] = m_bAdaptiveBudgets
											 ? initialBudget( config.nTierSlots[iTier], config.nInitialTierSlots[iTier], SIR_INITIAL_CACHE_COUNTS[iTier] )
											 : config.nTierSlots[iTier];
			m_nActiveTierSlots[iTier] = m_nInitialTierSlots[iTier];
			m_nCacheSlots += m_nTierSlots[iTier];
		}
	}
	m_nInitialNameBudget = m_bAdaptiveBudgets ? initialBudget( m_nMaxNames, config.nInitialNameBudget, 512 ) : m_nMaxNames;
	m_nInitialDynamicTextBudget = m_bAdaptiveBudgets ? initialBudget( m_nDynamicTextCapacity, config.nInitialDynamicTextBytes, 65536 ) : m_nDynamicTextCapacity;
	m_nInitialShortSlots = m_bAdaptiveBudgets ? initialBudget( m_nShortSlots, config.nInitialShortSlots, 4 ) : m_nShortSlots;
	m_nInitialLongSlots = m_bAdaptiveBudgets ? initialBudget( m_nLongSlots, config.nInitialLongSlots, 1 ) : m_nLongSlots;
	m_nActiveNameBudget = m_nInitialNameBudget < cooked ? cooked : m_nInitialNameBudget;
	m_nActiveDynamicTextBudget = m_nInitialDynamicTextBudget;
	m_nActiveShortSlots = m_nInitialShortSlots;
	m_nActiveLongSlots = m_nInitialLongSlots;
	m_nNextUnusedShort = 0;
	m_nNextUnusedLong = m_nShortSlots;
	m_nCookedNames = cooked;
	m_nNames.store( 0, std::memory_order_relaxed );
	m_nDirectLeases.store( 0, std::memory_order_relaxed );
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	/* Small sets avoid the metadata-group setup; large random-access
	   sets use 16-way control groups. Both use 4 bytes per slot. */
	m_bGroupedIndex = m_nMaxNames >= 32768;
	if ( m_bGroupedIndex ) {
#endif
		m_pGroupControl = ( std::atomic<uint64_t> * )carve( static_cast<size_t>( m_nHashBuckets ), alignof( std::atomic<uint64_t> ) );
		m_pGroupIndices = static_cast<uint8_t *>( carve( static_cast<size_t>( m_nHashBuckets ) * 3, 1 ) );
#if SIR_STRING_ADAPTIVE_INDEX
	} else {
		m_pDynamicIndex =
			( std::atomic<uint32_t> * )carve( static_cast<size_t>( m_nHashBuckets * sizeof( std::atomic<uint32_t> ) ), alignof( std::atomic<uint32_t> ) );
	}
#endif
#else
	m_pDynamicIndex =
		( std::atomic<uint32_t> * )carve( static_cast<size_t>( m_nHashBuckets * sizeof( std::atomic<uint32_t> ) ), alignof( std::atomic<uint32_t> ) );
#endif
	m_pCooked = static_cast<SIRStringPoolCookedEntry *>(
		carve( static_cast<size_t>( cooked ) * sizeof( SIRStringPoolCookedEntry ), alignof( SIRStringPoolCookedEntry ) ) );
	m_pCookedHashes = static_cast<uint64_t *>( carve( static_cast<size_t>( cooked * sizeof( uint64_t ) ), alignof( uint64_t ) ) );
	m_pCookedHot = ( std::atomic<uint32_t> * )carve( static_cast<size_t>( cooked * sizeof( std::atomic<uint32_t> ) ), alignof( std::atomic<uint32_t> ) );
	m_pDynamicEntries = static_cast<SIRStringPoolDynamicEntry *>(
		carve( static_cast<size_t>( m_nMaxNames - cooked ) * sizeof( SIRStringPoolDynamicEntry ), alignof( SIRStringPoolDynamicEntry ) ) );
	m_pszIdIndex = static_cast<uint32_t *>( carve( static_cast<size_t>( m_nHashBuckets ) * sizeof( uint32_t ), alignof( uint32_t ) ) );
	m_pszCookedReferences = static_cast<uint32_t *>( carve( static_cast<size_t>( cooked ) * sizeof( uint32_t ), alignof( uint32_t ) ) );
	m_pszFreeRanges = static_cast<SIRStringPoolFreeRange *>( carve( ( static_cast<size_t>( m_nMaxNames ) + 1 ) * sizeof( SIRStringPoolFreeRange ), alignof( SIRStringPoolFreeRange ) ) );
	m_pCache = static_cast<SIRStringPoolCacheSlot *>(
		carve( static_cast<size_t>( m_nCacheSlots ) * sizeof( SIRStringPoolCacheSlot ), alignof( SIRStringPoolCacheSlot ) ) );
	m_pDynamic = static_cast<uint8_t *>( carve( static_cast<size_t>( m_nDynamicTextCapacity ) + 1, 1 ) );
	uint8_t *copy = static_cast<uint8_t *>( carve( nCookedBytes, 1 ) );
#if SIR_STRING_GROUPED_INDEX
	if (
#if SIR_STRING_ADAPTIVE_INDEX
		( m_bGroupedIndex ? ( m_pGroupControl == NULL || m_pGroupIndices == NULL ) : m_pDynamicIndex == NULL ) ||
#else
		m_pGroupControl == NULL || m_pGroupIndices == NULL ||
#endif
		m_pCooked == NULL ||
#else
	if ( m_pDynamicIndex == NULL || m_pCooked == NULL ||
#endif
		m_pCookedHashes == NULL || m_pCookedHot == NULL || m_pDynamicEntries == NULL || m_pCache == NULL || m_pDynamic == NULL ||
		( nCookedBytes && copy == NULL ) || !m_pszIdIndex || !m_pszCookedReferences || !m_pszFreeRanges ) {
		resetState();
		return false;
	}
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	if ( m_bGroupedIndex ) {
#endif
		for ( uint32_t i = 0; i < m_nHashBuckets / 8; ++i ) {
			new ( &m_pGroupControl[i] ) std::atomic<uint64_t>( SIR_GROUP_EMPTY );
		}
		memset( m_pGroupIndices, 0, static_cast<size_t>( m_nHashBuckets ) * 3 );
#if SIR_STRING_ADAPTIVE_INDEX
	} else {
		for ( uint32_t i = 0; i < m_nHashBuckets; ++i ) {
			new ( &m_pDynamicIndex[i] ) std::atomic<uint32_t>( 0 );
		}
	}
#endif
#else
	for ( uint32_t i = 0; i < m_nHashBuckets; ++i ) {
		new ( &m_pDynamicIndex[i] ) std::atomic<uint32_t>( 0 );
	}
#endif
	for ( uint32_t i = 0; i < cooked; ++i ) {
		new ( &m_pCooked[i] ) SIRStringPoolCookedEntry();
		new ( &m_pCookedHashes[i] ) uint64_t( 0 );
		new ( &m_pCookedHot[i] ) std::atomic<uint32_t>( 0 );
	}
	for ( uint32_t i = 0; i < m_nCacheSlots; ++i ) {
		new ( &m_pCache[i] ) SIRStringPoolCacheSlot();
		if ( m_bTieredCache ) {
			uint32_t iTier = 0;
			while ( iTier + 1 < SIR_STRING_CACHE_TIER_COUNT && i >= m_nTierStart[iTier + 1] ) {
				++iTier;
			}
			m_pCache[i].nCapacity = m_nTierBytes[iTier];
		} else {
			m_pCache[i].nCapacity = i < m_nShortSlots ? m_nShortBytes : m_nLongBytes;
		}
		m_pCache[i].pszData = static_cast<char *>( carve( static_cast<size_t>( m_pCache[i].nCapacity ) + 1, 1 ) );
		if ( m_pCache[i].pszData == NULL ) {
			resetState();
			return false;
		}
	}
	if ( nCookedBytes ) {
		memcpy( copy, pCooked, nCookedBytes );
		if ( !loadCatalog( copy, nCookedBytes ) ) {
			resetState();
			return false;
		}
	}
	uint32_t baseId = 0;
	if ( !reserveAtomIds( m_nCookedNames ? m_nCookedNames : 1, baseId ) ) {
		resetState();
		return false;
	}
	m_nBaseId = baseId;
	resetDynamic();
	return true;
}

bool SIRStringPool::initialize( const SIRContainerAllocator *pAllocator, const SIRStringPoolConfig& config ) noexcept
{
	if ( !SIRRawStorage::isValidAllocator( pAllocator ) || m_pMemory != nullptr ) {
		return false;
	}
	const size_t nBytes = requiredBytes( config, 0 );
	if ( nBytes == 0 ) {
		return false;
	}
	void *pMemory = nullptr;
	if ( !SIRRawStorage::tryAllocate( pAllocator, nBytes, alignof( max_align_t ), &pMemory ) ) {
		return false;
	}
	if ( !initialize( { pMemory, nBytes, nullptr, 0 }, config ) ) {
		SIRRawStorage::deallocate( pAllocator, pMemory, nBytes, alignof( max_align_t ) );
		return false;
	}
	m_bOwnsMemory = true;
	m_Allocator = *pAllocator;
	return true;
}

bool SIRStringPool::shutdown( void ) noexcept
{
	if ( m_pMemory == NULL ) {
		return true;
	}
	if ( m_nOwnedReferences != 0 || m_nDirectLeases.load( std::memory_order_acquire ) != 0 ) {
		return false;
	}
	m_cacheLock.lock();
	for ( uint32_t i = 0; i < m_nCacheSlots; ++i ) {
		if ( m_pCache[i].nPins.load( std::memory_order_acquire ) != 0 ) {
			m_cacheLock.unlock();
			return false;
		}
	}
	m_cacheLock.unlock();
	uint8_t *pMemory = m_pMemory;
	const size_t nBytes = m_nMemoryBytes;
	const bool owned = m_bOwnsMemory;
	const SIRContainerAllocator allocator = m_Allocator;
	SIRStringPool *pExpected = this;
	s_pProcessPool.compare_exchange_strong( pExpected, nullptr );
	releaseExternalEntries();
	resetState();
	if ( owned ) {
		SIRRawStorage::deallocate( &allocator, pMemory, nBytes, alignof( max_align_t ) );
	}
	return true;
}

bool SIRStringPool::retireScope( void ) noexcept
{
	if ( !isInitialized() || m_nDirectLeases.load( std::memory_order_acquire ) != 0 ) {
		return false;
	}
	/* Caller establishes an exclusive retirement boundary. Locks guard
	   internal state while checking for retained compressed-text owners. */
	m_registryLock.lock();
	if ( m_nOwnedReferences != 0 ) {
		m_registryLock.unlock();
		return false;
	}
	m_cacheLock.lock();
	for ( uint32_t i = 0; i < m_nCacheSlots; ++i ) {
		if ( m_pCache[i].nPins.load( std::memory_order_acquire ) != 0 ) {
			m_cacheLock.unlock();
			m_registryLock.unlock();
			return false;
		}
	}
	uint32_t freshBase = 0;
	if ( !reserveAtomIds( m_nCookedNames ? m_nCookedNames : 1, freshBase ) ) {
		m_cacheLock.unlock();
		m_registryLock.unlock();
		return false;
	}
#if SIR_STRING_GROUPED_INDEX
#if SIR_STRING_ADAPTIVE_INDEX
	if ( m_bGroupedIndex ) {
#endif
		for ( uint32_t i = 0; i < m_nHashBuckets / 8; ++i ) {
			m_pGroupControl[i].store( SIR_GROUP_EMPTY, std::memory_order_release );
		}
		memset( m_pGroupIndices, 0, static_cast<size_t>( m_nHashBuckets ) * 3 );
#if SIR_STRING_ADAPTIVE_INDEX
	} else {
		for ( uint32_t i = 0; i < m_nHashBuckets; ++i ) {
			m_pDynamicIndex[i].store( 0, std::memory_order_release );
		}
	}
#endif
#else
	for ( uint32_t i = 0; i < m_nHashBuckets; ++i ) {
		m_pDynamicIndex[i].store( 0, std::memory_order_release );
	}
#endif
	for ( uint32_t i = 0; i < m_nCacheSlots; ++i ) {
		m_pCache[i].nAtomId.store( 0, std::memory_order_release );
	}
	for ( uint32_t i = 0; i < m_nCookedNames; ++i ) {
		m_pCookedHot[i].store( 0, std::memory_order_release );
	}
	m_nNextUnusedShort = 0;
	m_nNextUnusedLong = m_nShortSlots;
	for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
		m_nTierNext[iTier] = 0;
		m_nTierCursor[iTier] = 0;
		m_nActiveTierSlots[iTier] = m_nInitialTierSlots[iTier];
	}
	m_nActiveShortSlots = m_nInitialShortSlots;
	m_nActiveLongSlots = m_nInitialLongSlots;
	m_nActiveNameBudget = m_nInitialNameBudget < m_nCookedNames ? m_nCookedNames : m_nInitialNameBudget;
	m_nActiveDynamicTextBudget = m_nInitialDynamicTextBudget;
	m_nCacheCursor = 0;
	releaseExternalEntries();
	resetDynamic();
	m_nBaseId = freshBase;
	/* The immutable cooked data is already verified and never relocated.
	   Rebuild its index without allocating or reopening the catalog. */
#if SIR_STRING_XXH3_HASH
	char text[SIR_MAX_COOKED_TEXT_BYTES + 1];
#endif
	for ( uint32_t i = 0; i < m_nCookedNames; ++i ) {
		uint32_t slot = 0;
#if SIR_STRING_XXH3_HASH
		uint32_t written = 0;
		const bool decoded = decodeCooked( i, text, sizeof( text ), written );
		SIR_ASSERT( decoded );
		const uint64_t hash = lookupHash( text, written );
		const bool inserted = decoded && findInsertionSlot( hash, slot );
#else
		const uint64_t hash = m_pCookedHashes[i];
		const bool inserted = findInsertionSlot( hash, slot );
#endif
		SIR_ASSERT( inserted );
		if ( !inserted ) {
			m_cacheLock.unlock();
			m_registryLock.unlock();
			return false;
		}
		publishIndex( slot, hash, i + 1 );
	}
	m_cacheLock.unlock();
	m_registryLock.unlock();
	return true;
}

bool SIRStringPool::isInitialized( void ) const noexcept
{
	return m_nBaseId != 0;
}

const char *SIRStringPool::peekRaw( SIRStringAtom atom, uint32_t& nBytes ) const noexcept
{
	nBytes = 0;
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t index = 0;
	if ( !resolveIndex( atom, index ) ) {
		return NULL;
	}
	if ( index >= m_nCookedNames ) {
		const SIRStringPoolDynamicEntry& entry = m_pDynamicEntries[index - m_nCookedNames];
		nBytes = entry.nLength;
		return entry.getData( m_pDynamic );
	}
	const SIRStringPoolCookedEntry& entry = m_pCooked[index];
	if ( ( entry.nFlags & 0xc000U ) != 0x8000U ) {
		return NULL;
	}
	nBytes = entry.nLength;
	return reinterpret_cast<const char *>( m_pBlob ) + entry.nOffset;
}

SIRStringStatus SIRStringPool::decodeInto( SIRStringAtom atom, char *out, size_t capacity, uint32_t& written ) const noexcept
{
	written = 0;
	if ( !isInitialized() ) {
		return SIRStringStatus::StringNotInitialized;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t index;
	if ( !resolveIndex( atom, index ) ) {
		return SIRStringStatus::StringInvalidAtom;
	}
	const uint32_t bytes = index < m_nCookedNames ? m_pCooked[index].nLength : m_pDynamicEntries[index - m_nCookedNames].nLength;
	if ( !out || capacity <= bytes ) {
		return SIRStringStatus::StringOutputTooSmall;
	}
	if ( index < m_nCookedNames || m_pDynamicEntries[index - m_nCookedNames].isEncoded() ) {
		return decodeEntry( index, out, capacity, written ) ? SIRStringStatus::StringOk : SIRStringStatus::StringCorruptCatalog;
	}
	const char *pText = index < m_nCookedNames ? reinterpret_cast<const char *>( m_pBlob ) + m_pCooked[index].nOffset
											   : m_pDynamicEntries[index - m_nCookedNames].getData( m_pDynamic );
	memcpy( out, pText, bytes );
	out[bytes] = 0;
	written = bytes;
	return SIRStringStatus::StringOk;
}

uint32_t SIRStringPool::getDecodedByteLength( SIRStringAtom atom ) const noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t index;
	if ( !resolveIndex( atom, index ) ) {
		return 0;
	}
	return index < m_nCookedNames ? m_pCooked[index].nLength : m_pDynamicEntries[index - m_nCookedNames].nLength;
}

uint64_t SIRStringPool::getContentHash( SIRStringAtom atom ) const noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t index;
	if ( !resolveIndex( atom, index ) ) {
		return 0;
	}
	return index < m_nCookedNames ? m_pCookedHashes[index] : m_pDynamicEntries[index - m_nCookedNames].nHash;
}

uint32_t SIRStringPool::getStringCount( void ) const noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	return m_nLiveNames;
}

uint32_t SIRStringPool::getSlotCount( void ) const noexcept
{
	return m_nHashBuckets;
}

uint32_t SIRStringPool::getBlockCount( void ) const noexcept
{
	return isInitialized() ? 1 : 0;
}

uint64_t SIRStringPool::getReservedBytes( void ) const noexcept
{
	return m_nMemoryBytes;
}

SIRStringPoolStats SIRStringPool::getStats( void ) const noexcept
{
	SIRStringPoolStats stats;
	memset( &stats, 0, sizeof( stats ) );
	stats.nStringCount = getStringCount();
	stats.nSlotCount = getSlotCount();
	stats.nDecodedSlotCount = m_nCacheSlots;
	stats.nBlockCount = getBlockCount();
	stats.nReservedBytes = getReservedBytes();
	m_registryLock.lock();
	stats.nDynamicTextBytes = m_nDynamicUsed;
	stats.nActiveNameBudget = m_nActiveNameBudget;
	stats.nActiveDynamicTextBudget = m_nActiveDynamicTextBudget;
	m_registryLock.unlock();
	stats.nPinnedLeases = m_nDirectLeases.load( std::memory_order_acquire );
	if ( m_pCache ) {
		m_cacheLock.lock();
		if ( m_bTieredCache ) {
			for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
				stats.nActiveTierSlots[iTier] = m_nActiveTierSlots[iTier];
				if ( iTier < 3 ) {
					stats.nActiveShortSlots += m_nActiveTierSlots[iTier];
				} else {
					stats.nActiveLongSlots += m_nActiveTierSlots[iTier];
				}
			}
		} else {
			stats.nActiveShortSlots = m_nActiveShortSlots;
			stats.nActiveLongSlots = m_nActiveLongSlots;
		}
		for ( uint32_t i = 0; i < m_nCacheSlots; ++i ) {
			if ( m_pCache[i].nAtomId.load( std::memory_order_acquire ) ) {
				++stats.nCachedStrings;
			}
			stats.nPinnedLeases += m_pCache[i].nPins.load( std::memory_order_acquire );
		}
		m_cacheLock.unlock();
	}
	return stats;
}

bool SIRStringPool::trySetProcessPool( SIRStringPool *pPool ) noexcept
{
	SIRStringPool *pCurrent = s_pProcessPool.load( std::memory_order_acquire );
	if ( pCurrent == pPool ) {
		return true;
	}
	if ( pCurrent || !pPool || !pPool->isInitialized() ) {
		return false;
	}
	if ( pPool->getScope() != SIRStringPoolScope::Process ) {
		return false;
	}
	return s_pProcessPool.compare_exchange_strong( pCurrent, pPool, std::memory_order_acq_rel );
}

SIRStringPool *SIRStringPool::getProcessPool( void ) noexcept
{
	return s_pProcessPool.load( std::memory_order_acquire );
}

SIRStringPoolScope SIRStringPool::getScope( void ) const noexcept
{
	return m_eScope;
}

void SIRStringPool::resetDynamic( void ) noexcept
{
	m_nDynamicUsed = 0;
	m_nFreeEntry = UINT32_MAX;
	m_nOwnedReferences = 0;
	m_nLiveNames = m_nCookedNames;
	m_nNames.store( m_nCookedNames, std::memory_order_relaxed );
	memset( m_pszIdIndex, 0, static_cast<size_t>( m_nHashBuckets ) * sizeof( uint32_t ) );
	memset( m_pszCookedReferences, 0, static_cast<size_t>( m_nCookedNames ) * sizeof( uint32_t ) );
	m_nFreeRanges = m_nDynamicTextCapacity ? 1 : 0;
	if ( m_nFreeRanges ) {
		m_pszFreeRanges[0] = { 0, m_nDynamicTextCapacity };
	}
}

bool SIRStringPool::allocateText( uint32_t nBytes, uint32_t& rOffset ) noexcept
{
	for ( uint32_t iRange = 0; iRange < m_nFreeRanges; ++iRange ) {
		SIRStringPoolFreeRange& rRange = m_pszFreeRanges[iRange];
		if ( rRange.nBytes < nBytes ) {
			continue;
		}
		rOffset = rRange.iOffset;
		rRange.iOffset += nBytes;
		rRange.nBytes -= nBytes;
		if ( rRange.nBytes == 0 ) {
			--m_nFreeRanges;
			memmove( &rRange, &rRange + 1, static_cast<size_t>( m_nFreeRanges - iRange ) * sizeof( rRange ) );
		}
		m_nDynamicUsed += nBytes;
		return true;
	}
	return false;
}

void SIRStringPool::freeText( uint32_t iOffset, uint32_t nBytes ) noexcept
{
	uint32_t iRange = 0;
	while ( iRange < m_nFreeRanges && m_pszFreeRanges[iRange].iOffset < iOffset ) {
		++iRange;
	}
	const bool bMergePrevious = iRange != 0 && m_pszFreeRanges[iRange - 1].iOffset + m_pszFreeRanges[iRange - 1].nBytes == iOffset;
	const bool bMergeNext = iRange < m_nFreeRanges && iOffset + nBytes == m_pszFreeRanges[iRange].iOffset;
	m_nDynamicUsed -= nBytes;
	if ( bMergePrevious ) {
		m_pszFreeRanges[iRange - 1].nBytes += nBytes;
		if ( bMergeNext ) {
			m_pszFreeRanges[iRange - 1].nBytes += m_pszFreeRanges[iRange].nBytes;
			--m_nFreeRanges;
			memmove( m_pszFreeRanges + iRange, m_pszFreeRanges + iRange + 1, static_cast<size_t>( m_nFreeRanges - iRange ) * sizeof( SIRStringPoolFreeRange ) );
		}
		return;
	}
	if ( bMergeNext ) {
		m_pszFreeRanges[iRange].iOffset = iOffset;
		m_pszFreeRanges[iRange].nBytes += nBytes;
		return;
	}
	SIR_CHECK( m_nFreeRanges <= m_nMaxNames );
	memmove( m_pszFreeRanges + iRange + 1, m_pszFreeRanges + iRange, static_cast<size_t>( m_nFreeRanges - iRange ) * sizeof( SIRStringPoolFreeRange ) );
	m_pszFreeRanges[iRange] = { iOffset, nBytes };
	++m_nFreeRanges;
}

uint32_t SIRStringPool::findIdSlot( uint32_t nId ) const noexcept
{
	const uint32_t nMask = m_nHashBuckets - 1;
	uint32_t iSlot = ( nId * 0x9e3779b1U ) & nMask;
	while ( m_pszIdIndex[iSlot] ) {
		const uint32_t iIndex = m_pszIdIndex[iSlot] - 1;
		if ( m_pDynamicEntries[iIndex - m_nCookedNames].nId == nId ) {
			break;
		}
		iSlot = ( iSlot + 1 ) & nMask;
	}
	return iSlot;
}

void SIRStringPool::eraseId( uint32_t nId ) noexcept
{
	const uint32_t nMask = m_nHashBuckets - 1;
	uint32_t iSlot = findIdSlot( nId );
	SIR_CHECK( m_pszIdIndex[iSlot] != 0 );
	m_pszIdIndex[iSlot] = 0;
	for ( iSlot = ( iSlot + 1 ) & nMask; m_pszIdIndex[iSlot]; iSlot = ( iSlot + 1 ) & nMask ) {
		const uint32_t nIndexPlus = m_pszIdIndex[iSlot];
		m_pszIdIndex[iSlot] = 0;
		const uint32_t nMovedId = m_pDynamicEntries[nIndexPlus - 1 - m_nCookedNames].nId;
		m_pszIdIndex[findIdSlot( nMovedId )] = nIndexPlus;
	}
}

bool SIRStringPool::retainLocked( uint32_t iIndex ) noexcept
{
	uint32_t& rReferences = iIndex < m_nCookedNames ? m_pszCookedReferences[iIndex] : m_pDynamicEntries[iIndex - m_nCookedNames].nReferences;
	if ( m_nOwnedReferences == UINT32_MAX || rReferences == UINT32_MAX ) {
		return false;
	}
	++rReferences;
	++m_nOwnedReferences;
	return true;
}

void SIRStringPool::releaseLocked( uint32_t iIndex ) noexcept
{
	uint32_t& rReferences = iIndex < m_nCookedNames ? m_pszCookedReferences[iIndex] : m_pDynamicEntries[iIndex - m_nCookedNames].nReferences;
	SIR_CHECK( rReferences != 0 && m_nOwnedReferences != 0 );
	--rReferences;
	--m_nOwnedReferences;
	if ( iIndex >= m_nCookedNames && !rReferences && !m_pDynamicEntries[iIndex - m_nCookedNames].bPersistent ) {
		eraseDynamic( iIndex );
	}
}

void SIRStringPool::eraseDynamic( uint32_t iIndex ) noexcept
{
	SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iIndex - m_nCookedNames];
	eraseIndex( iIndex );
	eraseId( rEntry.nId );
	if ( rEntry.eEncoding == SIRStringEncoding::External || rEntry.eEncoding == SIRStringEncoding::EncodedExternal ) {
		m_nDynamicUsed -= ( rEntry.eEncoding == SIRStringEncoding::EncodedExternal ? rEntry.pExternal->nEncodedBytes : rEntry.nLength ) + 1;
		rEntry.pExternal->pfnRelease( rEntry.pExternal );
		rEntry.pExternal = nullptr;
	} else if ( !rEntry.isEncoded() ) {
		freeText( rEntry.nOffset, rEntry.nLength + 1 );
	}
	rEntry.nId = 0;
	rEntry.iNextFree = m_nFreeEntry;
	m_nFreeEntry = iIndex;
	--m_nLiveNames;
}

bool SIRStringPool::tryRetain( SIRStringAtom atom ) noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t iIndex = 0;
	return resolveIndex( atom, iIndex ) && retainLocked( iIndex );
}

void SIRStringPool::releaseOwned( SIRStringAtom atom ) noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t iIndex = 0;
	SIR_CHECK( resolveIndex( atom, iIndex ) );
	releaseLocked( iIndex );
}

uint32_t SIRStringPool::getOwnedReferenceCount( void ) const noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	return m_nOwnedReferences;
}

bool SIRStringPool::isLive( SIRStringAtom atom ) const noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t iIndex = 0;
	return resolveIndex( atom, iIndex );
}

bool SIRStringPool::tryInternOwned( SIRStringView view, SIRStringAtom& rAtom ) noexcept
{
	if ( !isInitialized() || ( !view.data() && view.size() ) || view.size() == UINT32_MAX ) {
		return false;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	const SIRStringAtom atom = internLocked( view.data() ? view.data() : "", view.size(), false );
	if ( !atom ) {
		return false;
	}
	rAtom = atom;
	return true;
}

SIRStringAtom SIRStringPool::internLocked( const char *pText, uint32_t nBytes, bool bPersistent, SIRStringExternalStorage *pExternal, bool *pAdopted, SIRStringEncoding eEncoding, uint64_t nWord ) noexcept
{
	const uint64_t nHash = lookupHash( pText, nBytes );
	const uint32_t nFound = findLocal( pText, nBytes, nHash );
	if ( nFound ) {
		const uint32_t iIndex = nFound - 1;
		if ( bPersistent ) {
			if ( iIndex >= m_nCookedNames ) {
				m_pDynamicEntries[iIndex - m_nCookedNames].bPersistent = true;
			}
		} else if ( !retainLocked( iIndex ) ) {
			return SIRStringAtom();
		}
		return makeAtom( iIndex );
	}
	if ( m_eScope == SIRStringPoolScope::Process && !SIRStringOps::isValidUtf8( pText, nBytes ) ) {
		return SIRStringAtom();
	}
	bool bEncoded = eEncoding != SIRStringEncoding::Raw;
	if ( bEncoded ) {
		bool bCache = false;
		if ( m_bTieredCache ) {
			for ( uint32_t iTier = 0; iTier < SIR_STRING_CACHE_TIER_COUNT; ++iTier ) {
				bCache |= m_nTierSlots[iTier] != 0 && m_nTierBytes[iTier] >= nBytes;
			}
		} else {
			bCache = ( m_nShortSlots && nBytes <= m_nShortBytes ) || ( m_nLongSlots && nBytes <= m_nLongBytes );
		}
		if ( !bCache && !( pExternal && pExternal->pfnRead ) ) {
			if ( pExternal ) {
				return SIRStringAtom();
			}
			eEncoding = SIRStringEncoding::Raw;
			bEncoded = false;
		}
	}
	const uint32_t nCharge = pExternal && bEncoded ? pExternal->nEncodedBytes : nBytes;
	if ( m_nLiveNames >= m_nMaxNames || ( ( !bEncoded || pExternal ) && nCharge >= m_nDynamicTextCapacity - m_nDynamicUsed ) ) {
		return SIRStringAtom();
	}
	if ( !bPersistent && m_nOwnedReferences == UINT32_MAX ) {
		return SIRStringAtom();
	}
	uint32_t iSlot = 0;
	uint32_t iOffset = 0;
	uint32_t nId = 0;
	if ( !findInsertionSlot( nHash, iSlot ) ) {
		return SIRStringAtom();
	}
	if ( !pExternal && !bEncoded && !allocateText( nBytes + 1, iOffset ) ) {
		return SIRStringAtom();
	}
	if ( !reserveAtomIds( 1, nId ) ) {
		if ( !pExternal && !bEncoded ) {
			freeText( iOffset, nBytes + 1 );
		}
		return SIRStringAtom();
	}
	const uint32_t iIndex = m_nFreeEntry != UINT32_MAX ? m_nFreeEntry : m_nNames.load( std::memory_order_relaxed );
	SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iIndex - m_nCookedNames];
	if ( m_nFreeEntry != UINT32_MAX ) {
		m_nFreeEntry = rEntry.iNextFree;
	} else {
		m_nNames.store( iIndex + 1, std::memory_order_relaxed );
	}
	new ( &rEntry ) SIRStringPoolDynamicEntry();
	rEntry.nHash = SIRHashOps::fnv64( pText, nBytes );
	rEntry.nLookupHash = nHash;
	rEntry.nOffset = iOffset;
	rEntry.nLength = nBytes;
	rEntry.nId = nId;
	rEntry.bPersistent = bPersistent;
	rEntry.eEncoding = eEncoding;
	if ( pExternal ) {
		rEntry.eEncoding = bEncoded ? SIRStringEncoding::EncodedExternal : SIRStringEncoding::External;
		rEntry.pExternal = pExternal;
		m_nDynamicUsed += nCharge + 1;
		*pAdopted = true;
	} else if ( bEncoded ) {
		rEntry.nWord = nWord;
	} else {
		memcpy( m_pDynamic + iOffset, pText, nBytes );
		m_pDynamic[iOffset + nBytes] = 0;
	}
	++m_nLiveNames;
	m_nActiveNameBudget = grownBudget( m_nActiveNameBudget, m_nLiveNames, m_nMaxNames );
	m_nActiveDynamicTextBudget = grownBudget( m_nActiveDynamicTextBudget, m_nDynamicUsed, m_nDynamicTextCapacity );
	m_pszIdIndex[findIdSlot( nId )] = iIndex + 1;
	publishIndex( iSlot, nHash, iIndex + 1 );
	if ( !bPersistent ) {
		SIR_CHECK( retainLocked( iIndex ) );
	}
	return SIRStringAtom( nId );
}

const SIRContainerAllocator *SIRStringPool::getStorageAllocator( void ) const noexcept
{
	return SIRRawStorage::isValidAllocator( &m_Allocator ) ? &m_Allocator : nullptr;
}

bool SIRStringPool::acceptsAllocator( const SIRContainerAllocator *pAllocator ) const noexcept
{
	if ( !SIRRawStorage::isValidAllocator( pAllocator ) || !SIRRawStorage::isValidAllocator( &m_Allocator ) ) {
		return false;
	}
	const bool bSameDomain = pAllocator->nDomainId == m_Allocator.nDomainId && pAllocator->nOwnerTag == m_Allocator.nOwnerTag;
	return bSameDomain && pAllocator->pContext == m_Allocator.pContext && pAllocator->pfnAllocate == m_Allocator.pfnAllocate &&
		pAllocator->pfnDeallocate == m_Allocator.pfnDeallocate;
}

bool SIRStringPool::tryInternExternal( SIRStringExternalStorage& rStorage, uint32_t nBytes, SIRStringAtom& rAtom, bool& rAdopted ) noexcept
{
	rAdopted = false;
	if ( !isInitialized() || !rStorage.pData || !rStorage.pfnRelease ) {
		return false;
	}
	if ( nBytes == UINT32_MAX || rStorage.pData[nBytes] != '\0' || !acceptsAllocator( rStorage.pAllocator ) ) {
		return false;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	const SIRStringAtom atom = internLocked( rStorage.pData, nBytes, false, &rStorage, &rAdopted );
	if ( !atom ) {
		return false;
	}
	rAtom = atom;
	return true;
}

void SIRStringPool::releaseExternalEntries( void ) noexcept
{
	const uint32_t nHigh = m_nNames.load( std::memory_order_relaxed );
	for ( uint32_t iEntry = m_nCookedNames; iEntry < nHigh; ++iEntry ) {
		SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iEntry - m_nCookedNames];
		if ( rEntry.nId && ( rEntry.eEncoding == SIRStringEncoding::External || rEntry.eEncoding == SIRStringEncoding::EncodedExternal ) ) {
			rEntry.pExternal->pfnRelease( rEntry.pExternal );
			rEntry.pExternal = nullptr;
		}
	}
}

bool SIRStringPool::tryInternEncoded( SIRStringView view, SIRStringEncoding eEncoding, uint64_t nWord, SIRStringAtom& rAtom ) noexcept
{
	if ( !isInitialized() ) {
		return false;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	const SIRStringAtom atom = internLocked( view.data(), view.size(), false, nullptr, nullptr, eEncoding, nWord );
	if ( !atom ) {
		return false;
	}
	rAtom = atom;
	return true;
}

bool SIRStringPool::decodeEntry( uint32_t iIndex, char *pOutput, size_t nCapacity, uint32_t& nWritten ) const noexcept
{
	if ( iIndex < m_nCookedNames ) {
		return decodeCooked( iIndex, pOutput, nCapacity, nWritten );
	}
	const SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iIndex - m_nCookedNames];
	if ( rEntry.eEncoding == SIRStringEncoding::EncodedExternal ) {
		if ( !rEntry.pExternal->pfnDecode( rEntry.pExternal, pOutput, nCapacity ) ) {
			return false;
		}
		nWritten = rEntry.nLength;
		return true;
	}
	if ( !rEntry.isEncoded() || !SIRStringWordCodec::tryDecode( rEntry.nWord, rEntry.eEncoding, rEntry.nLength, pOutput, nCapacity ) ) {
		return false;
	}
	nWritten = rEntry.nLength;
	return true;
}

uint32_t SIRStringPool::entryLength( uint32_t iIndex ) const noexcept
{
	return iIndex < m_nCookedNames ? m_pCooked[iIndex].nLength : m_pDynamicEntries[iIndex - m_nCookedNames].nLength;
}

uint32_t SIRStringPool::hotSlot( uint32_t iIndex ) const noexcept
{
	return iIndex < m_nCookedNames ? m_pCookedHot[iIndex].load( std::memory_order_acquire ) : m_pDynamicEntries[iIndex - m_nCookedNames].nHot;
}

void SIRStringPool::setHotSlot( uint32_t iIndex, uint32_t nSlot ) noexcept
{
	if ( iIndex < m_nCookedNames ) {
		m_pCookedHot[iIndex].store( nSlot, std::memory_order_release );
	} else {
		m_pDynamicEntries[iIndex - m_nCookedNames].nHot = nSlot;
	}
}

void SIRStringPool::clearHotAtom( uint32_t nId ) noexcept
{
	uint32_t iIndex = 0;
	if ( resolveIndex( SIRStringAtom( nId ), iIndex ) ) {
		setHotSlot( iIndex, 0 );
	}
}

bool SIRStringPool::tryFindOwned( SIRStringView view, SIRStringAtom& rAtom ) noexcept
{
	if ( !isInitialized() || ( !view.data() && view.size() ) ) {
		return false;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	const uint32_t nFound = findLocal( view.data(), view.size(), lookupHash( view.data(), view.size() ) );
	if ( nFound == 0 || !retainLocked( nFound - 1 ) ) {
		return false;
	}
	rAtom = makeAtom( nFound - 1 );
	return true;
}

const SIRStringExternalStorage *SIRStringPool::peekEncodedExternal( SIRStringAtom atom ) const noexcept
{
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t iIndex = 0;
	if ( !resolveIndex( atom, iIndex ) || iIndex < m_nCookedNames ) {
		return nullptr;
	}
	const SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iIndex - m_nCookedNames];
	return rEntry.eEncoding == SIRStringEncoding::EncodedExternal ? rEntry.pExternal : nullptr;
}

bool SIRStringPool::tryInternEncodedExternal( SIRStringView view, SIRStringExternalStorage& rStorage, SIRStringAtom& rAtom, bool& rAdopted ) noexcept
{
	rAdopted = false;
	if ( !isInitialized() || !rStorage.pfnDecode || !rStorage.pfnMatches ) {
		return false;
	}
	if ( !rStorage.pfnRelease || !acceptsAllocator( rStorage.pAllocator ) || !rStorage.pfnMatches( &rStorage, view ) ) {
		return false;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	const SIRStringAtom atom = internLocked( view.data(), view.size(), false, &rStorage, &rAdopted, SIRStringEncoding::EncodedExternal );
	if ( !atom ) {
		return false;
	}
	rAtom = atom;
	return true;
}

bool SIRStringPool::tryReadBytes( SIRStringAtom atom, uint32_t iOffset, char *pOutput, uint32_t nBytes ) const noexcept
{
	if ( !pOutput && nBytes ) {
		return false;
	}
	const SIRStringRegistryGuard guard( m_registryLock );
	uint32_t iIndex = 0;
	if ( !resolveIndex( atom, iIndex ) ) {
		return false;
	}
	const uint32_t nLength = entryLength( iIndex );
	if ( iOffset > nLength || nBytes > nLength - iOffset ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	if ( iIndex >= m_nCookedNames ) {
		const SIRStringPoolDynamicEntry& rEntry = m_pDynamicEntries[iIndex - m_nCookedNames];
		if ( !rEntry.isEncoded() ) {
			memcpy( pOutput, rEntry.getData( m_pDynamic ) + iOffset, nBytes );
			return true;
		}
		if ( rEntry.eEncoding == SIRStringEncoding::EncodedExternal && rEntry.pExternal->pfnRead ) {
			return rEntry.pExternal->pfnRead( rEntry.pExternal, iOffset, pOutput, nBytes );
		}
	} else if ( ( m_pCooked[iIndex].nFlags & 0xc000U ) == 0x8000U ) {
		memcpy( pOutput, m_pBlob + m_pCooked[iIndex].nOffset + iOffset, nBytes );
		return true;
	}
	char szDecoded[SIR_MAX_COOKED_TEXT_BYTES + 1];
	uint32_t nWritten = 0;
	if ( nLength >= sizeof( szDecoded ) || !decodeEntry( iIndex, szDecoded, sizeof( szDecoded ), nWritten ) ) {
		return false;
	}
	memcpy( pOutput, szDecoded + iOffset, nBytes );
	return true;
}
