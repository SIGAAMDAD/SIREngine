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

#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <atomic>
#include <Core/Memory/Allocators/SIRCompactBucketAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <new>
#include <cstring>
#include <Core/Platform/Shared/Threading/SIRScopedLock.h>

static thread_local uint8_t s_nBucketThreadMarker = 0;
static SIRMutex g_BucketRegistryMutex;
static SIRCompactBucketAllocator *g_pBucketRegisteredHead = nullptr;

// The hot TLS binding is trivial, so findSeat() never enters a dynamic
// thread_local initialization guard. The cold guard is touched only during
// attach(), preserving automatic retirement on thread exit.
struct SIRBucketBinding
{
	const SIRCompactBucketAllocator *pAllocator;
	uint32_t nSeat;
	uint32_t nGeneration;
};

static thread_local SIRBucketBinding s_BucketBinding = { nullptr, UINT32_MAX, 0 };

struct SIRBucketRetirementGuard
{
	bool bArmed;

	SIRBucketRetirementGuard( void )
		: bArmed( false )
	{
	}

	~SIRBucketRetirementGuard( void )
	{
		if ( bArmed && s_BucketBinding.pAllocator != nullptr ) {
			SIRCompactBucketAllocator::retireRegistered( const_cast<SIRCompactBucketAllocator *>( s_BucketBinding.pAllocator ) );
		}
	}
};

static thread_local SIRBucketRetirementGuard s_BucketRetirementGuard;

static uintptr_t bucketThreadToken( void )
{
	return reinterpret_cast<uintptr_t>( &s_nBucketThreadMarker );
}

SIRBucketSlab::SIRBucketSlab( void )
	: nClass( SIR_BUCKET_NONE ),
	  nFresh( 0 ),
	  nAccessGate( 0 ),
	  nSeat( SIR_BUCKET_NONE ),
	  nSeatGeneration( 0 ),
	  nLive( 0 ),
	  nFreeHead( SIR_BUCKET_NONE ),
	  nNeutralNext( SIR_BUCKET_NONE ),
	  nLastClass( SIR_BUCKET_NONE ),
	  nPartialNext( SIR_BUCKET_NONE ),
	  nPartialPrev( SIR_BUCKET_NONE ),
	  nEpoch( 0 ),
	  pStates( nullptr ),
	  pDirtyStateWords( nullptr ),
	  bInPartial( false ),
	  bCommitted( false ),
	  bWarmRetained( false )
{
}

SIRBucketDirectory::SIRBucketDirectory( void )
	: pDescriptor( nullptr ),
	  nReaders( 0 ),
	  nEpoch( 0 )
{
}

SIRBucketSlab *SIRCompactBucketAllocator::loadSlab( uint32_t nSlab ) const
{
	return m_pDirectory[nSlab].pDescriptor.load( std::memory_order_acquire );
}

SIRBucketInbox::SIRBucketInbox( void )
	: pDirtySlabWords( nullptr ),
	  pDirtyGroupWords( nullptr )
{
}

SIRBucketSeat::SIRBucketSeat( void )
	: nOwnerToken( 0 ),
	  nGeneration( 0 ),
	  nOrphan( 0 ),
	  nLive( 0 ),
	  nLiveOwner( 0 ),
	  nWarmRetained( 0 ),
	  nDeferredNeutral( SIR_BUCKET_NONE ),
	  pActive( nullptr ),
	  pPartialHead( nullptr ),
	  pActiveDescriptor( nullptr ),
	  pRemote( nullptr )
{
}

SIRCompactBucketAllocator::SIRCompactBucketAllocator( void )
	: m_pRegistryNext( nullptr ),
	  m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_pDirectory( nullptr ),
	  m_pSeats( nullptr ),
	  m_pRemoteInboxes( nullptr ),
	  m_nDirtySlabWordsPerSeat( 0 ),
	  m_nDirtyGroupsPerSeat( 0 ),
	  m_nClassCount( 0 ),
	  m_nMapCount( 0 ),
	  m_nMaxBytes( 0 ),
	  m_nAlignment( 0 ),
	  m_nSlabBytes( 0 ),
	  m_nSlabShift( 0 ),
	  m_nSlabCount( 0 ),
	  m_nMaximumSlots( 0 ),
	  m_nSeatCount( 0 ),
	  m_nWarmPerSeat( 0 ),
	  m_nNextDormant( 0 ),
	  m_nOrphanCount( 0 ),
	  m_nNeutralHead( SIR_BUCKET_NONE )
{
	std::memset( m_nClassStride, 0, sizeof( m_nClassStride ) );
	std::memset( m_nClassCapacity, 0, sizeof( m_nClassCapacity ) );
	std::memset( m_nClassInverse, 0, sizeof( m_nClassInverse ) );
	m_nAlignmentShift = 0;
	std::memset( m_nClassMap, 0, sizeof( m_nClassMap ) );
	SIRScopedLock<SIRMutex> guard( g_BucketRegistryMutex );
	m_pRegistryNext = g_pBucketRegisteredHead;
	g_pBucketRegisteredHead = this;
}

SIRCompactBucketAllocator::~SIRCompactBucketAllocator( void )
{
	SIRScopedLock<SIRMutex> guard( g_BucketRegistryMutex );
	SIRCompactBucketAllocator **ppNext = &g_pBucketRegisteredHead;
	while ( *ppNext != nullptr && *ppNext != this ) {
		ppNext = &( *ppNext )->m_pRegistryNext;
	}
	if ( *ppNext == this ) {
		*ppNext = m_pRegistryNext;
	}
	if ( s_BucketBinding.pAllocator == this ) {
		s_BucketBinding.pAllocator = nullptr;
	}
}

bool SIRCompactBucketAllocator::retireRegistered( SIRCompactBucketAllocator *pAllocator )
{
	SIRScopedLock<SIRMutex> guard( g_BucketRegistryMutex );
	for ( SIRCompactBucketAllocator *p = g_pBucketRegisteredHead; p != nullptr; p = p->m_pRegistryNext ) {
		if ( p == pAllocator ) {
			return p->retireThread();
		}
	}
	return false;
}

uint64_t SIRCompactBucketAllocator::getRequiredMetadataBytes( uint64_t nSegmentBytes, const SIRCompactBucketConfig& config )
{
	if ( !SIR_IS_POWER_OF_TWO( config.nSlabBytes ) || ( config.nAlignment != 8 && config.nAlignment != 16 ) || config.nMaximumSmallBytes == 0 ||
		 config.nMaximumSmallBytes > 2048 || config.nWorkerSeats == 0 || config.nClassProfile > 3 || nSegmentBytes == 0 ||
		 nSegmentBytes % config.nSlabBytes != 0 || nSegmentBytes / config.nSlabBytes > UINT32_MAX || config.nSlabBytes < 2048 ) {
		return 0;
	}
	const uint64_t nSlabs = nSegmentBytes / config.nSlabBytes;
	const uint64_t nSlots = config.nSlabBytes / config.nAlignment;
	const uint64_t nSeats = config.nWorkerSeats;
	const uint64_t nStateBytes = 8 + nSlots * sizeof( std::atomic<uint8_t> );
	const uint64_t nPayload = ( ( nStateBytes + 63 ) & ~63ull ) + ( ( nSlots + 63 ) / 64 ) * sizeof( std::atomic<uint64_t> );
	const uint64_t nBlockStride = ( nPayload + sizeof( SIRBucketStatePage * ) + 63 ) & ~63ull;
	// One recyclable state page (or large block) per active slab, plus
	// retained large blocks. Descriptor pages are packed and provisioned lazily.
	const uint64_t nPage = SIRVirtualMemory::getPageSize();
	if ( nPage < sizeof( SIRBucketSlab ) || nPage < 64 ) {
		return 0;
	}
	const uint64_t nLargeBlock = nBlockStride > nPage - 64 ? SIR_ALIGN_UP( nBlockStride, nPage ) : 0;
	const uint64_t nStatePerSlab = nPage + nLargeBlock;
	if ( nSlabs > UINT64_MAX / nStatePerSlab ) {
		return 0;
	}
	const uint64_t nStates = nSlabs * nStatePerSlab;
	const uint64_t nDescriptorsPerPage = nPage / sizeof( SIRBucketSlab );
	const uint64_t nDesc = ( ( nSlabs + nDescriptorsPerPage - 1 ) / nDescriptorsPerPage ) * nPage;
	const uint64_t nClasses = SIRFixedSlotStorage::bucketClassCount( config.nClassProfile );
	const uint64_t nHeadBytes = ( nClasses * ( 2 * sizeof( uint32_t ) + sizeof( SIRBucketSlab * ) ) + 63 ) & ~63ull;
	const uint64_t nSeatBytes = nSeats * ( sizeof( SIRBucketSeat ) + sizeof( SIRBucketInbox ) + nHeadBytes );
	const uint64_t nDirtyWords = ( nSlabs + 63 ) / 64;
	const uint64_t nQueuePerSeat = ( nDirtyWords + ( nDirtyWords + 63 ) / 64 ) * sizeof( std::atomic<uint64_t> );
	if ( nSeats > UINT64_MAX / nQueuePerSeat ) {
		return 0;
	}
	const uint64_t nQueueBytes = nSeats * nQueuePerSeat;
	const uint64_t nControllerBase = nSlabs * sizeof( SIRBucketDirectory ) + nSeatBytes + 6 * 64;
	if ( nQueueBytes > UINT64_MAX - nControllerBase - nPage ) {
		return 0;
	}
	const uint64_t nController = SIR_ALIGN_UP( nControllerBase + nQueueBytes, nPage );
	if ( nDesc > UINT64_MAX - nStates || nController > UINT64_MAX - nStates - nDesc ) {
		return 0;
	}
	return nController + nStates + nDesc;
}

