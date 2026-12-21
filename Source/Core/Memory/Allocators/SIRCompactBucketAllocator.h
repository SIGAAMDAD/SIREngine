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

#ifndef __SIR_COMPACTBUCKETALLOCATOR_H__
#define __SIR_COMPACTBUCKETALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/Shared/Threading/SIRSync.h>
#include <atomic>
#include <cstdint>

class SIRMemorySegment;

struct SIRCompactBucketConfig
{
	uint32_t nMaximumSmallBytes;
	uint32_t nAlignment;
	uint32_t nSlabBytes;
	uint32_t nWorkerSeats;
	uint32_t nWarmSlabsPerSeat;
	uint32_t nClassProfile = 0; // 0=40, 1=8, 2=24, 3=32 (experimental)
	// Positive warm budget retains one active slab per class by default.
	// Set false to enforce the legacy strict seat-wide slab limit.
	bool bRetainActiveClasses = true;
};

// One segment shared by all size classes and worker seats. No CRT-backed
// allocator metadata. Ordinary local allocation and free are owner-only.
constexpr uint32_t SIR_BUCKET_NONE = UINT32_MAX;

struct SIRBucketSlab
{
	std::atomic<uint32_t> nClass;
	std::atomic<uint32_t> nFresh;
	std::atomic<uint32_t> nAccessGate;
	std::atomic<uint32_t> nSeat;
	std::atomic<uint32_t> nSeatGeneration;
	uint32_t nLive;
	uint32_t nFreeHead;
	uint32_t nMagazine[8]{};
	uint32_t nMagazineCount = 0;
	uint32_t nNeutralNext;
	uint32_t nLastClass;
	uint32_t nPartialNext;
	uint32_t nPartialPrev;
	std::atomic<uint32_t> nEpoch;
	std::atomic<uint8_t> *pStates;
	std::atomic<uint64_t> *pDirtyStateWords;
	bool bInPartial;
	bool bCommitted;
	bool bWarmRetained;
	SIRBucketSlab( void );
};

struct SIRBucketStatePage
{
	SIRBucketStatePage *pNext;
	SIRBucketStatePage *pPrev;
	uint8_t *pBase;
	uint64_t nFreeBits;
	uint32_t nUsed;
	uint32_t nSlots;
};

struct SIRBucketStatePool
{
	SIRBucketStatePage *pPartial = nullptr;
	std::atomic<uint64_t> *pFreeBlocks = nullptr;
	uint32_t nStride = 0;
	uint32_t nSlotsPerPage = 0;
	uint32_t nDirtyOffset = 0;
};

struct SIRBucketDirectory
{
	std::atomic<SIRBucketSlab *> pDescriptor;
	std::atomic<uint32_t> nReaders;
	std::atomic<uint32_t> nEpoch;
	SIRBucketDirectory( void );
};

struct SIRBucketInbox
{
	std::atomic<uint64_t> *pDirtySlabWords;
	std::atomic<uint64_t> *pDirtyGroupWords;
	SIRBucketInbox( void );
};

struct SIRBucketSeat
{
	std::atomic<uintptr_t> nOwnerToken;
	std::atomic<uint32_t> nGeneration;
	std::atomic<uint32_t> nOrphan;
	std::atomic<uintptr_t> nLive;
	uintptr_t nLiveOwner; // Single-writer live count while the seat is attached.
	uint32_t nWarmRetained; // Owner-only number of empty live-class slabs retained.
	uint32_t nDeferredNeutral;
	uint32_t *pActive;
	uint32_t *pPartialHead;
	SIRBucketSlab **pActiveDescriptor;
	SIRBucketInbox *pRemote;
	uint32_t nPressureSeen = 0;
	SIRBucketSeat( void );
};

struct SIRSlotLocation
{
	uint32_t nSlab;
	uint32_t nSlot;
	uint32_t nClass;
	uint32_t nEpoch;
	SIRBucketSlab *pDescriptor;
};

class SIRCompactBucketAllocator
{
public:
	SIRCompactBucketAllocator( void );
	~SIRCompactBucketAllocator( void );
	static bool retireRegistered( SIRCompactBucketAllocator *pAllocator );
	SIRCompactBucketAllocator( const SIRCompactBucketAllocator& ) = delete;
	SIRCompactBucketAllocator& operator=( const SIRCompactBucketAllocator& ) = delete;

