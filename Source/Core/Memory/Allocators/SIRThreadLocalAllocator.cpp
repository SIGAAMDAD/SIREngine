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

#include <atomic>
#include <Core/Memory/Allocators/SIRThreadLocalAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Platform/Shared/Threading/SIRThread.h>
#include <new>
#include <cstring>

struct SIRRemoteFreeLink
{
	void *pNext;
	SIRRemoteFree Entry;
};

static_assert( sizeof( SIRRemoteFreeLink ) <= 16, "Remote return fits the smallest coarse class" );

struct SIRThreadSeatBinding
{
	SIRThreadLocalAllocator *pAllocator;
	void *pSeat;
	uint64_t nOwner;
	uint32_t nSeat;
	uint32_t nGeneration;
};

static std::atomic<uint64_t> g_nNextThreadOwner{ 1 };
static thread_local SIRThreadSeatBinding s_ThreadSeat = { nullptr, nullptr, 0, UINT32_MAX, 0 };
static thread_local uint64_t s_nLocalOwner = 0;

static uint64_t sirGetCurrentThreadOwner( void )
{
	if ( s_nLocalOwner == 0 ) {
		s_nLocalOwner = g_nNextThreadOwner.fetch_add( 1, std::memory_order_relaxed );
	}
	return s_nLocalOwner;
}

SIRSeat::SIRSeat( void )
	: pSegments{},
	  pSlotClaims{},
	  nState( 0 ),
	  nGeneration( 1 ),
	  nOwnerThread( 0 ),
	  nLiveBytes( 0 ),
	  nAllocations( 0 ),
	  nAllocationFailures( 0 ),
	  nInitialized( 0 )
{
}

SIRThreadLocalAllocator::SIRThreadLocalAllocator( void )
	: m_pManager( nullptr ),
	  m_pSeats( nullptr ),
	  m_nSeatCount( 0 ),
	  m_nInboxCapacity( 0 ),
	  m_nAlignment( 16 ),
	  m_nRemoteAccepted( 0 ),
	  m_nRemoteRejected( 0 ),
	  m_nRemoteDrained( 0 )
{
}

void SIRThreadLocalAllocator::lockInbox( SIRRemoteInbox& inbox )
{
	uint32_t nSpins = 0;
	while ( inbox.Lock.exchange( true, std::memory_order_acquire ) ) {
		while ( inbox.Lock.load( std::memory_order_relaxed ) ) {
			SIRThread::cpuRelax();
			if ( ++nSpins == 1024 ) {
				SIRThread::yieldThread();
				nSpins = 0;
			}
		}
	}
}

void SIRThreadLocalAllocator::unlockInbox( SIRRemoteInbox& inbox )
{
	inbox.Lock.store( false, std::memory_order_release );
}

bool SIRThreadLocalAllocator::init( SIRMemoryManager *pManager,
	SIRMemorySegment *const *ppSegments,
	uint32_t nSeats,
	uint32_t nInboxCapacity,
	uint64_t nSlabBytes,
	uint32_t nAlignment )
{
	return initInternal( pManager, ppSegments, nSeats, nInboxCapacity, nSlabBytes, nAlignment, nullptr );
}

bool SIRThreadLocalAllocator::initLazyClaims( SIRMemorySegment *pClaimSegment,
	SIRMemorySegment *const *ppSegments,
	uint32_t nSeats,
	uint32_t nInboxCapacity,
	uint64_t nSlabBytes,
	uint32_t nAlignment )
{
	if ( pClaimSegment == nullptr || pClaimSegment->getCommittedBytes() != 0 ) {
		return false;
	}
	return initInternal( pClaimSegment->getManager(), ppSegments, nSeats, nInboxCapacity, nSlabBytes, nAlignment, pClaimSegment );
}