bool SIRCompactBucketAllocator::init( SIRMemorySegment *pSegment, const SIRCompactBucketConfig& config )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || config.nSlabBytes < pSegment->getPageSize() || config.nSlabBytes % pSegment->getPageSize() != 0 ||
		 config.nSlabBytes < config.nMaximumSmallBytes || getRequiredMetadataBytes( pSegment->getReservedBytes(), config ) == 0 ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}
	SIRMemoryManager *pManager = pSegment->getManager();
	const uint32_t nSlabs = static_cast<uint32_t>( pSegment->getReservedBytes() / config.nSlabBytes );
	const uint32_t nMaximumSlots = config.nSlabBytes / config.nAlignment;
	const uint32_t nClassCount = SIRFixedSlotStorage::bucketClassCount( config.nClassProfile );
	const uint32_t nHeadStride = ( nClassCount * ( 2 * sizeof( uint32_t ) + sizeof( SIRBucketSlab * ) ) + 63 ) & ~63u;
	const uint32_t nDirtySlabWords = static_cast<uint32_t>( ( uint64_t( nSlabs ) + 63 ) / 64 );
	const uint32_t nDirtyGroups = ( nDirtySlabWords + 63 ) / 64;
	const uint64_t nSeatsOffset = SIR_ALIGN_UP( uint64_t( nSlabs ) * sizeof( SIRBucketDirectory ), 64ull );
	const uint64_t nInboxesOffset = SIR_ALIGN_UP( nSeatsOffset + uint64_t( config.nWorkerSeats ) * sizeof( SIRBucketSeat ), 64ull );
	const uint64_t nHeadsOffset = SIR_ALIGN_UP( nInboxesOffset + uint64_t( config.nWorkerSeats ) * sizeof( SIRBucketInbox ), 64ull );
	const uint64_t nDirtyOffset = nHeadsOffset + uint64_t( nHeadStride ) * config.nWorkerSeats;
	const uint64_t nGroupsOffset = nDirtyOffset + uint64_t( config.nWorkerSeats ) * nDirtySlabWords * sizeof( std::atomic<uint64_t> );
	const uint64_t nControllerBytes = nGroupsOffset + uint64_t( config.nWorkerSeats ) * nDirtyGroups * sizeof( std::atomic<uint64_t> );
	uint8_t *pStorage = static_cast<uint8_t *>( pManager->allocateRecyclableMetadata( nControllerBytes, pSegment->getDomain() ) );
	if ( pStorage == nullptr ) {
		return false;
	}
	SIRBucketDirectory *pDirectory = reinterpret_cast<SIRBucketDirectory *>( pStorage );
	SIRBucketSeat *pSeats = reinterpret_cast<SIRBucketSeat *>( pStorage + nSeatsOffset );
	SIRBucketInbox *pRemoteInboxes = reinterpret_cast<SIRBucketInbox *>( pStorage + nInboxesOffset );
	uint32_t *pClassHeads = reinterpret_cast<uint32_t *>( pStorage + nHeadsOffset );
	std::atomic<uint64_t> *pDirtySlabWords = reinterpret_cast<std::atomic<uint64_t> *>( pStorage + nDirtyOffset );
	std::atomic<uint64_t> *pDirtyGroupWords = reinterpret_cast<std::atomic<uint64_t> *>( pStorage + nGroupsOffset );
	m_nControllerBytes = nControllerBytes;
	for ( uint32_t i = 0; i < nSlabs; ++i ) {
		new ( pDirectory + i ) SIRBucketDirectory();
	}
	for ( uint32_t i = 0; i < config.nWorkerSeats; ++i ) {
		new ( pSeats + i ) SIRBucketSeat();
		pSeats[i].pActive = ( ( uint32_t * )( reinterpret_cast<uint8_t *>( pClassHeads ) + static_cast<uint64_t>( i ) * nHeadStride ) );
		pSeats[i].pPartialHead = pSeats[i].pActive + nClassCount;
		pSeats[i].pActiveDescriptor = ( ( SIRBucketSlab ** )( pSeats[i].pPartialHead + nClassCount ) );
		for ( uint32_t c = 0; c < nClassCount; ++c ) {
			pSeats[i].pActive[c] = SIR_BUCKET_NONE;
			pSeats[i].pPartialHead[c] = SIR_BUCKET_NONE;
			pSeats[i].pActiveDescriptor[c] = nullptr;
		}
		new ( pRemoteInboxes + i ) SIRBucketInbox();
		pRemoteInboxes[i].pDirtySlabWords = pDirtySlabWords + static_cast<uint64_t>( i ) * nDirtySlabWords;
		pRemoteInboxes[i].pDirtyGroupWords = pDirtyGroupWords + static_cast<uint64_t>( i ) * nDirtyGroups;
		for ( uint32_t w = 0; w < nDirtySlabWords; ++w ) {
			new ( pRemoteInboxes[i].pDirtySlabWords + w ) std::atomic<uint64_t>( 0 );
		}
		for ( uint32_t w = 0; w < nDirtyGroups; ++w ) {
			new ( pRemoteInboxes[i].pDirtyGroupWords + w ) std::atomic<uint64_t>( 0 );
		}
		pSeats[i].pRemote = pRemoteInboxes + i;
	}
	const uint32_t nCount = nClassCount;
	for ( uint32_t iClass = 0; iClass < nCount; ++iClass ) {
		m_nClassStride[iClass] = SIRFixedSlotStorage::bucketClassBytes( iClass, config.nClassProfile, config.nAlignment );
	}
	for ( uint32_t nClass = 0; nClass < nCount; ++nClass ) {
		m_nClassCapacity[nClass] = config.nSlabBytes / m_nClassStride[nClass];
		uint32_t nOdd = m_nClassStride[nClass];
		while ( ( nOdd & 1u ) == 0 ) {
			nOdd >>= 1;
		}
		m_nClassInverse[nClass] = SIRFixedSlotStorage::oddInverse32( nOdd );
	}
	m_nAlignmentShift = config.nAlignment == 8 ? 3u : 4u;
	const uint32_t nMapCount = SIR_ROUND_UP_MULTIPLE( config.nMaximumSmallBytes, config.nAlignment ) / config.nAlignment;
	for ( uint32_t i = 0; i < nMapCount; ++i ) {
		uint32_t nClass = 0;
		const uint32_t nBytes = ( i + 1 ) * config.nAlignment;
		while ( nClass + 1 < nCount && m_nClassStride[nClass] < nBytes ) {
			++nClass;
		}
		m_nClassMap[i] = static_cast<uint8_t>( nClass );
	}
	m_pDirectory = pDirectory;
	m_pSeats = pSeats;
	m_pRemoteInboxes = pRemoteInboxes;
	for ( uint32_t i = 0; i < 32; ++i ) {
		m_StatePools[i] = {};
	}
	// Group metadata blocks by rounded slot count, not payload class.
	// Large geometries share one recyclable backing pool.
	const uint64_t nPageBytes = pManager->getPageSize();
	for ( uint32_t nClass = 0; nClass < nClassCount; ++nClass ) {
		const uint32_t nSlots = m_nClassCapacity[nClass];
		uint32_t nTier = 0;
		uint64_t nTierSlots = 1;
		while ( nTierSlots < nSlots ) {
			++nTier;
			nTierSlots <<= 1;
		}
		uint64_t nDirtyOffset = ( 8 + nTierSlots + 63 ) & ~63ull;
		uint64_t nStride = ( nDirtyOffset + ( ( nTierSlots + 63 ) / 64 ) * 8 + sizeof( SIRBucketStatePage * ) + 63 ) & ~63ull;
		if ( nStride > nPageBytes - 64 ) {
			nTier = 31;
			nTierSlots = nMaximumSlots;
			nDirtyOffset = ( 8 + nTierSlots + 63 ) & ~63ull;
			nStride = ( nDirtyOffset + ( ( nTierSlots + 63 ) / 64 ) * 8 + sizeof( SIRBucketStatePage * ) + 63 ) & ~63ull;
		}
		SIRBucketStatePool& pool = m_StatePools[nTier];
		pool.nStride = static_cast<uint32_t>( nStride );
		pool.nDirtyOffset = static_cast<uint32_t>( nDirtyOffset );
		const uint64_t nSlotsPerPage = ( nPageBytes - 64 ) / nStride;
		pool.nSlotsPerPage = nTier == 31 ? 0 : static_cast<uint32_t>( nSlotsPerPage > 64 ? 64 : nSlotsPerPage );
		m_nClassStatePool[nClass] = static_cast<uint8_t>( nTier );
	}
	m_nDirtySlabWordsPerSeat = nDirtySlabWords;
	m_nDirtyGroupsPerSeat = nDirtyGroups;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_nClassCount = nCount;
	m_nMapCount = nMapCount;
	m_nMaxBytes = config.nMaximumSmallBytes;
	m_nAlignment = config.nAlignment;
	m_nSlabBytes = config.nSlabBytes;
	m_nSlabCount = nSlabs;
	m_nMaximumSlots = nMaximumSlots;
	m_nSeatCount = config.nWorkerSeats;
	m_nWarmPerSeat = config.nWarmSlabsPerSeat;
	if ( config.bRetainActiveClasses && m_nWarmPerSeat != 0 ) {
		m_nWarmPerSeat = nCount;
	}
	if ( m_nWarmPerSeat > nSlabs ) {
		m_nWarmPerSeat = nSlabs;
	}
	uint32_t nShift = 0;
	while ( ( 1u << nShift ) < m_nSlabBytes ) {
		++nShift;
	}
	m_nSlabShift = nShift;
	m_nReservedBytes = pSegment->getReservedBytes();
	m_nNextDormant.store( 0, std::memory_order_relaxed );
	m_nOrphanCount.store( 0, std::memory_order_relaxed );
	m_nPressureEpoch.store( 0, std::memory_order_relaxed );
	m_nNeutralHead = SIR_BUCKET_NONE;
	m_pSegment = pSegment;
	claim.retain();
	return true;
}

