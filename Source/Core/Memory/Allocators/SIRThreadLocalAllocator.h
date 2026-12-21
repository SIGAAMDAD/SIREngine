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

#ifndef __SIR_THREADLOCALALLOCATOR_H__
#define __SIR_THREADLOCALALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>
#include <Core/Memory/Allocators/SIRSlabAllocator.h>
#include <Core/Memory/Allocators/SIRSizeClassAllocator.h>
#include <cstdint>

class SIRMemoryManager;
class SIRMemorySegment;

struct SIRThreadSeatToken
{
	uint32_t nSeat;
	uint32_t nGeneration;
};

struct SIRThreadAllocatorStats
{
	uint64_t nLivePayloadBytes;
	uint64_t nRemotePendingBytes;
	uint64_t nRefills;
	uint64_t nAllocationFailures;
	uint64_t nRemoteAccepted;
	uint64_t nRemoteRejected;
	uint64_t nRemoteDrained;
	uint64_t nAllocatedCount;
	uint32_t nActiveSeats;
};

// Per-seat ownership, not an allocation on the OS thread's heap.
// Eight exclusive segments per seat; caller must preflight the whole layout.
struct SIRRemoteFreeRequest
{
	void *pMemory;
	uint32_t nBytes;
	uint32_t nAlignment;
};

struct SIRRemoteFree
{
	uint32_t nFlat;
	uint16_t nBytes;
	uint16_t nClass;
};

static_assert( sizeof( SIRRemoteFree ) == 8, "Compact remote return record" );

struct alignas( 64 ) SIRRemoteInbox
{
	void *pHead = nullptr;
	std::atomic<bool> Lock{ false };
	std::atomic<uint64_t> nCount{ 0 };
	uint64_t nAccepted = 0;
	uint64_t nRejected = 0;
	uint64_t nPendingBytes = 0;
};

struct SIRSeat
{
	SIRSlabAllocator Classes[SIRSizeClassAllocator::SIR_SIZE_CLASS_COUNT];
	SIRMemorySegment *pSegments[SIRSizeClassAllocator::SIR_SIZE_CLASS_COUNT];
	std::atomic<uint8_t> *pSlotClaims[SIRSizeClassAllocator::SIR_SIZE_CLASS_COUNT];
	static constexpr uint32_t INBOX_LANES = 4;
	SIRRemoteInbox Inboxes[INBOX_LANES];
	alignas( 64 ) std::atomic<uint64_t> nOutstanding{ 0 };
	uint32_t nDrainLane = 0;
	uint64_t nRemoteDrained = 0;
	std::atomic<uint32_t> nState;
	std::atomic<uint32_t> nGeneration;
	uint64_t nOwnerThread;
	uint64_t nLiveBytes;
	uint64_t nAllocations;
	uint64_t nAllocationFailures;
	uint32_t nInitialized;
	SIRSeat( void );
};

class SIRThreadLocalAllocator
{
public:
	static constexpr uint32_t SIR_CLASSES = SIRSizeClassAllocator::SIR_SIZE_CLASS_COUNT;

	SIRThreadLocalAllocator( void );
	bool init( SIRMemoryManager *pManager,
		SIRMemorySegment *const *ppSegments,
		uint32_t nSeats,
		uint32_t nInboxCapacity = 128,
		uint64_t nSlabBytes = 16384,
		uint32_t nAlignment = 16 );
	// pClaimSegment is an exclusive, initially uncommitted manager segment.
	// Its reserved size must fit the page-rounded claim ranges for all classes.
	bool initLazyClaims( SIRMemorySegment *pClaimSegment,
		SIRMemorySegment *const *ppSegments,
		uint32_t nSeats,
		uint32_t nInboxCapacity = 128,
		uint64_t nSlabBytes = 16384,
		uint32_t nAlignment = 16 );
	bool attachThread( uint32_t nSeat );
	bool detachThread( void );
	SIRThreadSeatToken getSeatToken( void ) const;
	void *alloc( uint32_t nBytes, uint32_t nAlignment = 16 );
	uint32_t allocMany( void **ppMemory, uint32_t nCount, uint32_t nBytes, uint32_t nAlignment = 16 );
	bool free( void *pMemory, uint32_t nBytes, uint32_t nAlignment = 16 );
	bool queueRemoteFree( SIRThreadSeatToken token, void *pMemory, uint32_t nBytes, uint32_t nAlignment = 16 );
	// Remote returns use freed payload slots as intrusive records; the configured
	// inbox capacity is a service batch budget, not a queue capacity.
	// Returns the accepted prefix; the caller retains ownership of the remaining requests.
	uint32_t queueRemoteFreeMany( SIRThreadSeatToken token, const SIRRemoteFreeRequest *pRequests, uint32_t nCount );
	uint32_t drainRemote( uint32_t nMaximum = UINT32_MAX );
	bool trimSeat( uint32_t nSeat, uint32_t nWarmPerClass = 0 );
	bool shutdown( void );
	SIRThreadAllocatorStats getStats( void ) const;
	uint32_t getSeatCount( void ) const;

private:
	struct SIRClaimRange
	{
		uint64_t nOffset = 0;
		std::atomic<uint32_t> nCommitted{ 0 };
	};

	bool initInternal( SIRMemoryManager *pManager,
		SIRMemorySegment *const *ppSegments,
		uint32_t nSeats,
		uint32_t nInboxCapacity,
		uint64_t nSlabBytes,
		uint32_t nAlignment,
		SIRMemorySegment *pClaimSegment );
	bool releaseStorage( void );
	uint32_t selectClaimSlab( uint32_t nSeat, uint32_t nClass );
	uint32_t allocLazyMany( void **ppMemory, uint32_t nCount, uint32_t nSeat, uint32_t nClass );

	bool isClaimBacked( uint32_t nSeat, uint32_t nClass, uint32_t nSlot ) const noexcept
	{
		return m_pClaimRanges == nullptr || nSlot < m_pClaimRanges[nSeat * SIR_CLASSES + nClass].nCommitted.load( std::memory_order_acquire );
	}

	bool ownsThread( const SIRSeat& seat ) const;
	bool freeLocal( SIRSeat& seat, void *pMemory, uint32_t nBytes );
	bool freeQueued( SIRSeat& seat, const SIRRemoteFree& entry );
	void *queuedAddress( SIRSeat& seat, const SIRRemoteFree& entry );
	static void lockInbox( SIRRemoteInbox& inbox );
	static void unlockInbox( SIRRemoteInbox& inbox );

	SIRMemoryManager *m_pManager;
	SIRSeat *m_pSeats;
	SIRMemorySegment *m_pControllerSegment = nullptr;
	uint32_t m_nControllerSeats = 0;
	uint32_t m_nGenerationSeed = 1;
	uint32_t m_nSeatCount;
	uint32_t m_nInboxCapacity;
	uint32_t m_nAlignment;
	SIRClaimRange *m_pClaimRanges = nullptr;
	std::atomic<uint64_t> m_nRemoteAccepted;
	std::atomic<uint64_t> m_nRemoteRejected;
	std::atomic<uint64_t> m_nRemoteDrained;
	SIRMemorySegment *m_pClaimSegment = nullptr;
	uint32_t m_nClaimPageBytes = 0;
};

#endif // __SIR_THREADLOCALALLOCATOR_H__