bool SIRThreadLocalAllocator::initInternal( SIRMemoryManager *pManager,
	SIRMemorySegment *const *ppSegments,
	uint32_t nSeats,
	uint32_t nInboxCapacity,
	uint64_t nSlabBytes,
	uint32_t nAlignment,
	SIRMemorySegment *pClaimSegment )
{
	if ( m_pManager != nullptr || pManager == nullptr || ppSegments == nullptr || nSeats == 0 || nInboxCapacity == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ||
		 nAlignment > 32 || nSeats > UINT32_MAX / SIR_CLASSES || m_nGenerationSeed == 0 ) {
		return false;
	}
	for ( uint32_t i = 0; i < nSeats * SIR_CLASSES; ++i ) {
		if ( ppSegments[i] == nullptr || ppSegments[i] == pClaimSegment || ppSegments[i]->getManager() != pManager ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			if ( ppSegments[i] == ppSegments[j] ) {
				return false;
			}
		}
		const uint32_t nBytes = SIRSizeClassAllocator::getClassBytes( i % SIR_CLASSES );
		if ( SIRSlabAllocator::getRequiredMetadataBytes( ppSegments[i]->getReservedBytes(), nSlabBytes, nBytes, nAlignment ) == 0 ) {
			return false;
		}
	}
	const uint64_t nPageBytes = pManager->getPageSize();
	uint64_t nClaimBytes = 0;
	if ( pClaimSegment != nullptr ) {
		if ( nPageBytes == 0 || nPageBytes > UINT32_MAX || sizeof( std::atomic<uint8_t> ) != 1 ) {
			return false;
		}
		for ( uint32_t i = 0; i < nSeats * SIR_CLASSES; ++i ) {
			const uint32_t nStride = SIR_ALIGN_UP( SIRSizeClassAllocator::getClassBytes( i % SIR_CLASSES ), nAlignment );
			const uint64_t nSlots = ( ppSegments[i]->getReservedBytes() / nSlabBytes ) * ( nSlabBytes / nStride );
			const uint64_t nRange = ( nSlots + nPageBytes - 1 ) & ~( nPageBytes - 1 );
			if ( nRange > UINT32_MAX || nRange > pClaimSegment->getReservedBytes() - nClaimBytes ) {
				return false;
			}
			nClaimBytes += nRange;
		}
	}
	SIRSegmentOwnershipClaim claim( pClaimSegment, this );
	if ( pClaimSegment != nullptr && !claim ) {
		return false;
	}
	SIRClaimRange *pRanges = nullptr;
	if ( pClaimSegment != nullptr ) {
		pRanges = static_cast<SIRClaimRange *>(
			pManager->allocateRecyclableMetadata( uint64_t( nSeats ) * SIR_CLASSES * sizeof( SIRClaimRange ), pClaimSegment->getDomain() ) );
		if ( pRanges == nullptr ) {
			return false;
		}
	}
	uint64_t nClaimOffset = 0;
	const uint64_t nSeatsBytes = static_cast<uint64_t>( nSeats ) * sizeof( SIRSeat );
	// Intrusive remote records require no separate queue storage.
	void *pSeats = pManager->allocateRecyclableMetadata( nSeatsBytes, ppSegments[0]->getDomain() );
	if ( pSeats == nullptr ) {
		if ( pRanges != nullptr ) {
			pManager->releaseRecyclableMetadata( pRanges, uint64_t( nSeats ) * SIR_CLASSES * sizeof( SIRClaimRange ), pClaimSegment->getDomain() );
		}
		return false;
	}
	SIRSeat *pArray = static_cast<SIRSeat *>( pSeats );
	m_pManager = pManager;
	m_pSeats = pArray;
	m_pControllerSegment = ppSegments[0];
	m_nControllerSeats = nSeats;
	m_pClaimSegment = pClaimSegment;
	m_pClaimRanges = pRanges;
	for ( uint32_t i = 0; i < nSeats; ++i ) {
		new ( pArray + i ) SIRSeat();
		++m_nSeatCount;
		SIRSeat& seat = pArray[i];
		seat.nGeneration.store( m_nGenerationSeed, std::memory_order_relaxed );
		for ( uint32_t c = 0; c < SIR_CLASSES; ++c ) {
			SIRMemorySegment *pSegment = ppSegments[i * SIR_CLASSES + c];
			seat.pSegments[c] = pSegment;
			if ( !seat.Classes[c].initInternal( pSegment, SIRSizeClassAllocator::getClassBytes( c ), nAlignment, nSlabBytes, false ) ) {
				releaseStorage();
				return false;
			}
			++seat.nInitialized;
			const uint64_t nCapacity = seat.Classes[c].getSlotIndexCapacity();
			if ( nCapacity == 0 || nCapacity > UINT64_MAX / sizeof( std::atomic<uint8_t> ) ) {
				releaseStorage();
				return false;
			}
			if ( pRanges != nullptr ) {
				SIRClaimRange *pRange = new ( pRanges + i * SIR_CLASSES + c ) SIRClaimRange();
				pRange->nOffset = nClaimOffset;
				seat.pSlotClaims[c] = reinterpret_cast<std::atomic<uint8_t> *>( static_cast<uint8_t *>( pClaimSegment->getBase() ) + nClaimOffset );
				nClaimOffset += ( nCapacity + nPageBytes - 1 ) & ~( nPageBytes - 1 );
			} else {
				void *pClaims = pManager->allocateRecyclableMetadata( nCapacity * sizeof( std::atomic<uint8_t> ), pSegment->getDomain() );
				if ( pClaims == nullptr ) {
					releaseStorage();
					return false;
				}
				seat.pSlotClaims[c] = static_cast<std::atomic<uint8_t> *>( pClaims );
				for ( uint64_t j = 0; j < nCapacity; ++j ) {
					new ( seat.pSlotClaims[c] + j ) std::atomic<uint8_t>( 0 );
				}
			}
		}
	}
	m_nInboxCapacity = nInboxCapacity;
	m_nAlignment = nAlignment;
	m_nClaimPageBytes = static_cast<uint32_t>( nPageBytes );
	claim.retain();
	return true;
}