bool SIRCompactBucketAllocator::findSeat( uint32_t *pSeat ) const
{
	if ( m_pSegment == nullptr || s_BucketBinding.pAllocator != this || s_BucketBinding.nSeat >= m_nSeatCount ) {
		return false;
	}
	const SIRBucketSeat& seat = m_pSeats[s_BucketBinding.nSeat];
	if ( seat.nOwnerToken.load( std::memory_order_acquire ) != bucketThreadToken() ||
		 seat.nGeneration.load( std::memory_order_acquire ) != s_BucketBinding.nGeneration ) {
		return false;
	}
	*pSeat = s_BucketBinding.nSeat;
	return true;
}

bool SIRCompactBucketAllocator::attach( uint32_t *pSeat )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}
	uint32_t nSeat = 0;
	if ( findSeat( &nSeat ) ) {
		if ( pSeat != nullptr ) {
			*pSeat = nSeat;
		}
		return true;
	}
	if ( s_BucketBinding.pAllocator != nullptr && s_BucketBinding.pAllocator != this ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nSeatCount; ++i ) {
		if ( m_pSeats[i].nOrphan.load( std::memory_order_acquire ) != 0 ) {
			continue;
		}
		uintptr_t nExpected = 0;
		if ( !m_pSeats[i].nOwnerToken.compare_exchange_strong( nExpected, bucketThreadToken(), std::memory_order_acq_rel ) ) {
			continue;
		}
		const uint32_t nGeneration = m_pSeats[i].nGeneration.fetch_add( 1, std::memory_order_acq_rel ) + 1;
		m_pSeats[i].nLiveOwner = 0;
		m_pSeats[i].nWarmRetained = 0;
		m_pSeats[i].nPressureSeen = m_nPressureEpoch.load( std::memory_order_relaxed );
		for ( uint32_t c = 0; c < m_nClassCount; ++c ) {
			m_pSeats[i].pActiveDescriptor[c] = nullptr;
		}
		s_BucketBinding.pAllocator = this;
		s_BucketBinding.nSeat = i;
		s_BucketBinding.nGeneration = nGeneration;
		// This is the only hot-binding registration site. Its destructor
		// remains independent of the trivially initialized TLS binding.
		s_BucketRetirementGuard.bArmed = true;
		if ( pSeat != nullptr ) {
			*pSeat = i;
		}
		return true;
	}
	return false;
}

uint32_t SIRCompactBucketAllocator::getAttachedSeat( void ) const
{
	uint32_t nSeat = 0;
	return findSeat( &nSeat ) ? nSeat : SIR_BUCKET_NONE;
}

uint32_t SIRCompactBucketAllocator::getSlotCapacity( uint32_t nClass ) const
{
	return m_nClassCapacity[nClass];
}

bool SIRCompactBucketAllocator::claimLive( SIRBucketSlab& slab, uint32_t nSlot )
{
	// Free and remote publication claim the same live bit. A queued slot
	// remains absent from the owner's free list until its dirty bit drains.
	return slab.pStates[nSlot].exchange( 0, std::memory_order_acq_rel ) == 1;
}

void SIRCompactBucketAllocator::linkStatePage( SIRBucketStatePool& pool, SIRBucketStatePage *pPage )
{
	pPage->pPrev = nullptr;
	pPage->pNext = pool.pPartial;
	if ( pool.pPartial != nullptr ) {
		pool.pPartial->pPrev = pPage;
	}
	pool.pPartial = pPage;
}

void SIRCompactBucketAllocator::unlinkStatePage( SIRBucketStatePool& pool, SIRBucketStatePage *pPage )
{
	if ( pPage->pPrev != nullptr ) {
		pPage->pPrev->pNext = pPage->pNext;
	} else {
		pool.pPartial = pPage->pNext;
	}
	if ( pPage->pNext != nullptr ) {
		pPage->pNext->pPrev = pPage->pPrev;
	}
	pPage->pNext = nullptr;
	pPage->pPrev = nullptr;
}

std::atomic<uint64_t> *SIRCompactBucketAllocator::allocateStateBlock( uint32_t nClass )
{
	SIRBucketStatePool& pool = m_StatePools[m_nClassStatePool[nClass]];
	std::atomic<uint64_t> *pBlock = nullptr;
	if ( pool.nSlotsPerPage == 0 ) {
		pBlock = pool.pFreeBlocks;
		if ( pBlock != nullptr ) {
			pool.pFreeBlocks = reinterpret_cast<std::atomic<uint64_t> *>( static_cast<uintptr_t>( pBlock[0].load( std::memory_order_relaxed ) ) );
		} else {
			pBlock = static_cast<std::atomic<uint64_t> *>( m_pSegment->getManager()->allocateRecyclableMetadata( pool.nStride, m_pSegment->getDomain() ) );
		}
	} else {
		SIRBucketStatePage *pPage = pool.pPartial;
		if ( pPage == nullptr ) {
			void *pPageStorage = m_pSegment->getManager()->allocateRecyclableMetadataPage( m_pSegment->getDomain() );
			if ( pPageStorage == nullptr ) {
				return nullptr;
			}
			static_assert( sizeof( SIRBucketStatePage ) <= 64, "state page header" );
			pPage = new ( pPageStorage ) SIRBucketStatePage();
			pPage->pBase = static_cast<uint8_t *>( pPageStorage ) + 64;
			pPage->nSlots = pool.nSlotsPerPage;
			pPage->nUsed = 0;
			pPage->nFreeBits = pPage->nSlots == 64 ? UINT64_MAX : ( 1ull << pPage->nSlots ) - 1ull;
			linkStatePage( pool, pPage );
		}
#if defined( _MSC_VER )
		unsigned long nSlot = 0;
		_BitScanForward64( &nSlot, pPage->nFreeBits );
#else
		const uint32_t nSlot = static_cast<uint32_t>( __builtin_ctzll( pPage->nFreeBits ) );
#endif
		pPage->nFreeBits &= ~( 1ull << nSlot );
		++pPage->nUsed;
		if ( pPage->nFreeBits == 0 ) {
			unlinkStatePage( pool, pPage );
		}
		pBlock = reinterpret_cast<std::atomic<uint64_t> *>( pPage->pBase + uint64_t( nSlot ) * pool.nStride );
		SIRBucketStatePage **ppPage =
			reinterpret_cast<SIRBucketStatePage **>( reinterpret_cast<uint8_t *>( pBlock ) + pool.nStride - sizeof( SIRBucketStatePage * ) );
		*ppPage = pPage;
	}
	if ( pBlock == nullptr ) {
		return nullptr;
	}
	new ( pBlock ) std::atomic<uint64_t>( 0 );
	std::atomic<uint8_t> *pStates = reinterpret_cast<std::atomic<uint8_t> *>( reinterpret_cast<uint8_t *>( pBlock ) + 8 );
	const uint32_t nSlots = getSlotCapacity( nClass );
	for ( uint32_t i = 0; i < nSlots; ++i ) {
		new ( pStates + i ) std::atomic<uint8_t>( 0 );
	}
	std::atomic<uint64_t> *pDirty = reinterpret_cast<std::atomic<uint64_t> *>( reinterpret_cast<uint8_t *>( pBlock ) + pool.nDirtyOffset );
	for ( uint32_t i = 0; i < ( nSlots + 63 ) / 64; ++i ) {
		new ( pDirty + i ) std::atomic<uint64_t>( 0 );
	}
	return pBlock;
}

void SIRCompactBucketAllocator::releaseStateBlock( std::atomic<uint64_t> *pBlock, uint32_t nClass )
{
	if ( pBlock == nullptr ) {
		return;
	}
	SIRBucketStatePool& pool = m_StatePools[m_nClassStatePool[nClass]];
	if ( pool.nSlotsPerPage == 0 ) {
		pBlock[0].store( reinterpret_cast<uintptr_t>( pool.pFreeBlocks ), std::memory_order_relaxed );
		pool.pFreeBlocks = pBlock;
		return;
	}
	SIRBucketStatePage *pPage =
		*reinterpret_cast<SIRBucketStatePage **>( reinterpret_cast<uint8_t *>( pBlock ) + pool.nStride - sizeof( SIRBucketStatePage * ) );
	const uint32_t nSlot = static_cast<uint32_t>( ( reinterpret_cast<uint8_t *>( pBlock ) - pPage->pBase ) / pool.nStride );
	if ( pPage->nFreeBits == 0 ) {
		linkStatePage( pool, pPage );
	}
	pPage->nFreeBits |= 1ull << nSlot;
	--pPage->nUsed;
	if ( pPage->nUsed == 0 ) {
		unlinkStatePage( pool, pPage );
		if ( !m_pSegment->getManager()->releaseRecyclableMetadataPage( pPage, m_pSegment->getDomain() ) ) {
			linkStatePage( pool, pPage );
		}
	}
}