	static uint64_t getRequiredMetadataBytes( uint64_t nSegmentBytes, const SIRCompactBucketConfig& config );
	bool init( SIRMemorySegment *pSegment, const SIRCompactBucketConfig& config );
	bool attach( uint32_t *pSeat = nullptr );
	bool detach( void );
	bool retireThread( void );
	uint32_t serviceOrphans( uint32_t nMaximum = 128 );
	bool hasPendingOrphans( void ) const;
	uint32_t getAttachedSeat( void ) const;
	void *alloc( uint32_t nBytes, uint32_t nAlignment = 16 );
	bool free( void *pMemory );
	uint32_t freeMany( void *const *ppMemory, uint32_t nCount );
	uint32_t allocMany( void **ppMemory, uint32_t nCount, uint32_t nBytes, uint32_t nAlignment = 16 );
	uint32_t getUsableSize( const void *pMemory ) const;
	uint32_t getMaximumBytes( void ) const;
	uint32_t getMinimumAlignment( void ) const;
	bool owns( const void *pMemory ) const;
	uint32_t drainRemote( void );
	uint32_t servicePending( uint32_t nMaximum );
	// Owner safe point: donate at most one retained empty slab after a
	// shared inventory exhaustion request. No foreign seat mutation.
	uint32_t servicePressure( void );
	uint64_t trimEmptySlabs( uint32_t nMaximumWarm );
	uint64_t trimIdle( void );
	uint64_t getLiveCount( void ) const;
	bool shutdown( void );

private:
	friend class SIRGeneralHeap;
	void *allocSeat( uint32_t nSeat, uint32_t nBytes );
	void *allocAttached( uint32_t nBytes, uint32_t *pSeat );
	void *allocClass( uint32_t nSeat, uint32_t nClass );
	bool freeResolved( void *pMemory, const SIRSlotLocation& loc, uint32_t nSeat );
	static constexpr uint32_t SIR_BUCKET_RETIRED = 0x80000000u;
	static constexpr uint32_t SIR_BUCKET_CLASSES = 40;

	// Stable slab-ID directory. Descriptor payloads are instantiated only
	// when a reserved slab first becomes active; the pointer remains stable
	// until manager shutdown. Reclamation of descriptor payloads is O06.

	bool resolve( const void *pMemory, SIRSlotLocation *pLocation ) const;
	SIRBucketSlab *loadSlab( uint32_t nSlab ) const;
	bool enterProducer( SIRBucketSlab& slab, uint32_t nEpoch ) const;
	static void exitProducer( SIRBucketSlab& slab );
	bool fillActive( uint32_t nSeat, uint32_t nClass );
	uint32_t donateWarm( uint32_t nSeat, uint32_t nExcludedClass );
	uint32_t serviceSeatPressure( uint32_t nSeat );
	bool findSeat( uint32_t *pSeat ) const;
	void releaseSlot( SIRBucketSlab& slab, uint32_t nSlab, uint32_t nSlot );
	void makeNeutral( uint32_t nSlab );
	void completeNeutral( uint32_t nSlab );
	void retryNeutral( uint32_t nSeat, uint32_t nMaximum );
	void linkPartial( uint32_t nSeat, uint32_t nClass, uint32_t nSlab );
	void unlinkPartial( uint32_t nSeat, uint32_t nClass, uint32_t nSlab );
	uint32_t drainSeat( uint32_t nSeat, uint32_t nMaximum = UINT32_MAX );
	void publishDirtySlab( uint32_t nSeat, uint32_t nSlab );
	uint32_t drainDirtySlab( uint32_t nSeat, uint32_t nSlab, uint32_t nMaximum );
	uint32_t getSlotCapacity( uint32_t nClass ) const;
	static bool claimLive( SIRBucketSlab& slab, uint32_t nSlot );
	std::atomic<uint64_t> *allocateStateBlock( uint32_t nClass );
	void releaseStateBlock( std::atomic<uint64_t> *pBlock, uint32_t nClass );
	void linkStatePage( SIRBucketStatePool& pool, SIRBucketStatePage *pPage );
	void unlinkStatePage( SIRBucketStatePool& pool, SIRBucketStatePage *pPage );

	SIRCompactBucketAllocator *m_pRegistryNext;
	SIRMemorySegment *m_pSegment;
	uint8_t *m_pBase;
	uint64_t m_nReservedBytes = 0;
	SIRBucketDirectory *m_pDirectory;
	SIRBucketSeat *m_pSeats;
	SIRBucketInbox *m_pRemoteInboxes;
	SIRBucketStatePool m_StatePools[32]{};
	uint64_t m_nControllerBytes = 0;
	uint8_t m_nClassStatePool[SIR_BUCKET_CLASSES]{};
	uint32_t m_nDirtySlabWordsPerSeat;
	uint32_t m_nDirtyGroupsPerSeat;
	// Class strides are bounded by the configured 2,048-byte small-object limit.
	uint16_t m_nClassStride[SIR_BUCKET_CLASSES];
	uint32_t m_nClassCapacity[SIR_BUCKET_CLASSES];
	uint32_t m_nClassInverse[SIR_BUCKET_CLASSES];
	uint32_t m_nAlignmentShift;
	uint8_t m_nClassMap[256];
	uint32_t m_nClassCount;
	uint32_t m_nMapCount;
	uint32_t m_nMaxBytes;
	uint32_t m_nAlignment;
	uint32_t m_nSlabBytes;
	uint32_t m_nSlabShift;
	uint32_t m_nSlabCount;
	uint32_t m_nMaximumSlots;
	uint32_t m_nSeatCount;
	uint32_t m_nWarmPerSeat;
	std::atomic<uint32_t> m_nNextDormant;
	std::atomic<uint32_t> m_nOrphanCount;
	uint32_t m_nNeutralHead;
	SIRMutex m_ColdMutex;
	SIRMutex m_OrphanMutex;
	std::atomic<uint32_t> m_nPressureEpoch{ 0 };
};

#endif // __SIR_COMPACTBUCKETALLOCATOR_H__