// The owner alone extends a class range. Producers read the acquire watermark
// before accessing any claim; the published prefix never shrinks while attached.
uint32_t SIRThreadLocalAllocator::selectClaimSlab( uint32_t nSeat, uint32_t nClass )
{
	SIRSeat& seat = m_pSeats[nSeat];
	SIRSlabAllocator& slabs = seat.Classes[nClass];
	const uint32_t nSlab = slabs.selectActiveSlab();
	if ( nSlab == SIRSlabAllocator::SIR_SLAB_NONE || m_pClaimRanges == nullptr ) {
		return nSlab;
	}
	SIRClaimRange& range = m_pClaimRanges[nSeat * SIR_CLASSES + nClass];
	const uint32_t nCommitted = range.nCommitted.load( std::memory_order_relaxed );
	const uint32_t nRequired = ( nSlab + 1 ) * slabs.m_nSlotsPerSlab;
	if ( nRequired <= nCommitted ) {
		return nSlab;
	}
	const uint32_t nTarget = static_cast<uint32_t>( ( uint64_t( nRequired ) + m_nClaimPageBytes - 1 ) & ~( uint64_t( m_nClaimPageBytes ) - 1 ) );
	if ( !m_pClaimSegment->commit( range.nOffset + nCommitted, nTarget - nCommitted ) ) {
		const uint32_t nState = static_cast<uint32_t>( slabs.m_pDescs[nSlab].nLive == 0 ? SIRSlabState::SlabEmpty : SIRSlabState::SlabPartial );
		slabs.link( nSlab, nState );
		slabs.m_nActiveSlab = SIRSlabAllocator::SIR_SLAB_NONE;
		return SIRSlabAllocator::SIR_SLAB_NONE;
	}
	for ( uint32_t i = nCommitted; i < nTarget; ++i ) {
		new ( seat.pSlotClaims[nClass] + i ) std::atomic<uint8_t>( 0 );
	}
	range.nCommitted.store( nTarget, std::memory_order_release );
	return nSlab;
}

uint32_t SIRThreadLocalAllocator::allocLazyMany( void **ppMemory, uint32_t nCount, uint32_t nSeat, uint32_t nClass )
{
	SIRSeat& seat = m_pSeats[nSeat];
	SIRSlabAllocator& slabs = seat.Classes[nClass];
	uint32_t nDone = 0;
	while (
		nDone < nCount && ( slabs.m_nActiveSlab != SIRSlabAllocator::SIR_SLAB_NONE || selectClaimSlab( nSeat, nClass ) != SIRSlabAllocator::SIR_SLAB_NONE ) ) {
		const uint32_t nAvailable = slabs.m_nSlotsPerSlab - slabs.m_pDescs[slabs.m_nActiveSlab].nLive;
		const uint32_t nTake = nAvailable < nCount - nDone ? nAvailable : nCount - nDone;
		const uint32_t nAdded = slabs.allocManyInternal<false>( ppMemory + nDone, nTake, seat.pSlotClaims[nClass] );
		nDone += nAdded;
		if ( nAdded == 0 ) {
			break;
		}
	}
	return nDone;
}

bool SIRThreadLocalAllocator::ownsThread( const SIRSeat& seat ) const
{
	return seat.nState.load( std::memory_order_acquire ) == 1 && seat.nOwnerThread == sirGetCurrentThreadOwner();
}

bool SIRThreadLocalAllocator::attachThread( uint32_t nSeat )
{
	if ( m_pSeats == nullptr || nSeat >= m_nSeatCount || s_ThreadSeat.pAllocator != nullptr ) {
		return false;
	}
	SIRSeat& seat = m_pSeats[nSeat];
	uint32_t nExpected = 0;
	if ( !seat.nState.compare_exchange_strong( nExpected, 1, std::memory_order_acq_rel ) ) {
		return false;
	}
	if ( seat.nGeneration.load( std::memory_order_relaxed ) == 0 ) {
		seat.nState.store( 0, std::memory_order_release );
		return false;
	}
	seat.nOwnerThread = sirGetCurrentThreadOwner();
	s_ThreadSeat = { this, &seat, seat.nOwnerThread, nSeat, seat.nGeneration.load( std::memory_order_relaxed ) };
	return true;
}