void SIRCompactBucketAllocator::linkPartial( uint32_t nSeat, uint32_t nClass, uint32_t nSlab )
{
	SIRBucketSlab& slab = ( *loadSlab( nSlab ) );
	if ( slab.bInPartial ) {
		return;
	}
	SIRBucketSeat& seat = m_pSeats[nSeat];
	slab.nPartialPrev = SIR_BUCKET_NONE;
	slab.nPartialNext = seat.pPartialHead[nClass];
	if ( slab.nPartialNext != SIR_BUCKET_NONE ) {
		( *loadSlab( slab.nPartialNext ) ).nPartialPrev = nSlab;
	}
	seat.pPartialHead[nClass] = nSlab;
	slab.bInPartial = true;
}

void SIRCompactBucketAllocator::unlinkPartial( uint32_t nSeat, uint32_t nClass, uint32_t nSlab )
{
	SIRBucketSlab& slab = ( *loadSlab( nSlab ) );
	if ( !slab.bInPartial ) {
		return;
	}
	SIRBucketSeat& seat = m_pSeats[nSeat];
	if ( slab.nPartialPrev == SIR_BUCKET_NONE ) {
		seat.pPartialHead[nClass] = slab.nPartialNext;
	} else {
		( *loadSlab( slab.nPartialPrev ) ).nPartialNext = slab.nPartialNext;
	}
	if ( slab.nPartialNext != SIR_BUCKET_NONE ) {
		( *loadSlab( slab.nPartialNext ) ).nPartialPrev = slab.nPartialPrev;
	}
	slab.nPartialPrev = SIR_BUCKET_NONE;
	slab.nPartialNext = SIR_BUCKET_NONE;
	slab.bInPartial = false;
}

// The top bit closes the slab to remote producers before state storage is
// recycled. An entering producer holds a reference until its queue publication
// is visible. The epoch check rejects a token resolved before slab reuse.
bool SIRCompactBucketAllocator::enterProducer( SIRBucketSlab& slab, uint32_t nEpoch ) const
{
	uint32_t nOld = slab.nAccessGate.load( std::memory_order_acquire );
	while ( ( nOld & SIR_BUCKET_RETIRED ) == 0 ) {
		if ( nOld == SIR_BUCKET_RETIRED - 1 ) {
			return false;
		}
		if ( slab.nAccessGate.compare_exchange_weak( nOld, nOld + 1, std::memory_order_acq_rel, std::memory_order_acquire ) ) {
			if ( slab.nEpoch.load( std::memory_order_acquire ) != nEpoch || slab.nClass.load( std::memory_order_acquire ) >= m_nClassCount ) {
				exitProducer( slab );
				return false;
			}
			return true;
		}
	}
	return false;
}

void SIRCompactBucketAllocator::exitProducer( SIRBucketSlab& slab )
{
	slab.nAccessGate.fetch_sub( 1, std::memory_order_release );
}

bool SIRCompactBucketAllocator::fillActive( uint32_t nSeat, uint32_t nClass )
{
	SIRBucketSeat& seat = m_pSeats[nSeat];
	retryNeutral( nSeat, 128 );
	// Remote returns are already claimed and published. Reclaim them before
	// committing an additional slab when the active class just ran out.
	SIRBucketInbox& inbox = *seat.pRemote;
	bool bHasRemote = false;
	for ( uint32_t i = 0; i < m_nDirtyGroupsPerSeat; ++i ) {
		bHasRemote |= inbox.pDirtyGroupWords[i].load( std::memory_order_acquire ) != 0;
	}
	if ( bHasRemote ) {
		const uint32_t nCurrent = seat.pActive[nClass];
		if ( nCurrent != SIR_BUCKET_NONE ) {
			drainDirtySlab( nSeat, nCurrent, 128 );
			if ( seat.pActive[nClass] == nCurrent && ( loadSlab( nCurrent )->nMagazineCount != 0 || loadSlab( nCurrent )->nFreeHead != SIR_BUCKET_NONE ) ) {
				return true;
			}
		}
		drainSeat( nSeat, 128 );
	}
	const uint32_t nActive = seat.pActive[nClass];
	if ( nActive != SIR_BUCKET_NONE ) {
		const SIRBucketSlab& active = *loadSlab( nActive );
		if ( active.nMagazineCount != 0 || active.nFreeHead != SIR_BUCKET_NONE ||
			 active.nFresh.load( std::memory_order_relaxed ) < getSlotCapacity( nClass ) ) {
			return true;
		}
	}
	if ( seat.pPartialHead[nClass] != SIR_BUCKET_NONE ) {
		const uint32_t nReused = seat.pPartialHead[nClass];
		unlinkPartial( nSeat, nClass, nReused );
		seat.pActive[nClass] = nReused;
		seat.pActiveDescriptor[nClass] = loadSlab( nReused );
		return true;
	}
	for ( uint32_t iAttempt = 0; iAttempt < 2; ++iAttempt ) {
		{
			SIRScopedLock<SIRMutex> guard( m_ColdMutex );
			uint32_t nSlab = SIR_BUCKET_NONE;
			if ( m_nNeutralHead != SIR_BUCKET_NONE ) {
				// Prefer a previously class-affine warm slab, looking through at
				// most eight neutral candidates so this remains bounded cold work.
				uint32_t nPrevious = SIR_BUCKET_NONE;
				uint32_t nCandidate = m_nNeutralHead;
				for ( uint32_t i = 0; i < 8 && nCandidate != SIR_BUCKET_NONE; ++i ) {
					if ( loadSlab( nCandidate )->nLastClass == nClass ) {
						break;
					}
					nPrevious = nCandidate;
					nCandidate = loadSlab( nCandidate )->nNeutralNext;
				}
				if ( nCandidate == SIR_BUCKET_NONE || loadSlab( nCandidate )->nLastClass != nClass ) {
					nCandidate = m_nNeutralHead;
					nPrevious = SIR_BUCKET_NONE;
				}
				nSlab = nCandidate;
				if ( nPrevious == SIR_BUCKET_NONE ) {
					m_nNeutralHead = loadSlab( nSlab )->nNeutralNext;
				} else {
					loadSlab( nPrevious )->nNeutralNext = loadSlab( nSlab )->nNeutralNext;
				}
			} else if ( m_nNextDormant.load( std::memory_order_relaxed ) < m_nSlabCount ) {
				nSlab = m_nNextDormant.fetch_add( 1, std::memory_order_release );
			}
			if ( nSlab != SIR_BUCKET_NONE ) {
				SIRBucketSlab *pDescriptor = loadSlab( nSlab );
				if ( pDescriptor == nullptr ) {
					const uint32_t nPerPage = static_cast<uint32_t>( m_pSegment->getPageSize() / sizeof( SIRBucketSlab ) );
					void *pStorage = nullptr;
					if ( nSlab % nPerPage == 0 ) {
						pStorage = m_pSegment->getManager()->allocateRecyclableMetadataPage( m_pSegment->getDomain() );
					} else {
						pStorage = loadSlab( nSlab - 1 ) + 1;
					}
					if ( pStorage == nullptr ) {
						// A newly selected dormant ID has not been exposed yet.
						m_nNextDormant.fetch_sub( 1, std::memory_order_relaxed );
						return false;
					}
					pDescriptor = new ( pStorage ) SIRBucketSlab();
					m_pDirectory[nSlab].pDescriptor.store( pDescriptor, std::memory_order_release );
				}
				SIRBucketSlab& slab = *pDescriptor;
				std::atomic<uint64_t> *pStateBlock = allocateStateBlock( nClass );
				if ( pStateBlock == nullptr ) {
					slab.nNeutralNext = m_nNeutralHead;
					m_nNeutralHead = nSlab;
					return false;
				}
				if ( !slab.bCommitted && !m_pSegment->commit( static_cast<uint64_t>( nSlab ) * m_nSlabBytes, m_nSlabBytes ) ) {
					releaseStateBlock( pStateBlock, nClass );
					slab.nNeutralNext = m_nNeutralHead;
					m_nNeutralHead = nSlab;
					return false;
				}
				slab.nAccessGate.store( SIR_BUCKET_RETIRED, std::memory_order_release );
				slab.pStates = reinterpret_cast<std::atomic<uint8_t> *>( reinterpret_cast<uint8_t *>( pStateBlock ) + 8 );
				slab.pDirtyStateWords =
					( ( std::atomic<uint64_t> * )( reinterpret_cast<uint8_t *>( pStateBlock ) + m_StatePools[m_nClassStatePool[nClass]].nDirtyOffset ) );
				slab.bCommitted = true;
				slab.nSeat.store( nSeat, std::memory_order_relaxed );
				slab.nSeatGeneration.store( seat.nGeneration.load( std::memory_order_relaxed ), std::memory_order_relaxed );
				slab.nLive = 0;
				slab.bWarmRetained = false;
				slab.nFresh.store( 0, std::memory_order_relaxed );
				slab.nFreeHead = SIR_BUCKET_NONE;
				slab.nMagazineCount = 0;
				slab.nNeutralNext = SIR_BUCKET_NONE;
				slab.nPartialNext = SIR_BUCKET_NONE;
				slab.nPartialPrev = SIR_BUCKET_NONE;
				slab.bInPartial = false;
				slab.nEpoch.fetch_add( 1, std::memory_order_release );
				slab.nClass.store( nClass, std::memory_order_release );
				slab.nAccessGate.store( 0, std::memory_order_release );
				seat.pActive[nClass] = nSlab;
				seat.pActiveDescriptor[nClass] = pDescriptor;
				return true;
			}
			if ( iAttempt != 0 ) {
				return false;
			}
			// Request donation while locked; perform donation after releasing the cold lock.
			seat.nPressureSeen = m_nPressureEpoch.fetch_add( 1, std::memory_order_release ) + 1;
		}
		donateWarm( nSeat, nClass );
	}
	return false;
}