SIRThreadSeatToken SIRThreadLocalAllocator::getSeatToken( void ) const
{
	if ( s_ThreadSeat.pAllocator != this ) {
		return { UINT32_MAX, 0 };
	}
	return { s_ThreadSeat.nSeat, s_ThreadSeat.nGeneration };
}

bool SIRThreadLocalAllocator::detachThread( void )
{
	if ( s_ThreadSeat.pAllocator != this ) {
		return false;
	}
	SIRSeat& seat = m_pSeats[s_ThreadSeat.nSeat];
	if ( !ownsThread( seat ) ) {
		return false;
	}
	drainRemote();
	for ( uint32_t i = 0; i < SIRSeat::INBOX_LANES; ++i ) {
		lockInbox( seat.Inboxes[i] );
	}
	if ( seat.nLiveBytes != 0 || seat.nOutstanding.load( std::memory_order_relaxed ) != 0 ) {
		for ( uint32_t i = 0; i < SIRSeat::INBOX_LANES; ++i ) {
			unlockInbox( seat.Inboxes[i] );
		}
		return false;
	}
	seat.nOwnerThread = 0;
	seat.nGeneration.fetch_add( 1, std::memory_order_relaxed );
	s_ThreadSeat = { nullptr, nullptr, 0, UINT32_MAX, 0 };
	seat.nState.store( 0, std::memory_order_release );
	for ( uint32_t i = 0; i < SIRSeat::INBOX_LANES; ++i ) {
		unlockInbox( seat.Inboxes[i] );
	}
	return true;
}

void *SIRThreadLocalAllocator::alloc( uint32_t nBytes, uint32_t nAlignment )
{
	if ( s_ThreadSeat.pAllocator != this || !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
		return nullptr;
	}
	SIRSeat& seat = *static_cast<SIRSeat *>( s_ThreadSeat.pSeat );
	const uint32_t nClass = SIRSizeClassAllocator::getClassIndex( nBytes );
	if ( nClass >= SIR_CLASSES ) {
		return nullptr;
	}
	SIRSlabAllocator& slabs = seat.Classes[nClass];
	uint32_t nSlab = slabs.m_nActiveSlab;
	if ( nSlab == SIRSlabAllocator::SIR_SLAB_NONE && seat.nOutstanding.load( std::memory_order_relaxed ) != 0 ) {
		drainRemote( m_nInboxCapacity );
		nSlab = slabs.m_nActiveSlab;
	}
	if ( nSlab == SIRSlabAllocator::SIR_SLAB_NONE ) {
		nSlab = m_pClaimRanges == nullptr ? slabs.selectActiveSlab() : selectClaimSlab( s_ThreadSeat.nSeat, nClass );
		if ( nSlab == SIRSlabAllocator::SIR_SLAB_NONE ) {
			++seat.nAllocationFailures;
			drainRemote( m_nInboxCapacity );
			nSlab = slabs.m_nActiveSlab;
			if ( nSlab == SIRSlabAllocator::SIR_SLAB_NONE ) {
				nSlab = m_pClaimRanges == nullptr ? slabs.selectActiveSlab() : selectClaimSlab( s_ThreadSeat.nSeat, nClass );
				if ( nSlab == SIRSlabAllocator::SIR_SLAB_NONE ) {
					return nullptr;
				}
			}
		}
	}
	uint64_t nSlot = 0;
	void *pMemory = slabs.allocFromActive<false>( &nSlot, nSlab );
	if ( pMemory == nullptr ) {
		return nullptr;
	}
	seat.pSlotClaims[nClass][nSlot].store( 1, std::memory_order_release );
	seat.nLiveBytes += nBytes;
	++seat.nAllocations;
	return pMemory;
}