void *SIRCompactBucketAllocator::alloc( uint32_t nBytes, uint32_t nAlignment )
{
	uint32_t nSeat = 0;
	if ( !findSeat( &nSeat ) || nBytes == 0 || nBytes > m_nMaxBytes || !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
		return nullptr;
	}
	return allocSeat( nSeat, nBytes );
}

void *SIRCompactBucketAllocator::allocAttached( uint32_t nBytes, uint32_t *pSeat )
{
	if ( !findSeat( pSeat ) ) {
		*pSeat = SIR_BUCKET_NONE;
		return nullptr;
	}
	return allocClass( *pSeat, m_nClassMap[( nBytes - 1 ) >> m_nAlignmentShift] );
}

void *SIRCompactBucketAllocator::allocSeat( uint32_t nSeat, uint32_t nBytes )
{
	return allocClass( nSeat, m_nClassMap[( nBytes - 1 ) >> m_nAlignmentShift] );
}

SIR_FORCEINLINE void *SIRCompactBucketAllocator::allocClass( uint32_t nSeat, uint32_t nClass )
{
	SIRBucketSeat& owner = m_pSeats[nSeat];
	uint32_t nSlab = owner.pActive[nClass];
	// Only the owning seat writes the active descriptor cache. Descriptor
	// storage is stable until shutdown; neutralization invalidates this slot.
	SIRBucketSlab *pDescriptor = owner.pActiveDescriptor[nClass];
	uint32_t nFresh = 0;
	if ( pDescriptor == nullptr || ( pDescriptor->nMagazineCount == 0 && pDescriptor->nFreeHead == SIR_BUCKET_NONE &&
									   ( nFresh = pDescriptor->nFresh.load( std::memory_order_relaxed ) ) >= getSlotCapacity( nClass ) ) ) {
		if ( !fillActive( nSeat, nClass ) ) {
			return nullptr;
		}
		nSlab = owner.pActive[nClass];
		pDescriptor = owner.pActiveDescriptor[nClass];
		nFresh = pDescriptor->nFresh.load( std::memory_order_relaxed );
	}
	SIRBucketSlab& slab = *pDescriptor;
	uint32_t nSlot = SIR_BUCKET_NONE;
	uint8_t *pSlab = m_pBase + static_cast<uint64_t>( nSlab ) * m_nSlabBytes;
	if ( slab.nMagazineCount != 0 ) {
		nSlot = slab.nMagazine[--slab.nMagazineCount];
	} else if ( slab.nFreeHead != SIR_BUCKET_NONE ) {
		nSlot = slab.nFreeHead;
		SIRFixedSlotStorage::pop( slab.nFreeHead, SIRFixedSlotStorage::address( pSlab, nSlot, m_nClassStride[nClass] ) );
		// Free slots have a single writer until they are republished.
		if ( slab.pStates[nSlot].load( std::memory_order_relaxed ) != 0 ) {
			slab.nFreeHead = nSlot;
			return nullptr;
		}
	} else {
		nSlot = nFresh;
		slab.nFresh.store( nSlot + 1, std::memory_order_release );
	}
	// A byte state avoids locked RMW against unrelated slots in a slab.
	slab.pStates[nSlot].store( 1, std::memory_order_release );
	SIRBucketSeat& seat = owner;
	if ( slab.bWarmRetained ) {
		// Only the owning seat can allocate or drain this slab.
		slab.bWarmRetained = false;
		--seat.nWarmRetained;
	}
	++slab.nLive;
	seat.nLive.store( ++seat.nLiveOwner, std::memory_order_relaxed );
	return SIRFixedSlotStorage::address( pSlab, nSlot, m_nClassStride[nClass] );
}

bool SIRCompactBucketAllocator::owns( const void *pMemory ) const
{
	if ( m_pSegment == nullptr || pMemory == nullptr ) {
		return false;
	}
	const uintptr_t nPointer = reinterpret_cast<uintptr_t>( pMemory );
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	return nPointer - nBase < m_nReservedBytes;
}

bool SIRCompactBucketAllocator::resolve( const void *pMemory, SIRSlotLocation *pLocation ) const
{
	if ( !owns( pMemory ) || pLocation == nullptr ) {
		return false;
	}
	const uint64_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase );
	const uint32_t nSlab = static_cast<uint32_t>( nOffset >> m_nSlabShift );
	SIRBucketSlab *pSlab = loadSlab( nSlab );
	if ( pSlab == nullptr ) {
		return false;
	}
	const uint32_t nEpoch = pSlab->nEpoch.load( std::memory_order_acquire );
	const uint32_t nClass = pSlab->nClass.load( std::memory_order_acquire );
	if ( nClass >= m_nClassCount ) {
		return false;
	}
	const uint32_t nInner = static_cast<uint32_t>( nOffset ) & ( m_nSlabBytes - 1 );
	const uint32_t nStride = m_nClassStride[nClass];
#if defined( _MSC_VER )
	unsigned long nShift = 0;
	_BitScanForward( &nShift, nStride );
#else
	const uint32_t nShift = static_cast<uint32_t>( __builtin_ctz( nStride ) );
#endif
	const uint32_t nSlot = SIRFixedSlotStorage::exactIndex32( nInner, m_nClassInverse[nClass], nShift );
	if ( nSlot >= pSlab->nFresh.load( std::memory_order_acquire ) ) {
		return false;
	}
	if ( pSlab->nEpoch.load( std::memory_order_acquire ) != nEpoch ) {
		return false;
	}
	*pLocation = { nSlab, nSlot, nClass, nEpoch, pSlab };
	return true;
}

uint32_t SIRCompactBucketAllocator::getMaximumBytes( void ) const
{
	return m_nMaxBytes;
}

uint32_t SIRCompactBucketAllocator::getMinimumAlignment( void ) const
{
	return m_nAlignment;
}

uint32_t SIRCompactBucketAllocator::getUsableSize( const void *pMemory ) const
{
	SIRSlotLocation loc{};
	if ( !resolve( pMemory, &loc ) || !enterProducer( *loc.pDescriptor, loc.nEpoch ) ) {
		return 0;
	}
	const uint32_t nBytes = loc.pDescriptor->pStates[loc.nSlot].load( std::memory_order_acquire ) == 1 ? m_nClassStride[loc.nClass] : 0;
	exitProducer( *loc.pDescriptor );
	return nBytes;
}

void SIRCompactBucketAllocator::makeNeutral( uint32_t nSlab )
{
	SIRBucketSlab& slab = *loadSlab( nSlab );
	if ( slab.nLive != 0 ) {
		return;
	}
	// Close the gate even if a producer is still exiting. No new producer
	// can enter, and the owner may retry retirement without spinning.
	const uint32_t nReaders = slab.nAccessGate.fetch_or( SIR_BUCKET_RETIRED, std::memory_order_acq_rel );
	if ( ( nReaders & SIR_BUCKET_RETIRED ) != 0 ) {
		return;
	}
	const uint32_t nSeat = slab.nSeat.load( std::memory_order_acquire );
	const uint32_t nClass = slab.nClass.load( std::memory_order_relaxed );
	SIRBucketSeat& seat = m_pSeats[nSeat];
	if ( seat.pActive[nClass] == nSlab ) {
		seat.pActive[nClass] = SIR_BUCKET_NONE;
		seat.pActiveDescriptor[nClass] = nullptr;
	}
	unlinkPartial( nSeat, nClass, nSlab );
	if ( slab.bWarmRetained ) {
		--seat.nWarmRetained;
		slab.bWarmRetained = false;
	}
	if ( nReaders != 0 ) {
		slab.nNeutralNext = seat.nDeferredNeutral;
		seat.nDeferredNeutral = nSlab;
		return;
	}
	completeNeutral( nSlab );
}

void SIRCompactBucketAllocator::completeNeutral( uint32_t nSlab )
{
	SIRBucketSlab& slab = *loadSlab( nSlab );
	const uint32_t nClass = slab.nClass.load( std::memory_order_relaxed );
	SIRScopedLock<SIRMutex> guard( m_ColdMutex );
	slab.nLastClass = nClass;
	slab.nClass.store( SIR_BUCKET_NONE, std::memory_order_release );
	releaseStateBlock( reinterpret_cast<std::atomic<uint64_t> *>( reinterpret_cast<uint8_t *>( slab.pStates ) - 8 ), nClass );
	slab.pStates = nullptr;
	slab.pDirtyStateWords = nullptr;
	slab.nSeat.store( SIR_BUCKET_NONE, std::memory_order_release );
	slab.nNeutralNext = m_nNeutralHead;
	m_nNeutralHead = nSlab;
}