bool SIRThreadLocalAllocator::freeLocal( SIRSeat& seat, void *pMemory, uint32_t nBytes )
{
	const uint32_t nClass = SIRSizeClassAllocator::getClassIndex( nBytes );
	if ( nClass >= SIR_CLASSES || seat.nLiveBytes < nBytes ) {
		return false;
	}
	SIRSlabAllocator& slabs = seat.Classes[nClass];
	const uint64_t nLocation = slabs.getSlotLocation( pMemory );
	if ( nLocation == UINT64_MAX ) {
		return false;
	}
	const uint32_t nSlab = static_cast<uint32_t>( nLocation >> 32 );
	const uint32_t nSlot = static_cast<uint32_t>( nLocation );
	const uint32_t nFlat = nSlab * slabs.m_nSlotsPerSlab + nSlot;
	// Validate owner-only metadata before accessing potentially lazy claims.
	// Producers mutate only the claim state, never this descriptor.
	if ( !slabs.validClaimedSlot( nSlab, nSlot ) ) {
		return false;
	}
	std::atomic<uint8_t>& claim = seat.pSlotClaims[nClass][nFlat];
	uint8_t nExpected = 1;
	if ( !claim.compare_exchange_strong( nExpected, 0, std::memory_order_acq_rel ) ) {
		return false;
	}
	slabs.releaseValidated( pMemory, nSlab, nSlot );
	seat.nLiveBytes -= nBytes;
	--seat.nAllocations;
	return true;
}

bool SIRThreadLocalAllocator::free( void *pMemory, uint32_t nBytes, uint32_t nAlignment )
{
	if ( s_ThreadSeat.pAllocator != this || !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
		return false;
	}
	SIRSeat& seat = *static_cast<SIRSeat *>( s_ThreadSeat.pSeat );
	return freeLocal( seat, pMemory, nBytes );
}

bool SIRThreadLocalAllocator::queueRemoteFree( SIRThreadSeatToken token, void *pMemory, uint32_t nBytes, uint32_t nAlignment )
{
	if ( m_pSeats == nullptr || token.nSeat >= m_nSeatCount || pMemory == nullptr || !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
		return false;
	}
	const uint32_t nClass = SIRSizeClassAllocator::getClassIndex( nBytes );
	if ( nClass >= SIR_CLASSES ) {
		return false;
	}
	SIRSeat& seat = m_pSeats[token.nSeat];
	SIRRemoteInbox& inbox = seat.Inboxes[sirGetCurrentThreadOwner() & ( SIRSeat::INBOX_LANES - 1 )];
	SIRSlabAllocator& slabs = seat.Classes[nClass];
	const uint32_t nSlot = slabs.getFlatSlotIndex( pMemory );
	lockInbox( inbox );
	if ( seat.nState.load( std::memory_order_acquire ) != 1 || seat.nGeneration.load( std::memory_order_relaxed ) != token.nGeneration || nSlot == UINT32_MAX ||
		 !isClaimBacked( token.nSeat, nClass, nSlot ) ) {
		++inbox.nRejected;
		unlockInbox( inbox );
		return false;
	}
	uint8_t nExpected = 1;
	if ( !seat.pSlotClaims[nClass][nSlot].compare_exchange_strong( nExpected, 2, std::memory_order_acq_rel ) ) {
		++inbox.nRejected;
		unlockInbox( inbox );
		return false;
	}
	const SIRRemoteFreeLink link = { inbox.pHead, { nSlot, static_cast<uint16_t>( nBytes ), static_cast<uint16_t>( nClass ) } };
	std::memcpy( pMemory, &link, sizeof( link ) );
	inbox.pHead = pMemory;
	seat.nOutstanding.fetch_add( 1, std::memory_order_relaxed );
	inbox.nCount.fetch_add( 1, std::memory_order_release );
	inbox.nPendingBytes += nBytes;
	++inbox.nAccepted;
	unlockInbox( inbox );
	return true;
}

void *SIRThreadLocalAllocator::queuedAddress( SIRSeat& seat, const SIRRemoteFree& entry )
{
	SIRSlabAllocator& slabs = seat.Classes[entry.nClass];
	const uint32_t nSlab = entry.nFlat / slabs.m_nSlotsPerSlab;
	return slabs.slot( nSlab, entry.nFlat - nSlab * slabs.m_nSlotsPerSlab );
}

bool SIRThreadLocalAllocator::freeQueued( SIRSeat& seat, const SIRRemoteFree& entry )
{
	SIRSlabAllocator& slabs = seat.Classes[entry.nClass];
	const uint32_t nFlat = entry.nFlat;
	const uint32_t nSlab =
		slabs.m_nSlabShift != 0 && slabs.m_nStrideShift != 0 ? nFlat >> ( slabs.m_nSlabShift - slabs.m_nStrideShift ) : nFlat / slabs.m_nSlotsPerSlab;
	const uint32_t nSlot = nFlat - nSlab * slabs.m_nSlotsPerSlab;
	std::atomic<uint8_t>& claim = seat.pSlotClaims[entry.nClass][nFlat];
	if ( seat.nLiveBytes < entry.nBytes || claim.load( std::memory_order_acquire ) != 2 ) {
		return false;
	}
	// Only this seat drains queued state 2; producers claim state 1 only.
	if ( !slabs.freeClaimed( slabs.slot( nSlab, nSlot ), nSlab, nSlot ) ) {
		return false;
	}
	claim.store( 0, std::memory_order_release );
	seat.nLiveBytes -= entry.nBytes;
	--seat.nAllocations;
	return true;
}

uint32_t SIRThreadLocalAllocator::drainRemote( uint32_t nMaximum )
{
	if ( s_ThreadSeat.pAllocator != this || nMaximum == 0 ) {
		return 0;
	}
	SIRSeat& seat = *static_cast<SIRSeat *>( s_ThreadSeat.pSeat );
	constexpr uint32_t BATCH_SIZE = 32;
	SIRRemoteFree entries[BATCH_SIZE];
	uint32_t nDrained = 0;
	uint32_t nEmpty = 0;
	while ( nDrained < nMaximum && nEmpty < SIRSeat::INBOX_LANES ) {
		SIRRemoteInbox& inbox = seat.Inboxes[seat.nDrainLane++ & ( SIRSeat::INBOX_LANES - 1 )];
		if ( inbox.nCount.load( std::memory_order_acquire ) == 0 ) {
			++nEmpty;
			continue;
		}
		lockInbox( inbox );
		uint32_t nBatch = nMaximum - nDrained;
		nBatch = nBatch < BATCH_SIZE ? nBatch : BATCH_SIZE;
		const uint64_t nCount = inbox.nCount.load( std::memory_order_relaxed );
		nBatch = nBatch < nCount ? nBatch : static_cast<uint32_t>( nCount );
		for ( uint32_t i = 0; i < nBatch; ++i ) {
			SIRRemoteFreeLink link;
			std::memcpy( &link, inbox.pHead, sizeof( link ) );
			inbox.pHead = link.pNext;
			entries[i] = link.Entry;
		}
		inbox.nCount.store( nCount - nBatch, std::memory_order_release );
		unlockInbox( inbox );
		if ( nBatch == 0 ) {
			++nEmpty;
			continue;
		}
		nEmpty = 0;
		uint32_t nFreed = 0;
		uint64_t nBytes = 0;
		for ( ; nFreed < nBatch; ++nFreed ) {
			const SIRRemoteFree& entry = entries[nFreed];
			if ( !freeQueued( seat, entry ) ) {
				break;
			}
			nBytes += entry.nBytes;
		}
		lockInbox( inbox );
		inbox.nPendingBytes -= nBytes;
		for ( uint32_t i = nBatch; i > nFreed; --i ) {
			const SIRRemoteFreeLink link = { inbox.pHead, entries[i - 1] };
			void *pMemory = queuedAddress( seat, link.Entry );
			std::memcpy( pMemory, &link, sizeof( link ) );
			inbox.pHead = pMemory;
		}
		inbox.nCount.fetch_add( nBatch - nFreed, std::memory_order_release );
		seat.nOutstanding.fetch_sub( nFreed, std::memory_order_relaxed );
		unlockInbox( inbox );
		nDrained += nFreed;
		if ( nFreed != nBatch ) {
			break;
		}
	}
	seat.nRemoteDrained += nDrained;
	return nDrained;
}

bool SIRThreadLocalAllocator::trimSeat( uint32_t nSeat, uint32_t nWarmPerClass )
{
	if ( m_pSeats == nullptr || nSeat >= m_nSeatCount || !ownsThread( m_pSeats[nSeat] ) || s_ThreadSeat.nSeat != nSeat ) {
		return false;
	}
	if ( drainRemote() == 0 ) {
		// No queued work or a failed free; proceed only if queue empty.
	}
	SIRSeat& seat = m_pSeats[nSeat];
	const bool bEmpty = seat.nOutstanding.load( std::memory_order_acquire ) == 0;
	if ( !bEmpty ) {
		return false;
	}
	for ( uint32_t c = 0; c < SIR_CLASSES; ++c ) {
		if ( !seat.Classes[c].trimEmptySlabsTo( nWarmPerClass ) ) {
			return false;
		}
	}
	return true;
}