void SIRCompactBucketAllocator::retryNeutral( uint32_t nSeat, uint32_t nMaximum )
{
	uint32_t *pLink = &m_pSeats[nSeat].nDeferredNeutral;
	while ( *pLink != SIR_BUCKET_NONE && nMaximum != 0 ) {
		--nMaximum;
		const uint32_t nSlab = *pLink;
		SIRBucketSlab& slab = *loadSlab( nSlab );
		if ( slab.nAccessGate.load( std::memory_order_acquire ) != SIR_BUCKET_RETIRED ) {
			pLink = &slab.nNeutralNext;
			continue;
		}
		*pLink = slab.nNeutralNext;
		completeNeutral( nSlab );
	}
}

void SIRCompactBucketAllocator::releaseSlot( SIRBucketSlab& slab, uint32_t nSlab, uint32_t nSlot )
{
	const uint32_t nClass = slab.nClass.load( std::memory_order_relaxed );
	uint8_t *pSlot = m_pBase + static_cast<uint64_t>( nSlab ) * m_nSlabBytes + nSlot * m_nClassStride[nClass];
	if ( slab.nMagazineCount < 8 ) {
		slab.nMagazine[slab.nMagazineCount++] = nSlot;
	} else {
		SIRFixedSlotStorage::push( slab.nFreeHead, pSlot, nSlot );
	}
	--slab.nLive;
	const uint32_t nOwnerSeat = slab.nSeat.load( std::memory_order_relaxed );
	if ( nOwnerSeat < m_nSeatCount ) {
		SIRBucketSeat& seat = m_pSeats[nOwnerSeat];
		if ( seat.nOrphan.load( std::memory_order_acquire ) != 0 ) {
			seat.nLive.fetch_sub( 1, std::memory_order_relaxed );
		} else {
			seat.nLive.store( --seat.nLiveOwner, std::memory_order_relaxed );
			if ( slab.nLive != 0 && seat.pActive[nClass] == nSlab ) {
				return;
			}
		}
	}
	if ( slab.nLive != 0 && ( slab.nMagazineCount != 0 || slab.nFreeHead != SIR_BUCKET_NONE ) ) {
		if ( nOwnerSeat < m_nSeatCount && nClass < m_nClassCount && m_pSeats[nOwnerSeat].pActive[nClass] != nSlab &&
			 m_pSeats[nOwnerSeat].nOrphan.load( std::memory_order_relaxed ) == 0 ) {
			linkPartial( nOwnerSeat, nClass, nSlab );
		}
	}
	if ( slab.nLive == 0 ) {
		const uint32_t nSeat = nOwnerSeat;
		// Retain a bounded number of recently emptied active slabs in the
		// owner's cache. The slot-state map remains valid and all slots are
		// marked free; a producer cannot have a pending free when nLive=0.
		if ( nSeat < m_nSeatCount && nClass < m_nClassCount && m_pSeats[nSeat].nOrphan.load( std::memory_order_acquire ) == 0 &&
			 m_pSeats[nSeat].pActive[nClass] == nSlab && m_pSeats[nSeat].nWarmRetained < m_nWarmPerSeat ) {
			slab.bWarmRetained = true;
			++m_pSeats[nSeat].nWarmRetained;
			return;
		}
		makeNeutral( nSlab );
	}
}

bool SIRCompactBucketAllocator::free( void *pMemory )
{
	if ( pMemory == nullptr ) {
		return true;
	}
	SIRSlotLocation loc{};
	if ( !resolve( pMemory, &loc ) ) {
		return false;
	}
	return freeResolved( pMemory, loc, getAttachedSeat() );
}

SIR_FORCEINLINE bool SIRCompactBucketAllocator::freeResolved( void *pMemory, const SIRSlotLocation& loc, uint32_t nSeat )
{
	SIRBucketSlab& slab = *loc.pDescriptor;
	if ( nSeat < m_nSeatCount && nSeat == slab.nSeat.load( std::memory_order_acquire ) &&
		 s_BucketBinding.nGeneration == slab.nSeatGeneration.load( std::memory_order_acquire ) ) {
		if ( slab.nEpoch.load( std::memory_order_acquire ) != loc.nEpoch || !claimLive( slab, loc.nSlot ) ) {
			return false;
		}
		SIRBucketSeat& owner = m_pSeats[nSeat];
		if ( slab.nLive > 1 && owner.pActiveDescriptor[loc.nClass] == &slab ) {
			if ( slab.nMagazineCount < 8 ) {
				slab.nMagazine[slab.nMagazineCount++] = loc.nSlot;
			} else {
				SIRFixedSlotStorage::push( slab.nFreeHead, pMemory, loc.nSlot );
			}
			--slab.nLive;
			owner.nLive.store( --owner.nLiveOwner, std::memory_order_relaxed );
			return true;
		}
		releaseSlot( slab, loc.nSlab, loc.nSlot );
		return true;
	}
	// Enter before accessing state. The access gate prevents state-block
	// retirement during publication, while owner-only nLive counts every
	// outstanding allocation until the remote return is drained.
	if ( !enterProducer( *loc.pDescriptor, loc.nEpoch ) ) {
		return false;
	}
	if ( !claimLive( slab, loc.nSlot ) ) {
		exitProducer( *loc.pDescriptor );
		return false;
	}
	const uint32_t nOwner = slab.nSeat.load( std::memory_order_acquire );
	if ( nOwner >= m_nSeatCount ) {
		// The slab must remain discoverable until an orphan worker reclaims it.
		exitProducer( *loc.pDescriptor );
		return true;
	}
	// Each bit represents one queued slot. Publish the slab on the first
	// dirty bit in this word; a concurrent exchange forces republication.
	const uint64_t nWordMask = SIRFixedSlotStorage::bitMask( loc.nSlot );
	const uint64_t nPreviouslyDirty = slab.pDirtyStateWords[loc.nSlot >> 6].fetch_or( nWordMask, std::memory_order_release );
	if ( nPreviouslyDirty == 0 ) {
		publishDirtySlab( nOwner, loc.nSlab );
	}
	exitProducer( *loc.pDescriptor );
	return true;
}

void SIRCompactBucketAllocator::publishDirtySlab( uint32_t nSeat, uint32_t nSlab )
{
	SIRBucketInbox& inbox = *m_pSeats[nSeat].pRemote;
	const uint32_t nWord = nSlab >> 6;
	if ( inbox.pDirtySlabWords[nWord].fetch_or( 1ull << ( nSlab & 63 ), std::memory_order_release ) == 0 ) {
		inbox.pDirtyGroupWords[nWord >> 6].fetch_or( 1ull << ( nWord & 63 ), std::memory_order_release );
	}
}

uint32_t SIRCompactBucketAllocator::drainDirtySlab( uint32_t nSeat, uint32_t nSlab, uint32_t nMaximum )
{
	SIRBucketSlab& slab = ( *loadSlab( nSlab ) );
	if ( slab.nSeat.load( std::memory_order_acquire ) != nSeat || slab.nClass.load( std::memory_order_acquire ) >= m_nClassCount ||
		 slab.pDirtyStateWords == nullptr ) {
		return 0;
	}
	uint32_t nDrained = 0;
	const uint32_t nClass = slab.nClass.load( std::memory_order_relaxed );
	const uint32_t nDirtyWords = ( getSlotCapacity( nClass ) + 63 ) / 64;
	for ( uint32_t i = 0; i < nDirtyWords; ++i ) {
		if ( slab.nClass.load( std::memory_order_acquire ) >= m_nClassCount || slab.pDirtyStateWords == nullptr ) {
			break;
		}
		uint64_t nDirty = slab.pDirtyStateWords[i].exchange( 0, std::memory_order_acq_rel );
		while ( nDirty != 0 ) {
#if defined( _MSC_VER )
			unsigned long nBit = 0;
			_BitScanForward64( &nBit, nDirty );
#else
			const uint32_t nBit = static_cast<uint32_t>( __builtin_ctzll( nDirty ) );
#endif
			nDirty &= nDirty - 1;
			const uint32_t nSlot = i * 64 + static_cast<uint32_t>( nBit );
			if ( slab.nClass.load( std::memory_order_acquire ) >= m_nClassCount ) {
				break;
			}
			if ( nSlot < slab.nFresh.load( std::memory_order_acquire ) ) {
				releaseSlot( slab, nSlab, nSlot );
				++nDrained;
				if ( nDrained == nMaximum ) {
					if ( nDirty != 0 && slab.pDirtyStateWords != nullptr ) {
						slab.pDirtyStateWords[i].fetch_or( nDirty, std::memory_order_release );
					}
					if ( slab.pDirtyStateWords != nullptr ) {
						publishDirtySlab( nSeat, nSlab );
					}
					return nDrained;
				}
			}
		}
	}
	return nDrained;
}