bool SIRThreadLocalAllocator::shutdown( void )
{
	if ( m_pSeats == nullptr ) {
		return false;
	}
	uint64_t nAccepted = 0;
	uint64_t nRejected = 0;
	uint64_t nDrained = 0;
	for ( uint32_t i = 0; i < m_nSeatCount; ++i ) {
		SIRSeat& seat = m_pSeats[i];
		if ( seat.nState.load( std::memory_order_acquire ) != 0 || seat.nOutstanding.load( std::memory_order_relaxed ) != 0 || seat.nLiveBytes != 0 ) {
			return false;
		}
		for ( uint32_t j = 0; j < SIRSeat::INBOX_LANES; ++j ) {
			nAccepted += seat.Inboxes[j].nAccepted;
			nRejected += seat.Inboxes[j].nRejected;
		}
		nDrained += seat.nRemoteDrained;
	}
	if ( m_pClaimSegment != nullptr && !m_pClaimSegment->decommit( 0, m_pClaimSegment->getReservedBytes() ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nSeatCount; ++i ) {
		const uint32_t nGeneration = m_pSeats[i].nGeneration.load( std::memory_order_relaxed );
		if ( nGeneration == 0 ) {
			m_nGenerationSeed = 0;
			break;
		}
		if ( nGeneration > m_nGenerationSeed ) {
			m_nGenerationSeed = nGeneration;
		}
	}
	SIRMemorySegment *pClaimSegment = m_pClaimSegment;
	if ( !releaseStorage() ) {
		return false;
	}
	if ( pClaimSegment != nullptr && !pClaimSegment->releaseAllocator( this ) ) {
		return false;
	}
	// Carry the quiescent seat totals across allocator reinitialization.
	m_nRemoteAccepted.fetch_add( nAccepted, std::memory_order_relaxed );
	m_nRemoteRejected.fetch_add( nRejected, std::memory_order_relaxed );
	m_nRemoteDrained.fetch_add( nDrained, std::memory_order_relaxed );
	return true;
}

bool SIRThreadLocalAllocator::releaseStorage( void )
{
	while ( m_nSeatCount != 0 ) {
		SIRSeat& seat = m_pSeats[m_nSeatCount - 1];
		while ( seat.nInitialized != 0 ) {
			const uint32_t c = seat.nInitialized - 1;
			if ( m_pClaimSegment == nullptr && seat.pSlotClaims[c] != nullptr ) {
				const uint64_t nBytes = seat.Classes[c].getSlotIndexCapacity() * sizeof( std::atomic<uint8_t> );
				if ( !m_pManager->releaseRecyclableMetadata( seat.pSlotClaims[c], nBytes, seat.pSegments[c]->getDomain() ) ) {
					return false;
				}
				seat.pSlotClaims[c] = nullptr;
			}
			if ( !seat.Classes[c].shutdown() ) {
				return false;
			}
			--seat.nInitialized;
		}
		seat.~SIRSeat();
		--m_nSeatCount;
	}
	if ( m_pClaimRanges != nullptr ) {
		if ( !m_pManager->releaseRecyclableMetadata(
				 m_pClaimRanges, uint64_t( m_nControllerSeats ) * SIR_CLASSES * sizeof( SIRClaimRange ), m_pClaimSegment->getDomain() ) ) {
			return false;
		}
		m_pClaimRanges = nullptr;
	}
	if ( !m_pManager->releaseRecyclableMetadata( m_pSeats, uint64_t( m_nControllerSeats ) * sizeof( SIRSeat ), m_pControllerSegment->getDomain() ) ) {
		return false;
	}
	m_pSeats = nullptr;
	m_pManager = nullptr;
	m_pControllerSegment = nullptr;
	m_nControllerSeats = 0;
	m_pClaimSegment = nullptr;
	m_nClaimPageBytes = 0;
	return true;
}

SIRThreadAllocatorStats SIRThreadLocalAllocator::getStats( void ) const
{
	SIRThreadAllocatorStats stats{};
	if ( m_pSeats == nullptr ) {
		return stats;
	}
	for ( uint32_t i = 0; i < m_nSeatCount; ++i ) {
		const SIRSeat& seat = m_pSeats[i];
		// Cold query must occur at quiescent safepoint; live counters are
		// owner-writable without atomics to keep the allocation path local.
		stats.nLivePayloadBytes += seat.nLiveBytes;
		stats.nRemoteDrained += seat.nRemoteDrained;
		for ( uint32_t j = 0; j < SIRSeat::INBOX_LANES; ++j ) {
			stats.nRemotePendingBytes += seat.Inboxes[j].nPendingBytes;
			stats.nRemoteAccepted += seat.Inboxes[j].nAccepted;
			stats.nRemoteRejected += seat.Inboxes[j].nRejected;
		}
		stats.nAllocationFailures += seat.nAllocationFailures;
		for ( uint32_t c = 0; c < SIR_CLASSES; ++c ) {
			stats.nRefills += seat.Classes[c].getColdActivations();
		}
		stats.nAllocatedCount += seat.nAllocations;
		stats.nActiveSeats += seat.nState.load( std::memory_order_relaxed ) == 1;
	}
	stats.nRemoteAccepted += m_nRemoteAccepted.load( std::memory_order_relaxed );
	stats.nRemoteRejected += m_nRemoteRejected.load( std::memory_order_relaxed );
	stats.nRemoteDrained += m_nRemoteDrained.load( std::memory_order_relaxed );
	return stats;
}

uint32_t SIRThreadLocalAllocator::getSeatCount( void ) const
{
	return m_nSeatCount;
}

uint32_t SIRThreadLocalAllocator::queueRemoteFreeMany( SIRThreadSeatToken token, const SIRRemoteFreeRequest *pRequests, uint32_t nCount )
{
	if ( m_pSeats == nullptr || token.nSeat >= m_nSeatCount || pRequests == nullptr ) {
		return 0;
	}
	SIRSeat& seat = m_pSeats[token.nSeat];
	SIRRemoteInbox& inbox = seat.Inboxes[sirGetCurrentThreadOwner() & ( SIRSeat::INBOX_LANES - 1 )];
	lockInbox( inbox );
	if ( seat.nState.load( std::memory_order_acquire ) != 1 || seat.nGeneration.load( std::memory_order_relaxed ) != token.nGeneration ) {
		inbox.nRejected += nCount;
		unlockInbox( inbox );
		return 0;
	}
	uint32_t nAccepted = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRRemoteFreeRequest& request = pRequests[i];
		const uint32_t nClass = SIRSizeClassAllocator::getClassIndex( request.nBytes );
		if ( nClass >= SIR_CLASSES || !SIRFixedSlotStorage::validSmallAlignment( request.nAlignment, m_nAlignment ) ) {
			break;
		}
		SIRSlabAllocator& slabs = seat.Classes[nClass];
		const uint32_t nSlot = slabs.getFlatSlotIndex( request.pMemory );
		if ( nSlot == UINT32_MAX || !isClaimBacked( token.nSeat, nClass, nSlot ) ) {
			break;
		}
		uint8_t nExpected = 1;
		if ( !seat.pSlotClaims[nClass][nSlot].compare_exchange_strong( nExpected, 2, std::memory_order_acq_rel ) ) {
			break;
		}
		const SIRRemoteFreeLink link = { inbox.pHead, { nSlot, static_cast<uint16_t>( request.nBytes ), static_cast<uint16_t>( nClass ) } };
		std::memcpy( request.pMemory, &link, sizeof( link ) );
		inbox.pHead = request.pMemory;
		++nAccepted;
		inbox.nPendingBytes += request.nBytes;
	}
	inbox.nAccepted += nAccepted;
	inbox.nRejected += nCount - nAccepted;
	seat.nOutstanding.fetch_add( nAccepted, std::memory_order_relaxed );
	inbox.nCount.fetch_add( nAccepted, std::memory_order_release );
	unlockInbox( inbox );
	return nAccepted;
}