uint32_t SIRCompactBucketAllocator::drainSeat( uint32_t nSeat, uint32_t nMaximum )
{
	retryNeutral( nSeat, nMaximum );
	SIRBucketInbox& inbox = *m_pSeats[nSeat].pRemote;
	uint32_t nDrained = 0;
	for ( uint32_t group = 0; group < m_nDirtyGroupsPerSeat && nDrained < nMaximum; ++group ) {
		uint64_t nGroups = inbox.pDirtyGroupWords[group].exchange( 0, std::memory_order_acq_rel );
		while ( nGroups != 0 ) {
#if defined( _MSC_VER )
			unsigned long nBit = 0;
			_BitScanForward64( &nBit, nGroups );
#else
			const uint32_t nBit = static_cast<uint32_t>( __builtin_ctzll( nGroups ) );
#endif
			const uint64_t nMask = 1ull << nBit;
			nGroups &= ~nMask;
			const uint32_t nWord = group * 64 + static_cast<uint32_t>( nBit );
			if ( nWord >= m_nDirtySlabWordsPerSeat ) {
				continue;
			}
			uint64_t nSlabs = inbox.pDirtySlabWords[nWord].exchange( 0, std::memory_order_acq_rel );
			while ( nSlabs != 0 ) {
#if defined( _MSC_VER )
				unsigned long nSlabBit = 0;
				_BitScanForward64( &nSlabBit, nSlabs );
#else
				const uint32_t nSlabBit = static_cast<uint32_t>( __builtin_ctzll( nSlabs ) );
#endif
				const uint64_t nSlabMask = 1ull << nSlabBit;
				nSlabs &= ~nSlabMask;
				const uint32_t nSlab = nWord * 64 + static_cast<uint32_t>( nSlabBit );
				if ( nSlab < m_nSlabCount ) {
					nDrained += drainDirtySlab( nSeat, nSlab, nMaximum - nDrained );
				}
				if ( nDrained >= nMaximum ) {
					if ( nSlabs != 0 ) {
						inbox.pDirtySlabWords[nWord].fetch_or( nSlabs, std::memory_order_release );
						inbox.pDirtyGroupWords[group].fetch_or( nMask, std::memory_order_release );
					}
					if ( nGroups != 0 ) {
						inbox.pDirtyGroupWords[group].fetch_or( nGroups, std::memory_order_release );
					}
					return nDrained;
				}
			}
		}
	}
	return nDrained;
}

uint32_t SIRCompactBucketAllocator::donateWarm( uint32_t nSeat, uint32_t nExcludedClass )
{
	SIRBucketSeat& seat = m_pSeats[nSeat];
	if ( seat.nWarmRetained == 0 ) {
		return 0;
	}
	for ( uint32_t i = 0; i < m_nClassCount; ++i ) {
		if ( i == nExcludedClass ) {
			continue;
		}
		SIRBucketSlab *pSlab = seat.pActiveDescriptor[i];
		if ( pSlab != nullptr && pSlab->bWarmRetained && pSlab->nLive == 0 ) {
			makeNeutral( seat.pActive[i] );
			return 1;
		}
	}
	return 0;
}

uint32_t SIRCompactBucketAllocator::serviceSeatPressure( uint32_t nSeat )
{
	SIRBucketSeat& seat = m_pSeats[nSeat];
	const uint32_t nEpoch = m_nPressureEpoch.load( std::memory_order_acquire );
	if ( nEpoch == seat.nPressureSeen ) {
		return 0;
	}
	seat.nPressureSeen = nEpoch;
	return donateWarm( nSeat, SIR_BUCKET_NONE );
}

uint32_t SIRCompactBucketAllocator::servicePressure( void )
{
	uint32_t nSeat = 0;
	return findSeat( &nSeat ) ? serviceSeatPressure( nSeat ) : 0;
}

uint32_t SIRCompactBucketAllocator::servicePending( uint32_t nMaximum )
{
	uint32_t nSeat = 0;
	if ( nMaximum == 0 || !findSeat( &nSeat ) ) {
		return 0;
	}
	const uint32_t nDrained = drainSeat( nSeat, nMaximum );
	serviceSeatPressure( nSeat );
	return nDrained;
}

uint32_t SIRCompactBucketAllocator::drainRemote( void )
{
	return servicePending( UINT32_MAX );
}

bool SIRCompactBucketAllocator::detach( void )
{
	uint32_t nSeat = 0;
	if ( !findSeat( &nSeat ) ) {
		return false;
	}
	drainSeat( nSeat );
	if ( m_pSeats[nSeat].nLive.load( std::memory_order_acquire ) != 0 ) {
		return false;
	}
	for ( uint32_t c = 0; c < m_nClassCount; ++c ) {
		const uint32_t nSlab = m_pSeats[nSeat].pActive[c];
		if ( nSlab != SIR_BUCKET_NONE && ( *loadSlab( nSlab ) ).bWarmRetained ) {
			makeNeutral( nSlab );
		}
		m_pSeats[nSeat].pActive[c] = SIR_BUCKET_NONE;
		m_pSeats[nSeat].pActiveDescriptor[c] = nullptr;
	}
	retryNeutral( nSeat, UINT32_MAX );
	if ( m_pSeats[nSeat].nDeferredNeutral != SIR_BUCKET_NONE ) {
		return false;
	}
	m_pSeats[nSeat].nOwnerToken.store( 0, std::memory_order_release );
	s_BucketBinding = { nullptr, UINT32_MAX, 0 };
	return true;
}

bool SIRCompactBucketAllocator::retireThread( void )
{
	uint32_t nSeat = 0;
	if ( !findSeat( &nSeat ) ) {
		return false;
	}
	drainSeat( nSeat );
	// nLive tracks all slots owned by a seat, including remotely queued
	// objects. It provides an exact retirement predicate without scanning
	// every activated slab under m_ColdMutex.
	const bool bHasLive = m_pSeats[nSeat].nLive.load( std::memory_order_acquire ) != 0;
	// Release empty active slabs before letting another worker claim this
	// seat. No other worker is allowed to mutate this seat while attached.
	for ( uint32_t c = 0; c < m_nClassCount; ++c ) {
		const uint32_t nSlab = m_pSeats[nSeat].pActive[c];
		if ( nSlab != SIR_BUCKET_NONE && ( *loadSlab( nSlab ) ).nLive == 0 ) {
			makeNeutral( nSlab );
		}
	}
	for ( uint32_t c = 0; c < m_nClassCount; ++c ) {
		m_pSeats[nSeat].pActive[c] = SIR_BUCKET_NONE;
		m_pSeats[nSeat].pActiveDescriptor[c] = nullptr;
	}
	retryNeutral( nSeat, UINT32_MAX );
	if ( bHasLive || m_pSeats[nSeat].nDeferredNeutral != SIR_BUCKET_NONE ) {
		m_pSeats[nSeat].nOrphan.store( 1, std::memory_order_release );
		m_nOrphanCount.fetch_add( 1, std::memory_order_release );
	}
	m_pSeats[nSeat].nOwnerToken.store( 0, std::memory_order_release );
	s_BucketBinding = { nullptr, UINT32_MAX, 0 };
	return true;
}

uint32_t SIRCompactBucketAllocator::serviceOrphans( uint32_t nMaximum )
{
	if ( m_pSegment == nullptr || nMaximum == 0 ) {
		return 0;
	}
	SIRScopedLock<SIRMutex> orphanGuard( m_OrphanMutex );
	uint32_t nDrained = 0;
	for ( uint32_t nSeat = 0; nSeat < m_nSeatCount && nDrained < nMaximum; ++nSeat ) {
		if ( m_pSeats[nSeat].nOrphan.load( std::memory_order_acquire ) == 0 || m_pSeats[nSeat].nOwnerToken.load( std::memory_order_acquire ) != 0 ) {
			continue;
		}
		nDrained += drainSeat( nSeat, nMaximum - nDrained );
		if ( m_pSeats[nSeat].nLive.load( std::memory_order_acquire ) == 0 && m_pSeats[nSeat].nDeferredNeutral == SIR_BUCKET_NONE ) {
			m_pSeats[nSeat].nOrphan.store( 0, std::memory_order_release );
			m_nOrphanCount.fetch_sub( 1, std::memory_order_release );
		}
	}
	return nDrained;
}

bool SIRCompactBucketAllocator::hasPendingOrphans( void ) const
{
	return m_nOrphanCount.load( std::memory_order_acquire ) != 0;
}

uint64_t SIRCompactBucketAllocator::trimEmptySlabs( uint32_t nMaximumWarm )
{
	if ( getAttachedSeat() == SIR_BUCKET_NONE ) {
		return 0;
	}
	const uint32_t nSeat = getAttachedSeat();
	// Cold trim must be able to reclaim active warm slabs as well as neutral
	// slabs. Iterate before taking the cold mutex because makeNeutral locks it.
	if ( nMaximumWarm == 0 && nSeat < m_nSeatCount ) {
		for ( uint32_t c = 0; c < m_nClassCount; ++c ) {
			const uint32_t nSlab = m_pSeats[nSeat].pActive[c];
			if ( nSlab != SIR_BUCKET_NONE && ( *loadSlab( nSlab ) ).bWarmRetained ) {
				makeNeutral( nSlab );
			}
		}
	}
	SIRScopedLock<SIRMutex> guard( m_ColdMutex );
	uint32_t nWarm = 0;
	uint64_t nReleased = 0;
	for ( uint32_t i = m_nNeutralHead; i != SIR_BUCKET_NONE; i = ( *loadSlab( i ) ).nNeutralNext ) {
		SIRBucketSlab& slab = ( *loadSlab( i ) );
		if ( !slab.bCommitted ) {
			continue;
		}
		if ( ++nWarm <= nMaximumWarm ) {
			continue;
		}
		if ( m_pSegment->decommit( static_cast<uint64_t>( i ) * m_nSlabBytes, m_nSlabBytes ) ) {
			slab.bCommitted = false;
			nReleased += m_nSlabBytes;
		}
	}
	return nReleased;
}

uint64_t SIRCompactBucketAllocator::trimIdle( void )
{
	const uint64_t nWarm = static_cast<uint64_t>( m_nWarmPerSeat ) * m_nSeatCount;
	return trimEmptySlabs( nWarm > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>( nWarm ) );
}

uint64_t SIRCompactBucketAllocator::getLiveCount( void ) const
{
	if ( m_pSeats == nullptr ) {
		return 0;
	}
	uint64_t nTotal = 0;
	for ( uint32_t i = 0; i < m_nSeatCount; ++i ) {
		nTotal += m_pSeats[i].nLive.load( std::memory_order_acquire );
	}
	return nTotal;
}

bool SIRCompactBucketAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr ) {
		return true;
	}
	serviceOrphans( UINT32_MAX );
	if ( getLiveCount() != 0 || hasPendingOrphans() ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nSeatCount; ++i ) {
		if ( m_pSeats[i].nOwnerToken.load( std::memory_order_acquire ) != 0 ) {
			return false;
		}
	}
	// Shutdown is quiescent: no producers, attached owners or pending frees.
	const uint32_t nProvisioned = m_nNextDormant.load( std::memory_order_relaxed );
	for ( uint32_t i = 0; i < nProvisioned; ++i ) {
		const SIRBucketSlab *pSlab = loadSlab( i );
		if ( pSlab != nullptr && pSlab->pStates != nullptr ) {
			return false;
		}
	}
	if ( !m_pSegment->decommit( 0, m_pSegment->getReservedBytes() ) ) {
		return false;
	}
	SIRMemoryManager *pManager = m_pSegment->getManager();
	const SIRMemoryDomain eDomain = m_pSegment->getDomain();
	for ( uint32_t i = 0; i < 32; ++i ) {
		SIRBucketStatePool& pool = m_StatePools[i];
		while ( pool.pFreeBlocks != nullptr ) {
			std::atomic<uint64_t> *pBlock = pool.pFreeBlocks;
			std::atomic<uint64_t> *pNext = reinterpret_cast<std::atomic<uint64_t> *>( static_cast<uintptr_t>( pBlock[0].load( std::memory_order_relaxed ) ) );
			if ( !pManager->releaseRecyclableMetadata( pBlock, pool.nStride, eDomain ) ) {
				return false;
			}
			pool.pFreeBlocks = pNext;
		}
		while ( pool.pPartial != nullptr ) {
			SIRBucketStatePage *pPage = pool.pPartial;
			if ( pPage->nUsed != 0 ) {
				return false;
			}
			unlinkStatePage( pool, pPage );
			if ( !pManager->releaseRecyclableMetadataPage( pPage, eDomain ) ) {
				linkStatePage( pool, pPage );
				return false;
			}
		}
	}
	const uint32_t nPerPage = static_cast<uint32_t>( m_pSegment->getPageSize() / sizeof( SIRBucketSlab ) );
	for ( uint32_t i = 0; i < nProvisioned; ) {
		SIRBucketSlab *pPage = loadSlab( i );
		const uint32_t nCount = nProvisioned - i < nPerPage ? nProvisioned - i : nPerPage;
		if ( pPage != nullptr && !pManager->releaseRecyclableMetadataPage( pPage, eDomain ) ) {
			return false;
		}
		for ( uint32_t j = 0; j < nCount; ++j ) {
			m_pDirectory[i + j].pDescriptor.store( nullptr, std::memory_order_relaxed );
		}
		i += nCount;
	}
	if ( !pManager->releaseRecyclableMetadata( m_pDirectory, m_nControllerBytes, eDomain ) ) {
		return false;
	}
	m_pDirectory = nullptr;
	m_pSeats = nullptr;
	m_pRemoteInboxes = nullptr;
	m_nSeatCount = 0;
	m_nControllerBytes = 0;
	m_nNextDormant.store( 0, std::memory_order_relaxed );
	m_nNeutralHead = SIR_BUCKET_NONE;
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_pBase = nullptr;
	return true;
}

uint32_t SIRCompactBucketAllocator::freeMany( void *const *ppMemory, uint32_t nCount )
{
	if ( ppMemory == nullptr ) {
		return 0;
	}
	uint32_t nFreed = 0;
	uint32_t i = 0;
	const uint32_t nSeat = getAttachedSeat();
	while ( i < nCount ) {
		SIRSlotLocation loc{};
		if ( ppMemory[i] == nullptr || !resolve( ppMemory[i], &loc ) ) {
			nFreed += ppMemory[i++] == nullptr;
			continue;
		}
		SIRBucketSlab& slab = *loc.pDescriptor;
		if ( nSeat < m_nSeatCount && nSeat == slab.nSeat.load( std::memory_order_acquire ) ) {
			nFreed += freeResolved( ppMemory[i++], loc, nSeat );
			continue;
		}
		if ( !enterProducer( slab, loc.nEpoch ) ) {
			++i;
			continue;
		}
		const uint32_t nOwner = slab.nSeat.load( std::memory_order_acquire );
		const uint32_t nWord = loc.nSlot >> 6;
		uint64_t nDirty = 0;
		do {
			if ( claimLive( slab, loc.nSlot ) ) {
				nDirty |= SIRFixedSlotStorage::bitMask( loc.nSlot );
				++nFreed;
			}
			++i;
			SIRSlotLocation next{};
			if ( i == nCount || !resolve( ppMemory[i], &next ) || next.pDescriptor != &slab ) {
				break;
			}
			if ( next.nEpoch != loc.nEpoch || ( next.nSlot >> 6 ) != nWord ) {
				break;
			}
			loc = next;
		} while ( true );
		if ( nDirty != 0 && nOwner < m_nSeatCount ) {
			if ( slab.pDirtyStateWords[nWord].fetch_or( nDirty, std::memory_order_release ) == 0 ) {
				publishDirtySlab( nOwner, loc.nSlab );
			}
		}
		exitProducer( slab );
	}
	return nFreed;
}

uint32_t SIRCompactBucketAllocator::allocMany( void **ppMemory, uint32_t nCount, uint32_t nBytes, uint32_t nAlignment )
{
	uint32_t nSeat = 0;
	if ( ppMemory == nullptr || nBytes == 0 || nBytes > m_nMaxBytes ) {
		return 0;
	}
	if ( !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) || !findSeat( &nSeat ) ) {
		return 0;
	}
	const uint32_t nClass = m_nClassMap[( nBytes - 1 ) >> m_nAlignmentShift];
	const uint32_t nCapacity = getSlotCapacity( nClass );
	const uint32_t nStride = m_nClassStride[nClass];
	SIRBucketSeat& owner = m_pSeats[nSeat];
	uint32_t nAllocated = 0;
	while ( nAllocated < nCount ) {
		SIRBucketSlab *pDescriptor = owner.pActiveDescriptor[nClass];
		if ( pDescriptor == nullptr || ( pDescriptor->nMagazineCount == 0 && pDescriptor->nFreeHead == SIR_BUCKET_NONE &&
										   pDescriptor->nFresh.load( std::memory_order_relaxed ) >= nCapacity ) ) {
			if ( !fillActive( nSeat, nClass ) ) {
				break;
			}
			pDescriptor = owner.pActiveDescriptor[nClass];
		}
		SIRBucketSlab& slab = *pDescriptor;
		uint8_t *pSlab = m_pBase + static_cast<uint64_t>( owner.pActive[nClass] ) * m_nSlabBytes;
		const uint32_t nBefore = nAllocated;
		bool bInvalid = false;
		while ( nAllocated < nCount && slab.nMagazineCount != 0 ) {
			const uint32_t nSlot = slab.nMagazine[--slab.nMagazineCount];
			slab.pStates[nSlot].store( 1, std::memory_order_release );
			ppMemory[nAllocated++] = pSlab + nSlot * nStride;
		}
		while ( nAllocated < nCount && slab.nFreeHead != SIR_BUCKET_NONE ) {
			const uint32_t nSlot = slab.nFreeHead;
			uint8_t *pSlot = pSlab + nSlot * nStride;
			SIRFixedSlotStorage::pop( slab.nFreeHead, pSlot );
			if ( slab.pStates[nSlot].load( std::memory_order_relaxed ) != 0 ) {
				slab.nFreeHead = nSlot;
				bInvalid = true;
				break;
			}
			slab.pStates[nSlot].store( 1, std::memory_order_release );
			ppMemory[nAllocated++] = pSlot;
		}
		if ( !bInvalid ) {
			const uint32_t nFresh = slab.nFresh.load( std::memory_order_relaxed );
			const uint32_t nAvailable = nCapacity - nFresh;
			const uint32_t nRemaining = nCount - nAllocated;
			const uint32_t nTake = nAvailable < nRemaining ? nAvailable : nRemaining;
			if ( nTake != 0 ) {
				// The release publication bounds resolve() before the new states
				// become live. Pointers are not exposed to callers until return.
				slab.nFresh.store( nFresh + nTake, std::memory_order_release );
				uint8_t *pSlot = pSlab + nFresh * nStride;
				for ( uint32_t i = 0; i < nTake; ++i ) {
					slab.pStates[nFresh + i].store( 1, std::memory_order_release );
					ppMemory[nAllocated++] = pSlot;
					pSlot += nStride;
				}
			}
		}
		const uint32_t nAdded = nAllocated - nBefore;
		if ( nAdded != 0 ) {
			if ( slab.bWarmRetained ) {
				slab.bWarmRetained = false;
				--owner.nWarmRetained;
			}
			slab.nLive += nAdded;
			owner.nLiveOwner += nAdded;
			owner.nLive.store( owner.nLiveOwner, std::memory_order_relaxed );
		}
		if ( bInvalid || nAdded == 0 ) {
			break;
		}
	}
	return nAllocated;
}