uint32_t SIRThreadLocalAllocator::allocMany( void **ppMemory, uint32_t nCount, uint32_t nBytes, uint32_t nAlignment )
{
	if ( ppMemory == nullptr || s_ThreadSeat.pAllocator != this ) {
		return 0;
	}
	if ( !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
		return 0;
	}
	const uint32_t nClass = SIRSizeClassAllocator::getClassIndex( nBytes );
	if ( nClass >= SIR_CLASSES ) {
		return 0;
	}
	SIRSeat& seat = *static_cast<SIRSeat *>( s_ThreadSeat.pSeat );
	SIRSlabAllocator& slabs = seat.Classes[nClass];
	std::atomic<uint8_t> *pClaims = seat.pSlotClaims[nClass];
	if ( seat.nOutstanding.load( std::memory_order_relaxed ) != 0 ) {
		drainRemote( m_nInboxCapacity );
	}
	uint32_t nAllocated =
		m_pClaimRanges == nullptr ? slabs.allocManyInternal<false>( ppMemory, nCount, pClaims ) : allocLazyMany( ppMemory, nCount, s_ThreadSeat.nSeat, nClass );
	seat.nLiveBytes += uint64_t( nAllocated ) * nBytes;
	seat.nAllocations += nAllocated;
	if ( nAllocated != nCount ) {
		++seat.nAllocationFailures;
		drainRemote( m_nInboxCapacity );
		const uint32_t nAdditional = m_pClaimRanges == nullptr ? slabs.allocManyInternal<false>( ppMemory + nAllocated, nCount - nAllocated, pClaims )
															   : allocLazyMany( ppMemory + nAllocated, nCount - nAllocated, s_ThreadSeat.nSeat, nClass );
		seat.nLiveBytes += uint64_t( nAdditional ) * nBytes;
		seat.nAllocations += nAdditional;
		nAllocated += nAdditional;
	}
	return nAllocated;
}
