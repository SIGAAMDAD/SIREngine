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

#ifndef __SIR_MEMORYMANAGER_H__
#define __SIR_MEMORYMANAGER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRStringView.h>
// clang-format on

#include <Core/Platform/Shared/Threading/SIRSync.h>

class SIRMemorySegment;
class SIRMemoryColdPageStager;
struct SIRStageRange;
struct SIRColdStageReport;

enum class SIRMemoryDomain : uint32_t
{
	MemoryDomainCore = 0,
	MemoryDomainGodot = 1,
	MemoryDomainGameplay = 2,
	MemoryDomainEditor = 3,
	MemoryDomainNetworking = 4,
	MemoryDomainResourceResident = 5,
	MemoryDomainStreaming = 6,
	MemoryDomainRenderingCpu = 7,
	MemoryDomainPhysics = 8,
	MemoryDomainAudio = 9,
	MemoryDomainJobScratch = 10,
	MemoryDomainFrame = 11,
	MemoryDomainThirdParty = 12,
	MemoryDomainCount = 13
};

// Aligned placement consumes reservation padding, but no physical backing.
struct SIRMemorySegmentConfig
{
	SIRStringView name;
	uint64_t nBytes;
	uint64_t nCommitLimitBytes = 0;
	SIRMemoryDomain eDomain = SIRMemoryDomain::MemoryDomainGameplay;
	uint64_t nPlacementAlignment = 0;
	uint64_t nPreferredPageBytes = 0;
};

struct SIRPageRange
{
	uint64_t nOffset;
	uint64_t nBytes;
};

struct SIRMemoryDomainStats
{
	uint64_t nCommittedBytes;
	uint64_t nPeakCommittedBytes;
	uint64_t nCommitLimitBytes;
	uint64_t nReservedCommitCreditBytes;
};

struct SIRMemoryConfig
{
	uint64_t nReserveBytes;
	uint64_t nCommitBudgetBytes;
	uint64_t nMetadataBytes;
	uint32_t nMaxSegments;
};

struct SIRMemoryBudgetProfile
{
	uint64_t nInitialCommitBudgetBytes;
	uint64_t nMaximumCommitBudgetBytes;
};
enum class SIRMemoryTraceType : uint32_t
{
	MemoryTraceCommit = 1,
	MemoryTraceDecommit = 2,
	MemoryTraceMetadata = 3,
	MemoryTraceDenied = 4
};

struct SIRMemoryTraceEvent
{
	uint64_t nSequence;
	uint64_t nBytes;
	uint32_t nType;
	uint32_t nSegment;
};

struct SIRMemoryStats
{
	uint64_t nReservedBytes;
	uint64_t nCommittedBytes;
	uint64_t nPeakCommittedBytes;
	uint64_t nCommitBudgetBytes;
	uint64_t nMetadataCommittedBytes;
	uint32_t nSegmentCount;
	uint64_t nMaximumCommitBudgetBytes;
	uint64_t nCommitDeniedCount;
	uint64_t nCommitCallCount;
	uint64_t nDecommitCallCount;
	uint64_t nDecommittedBytes;
	uint64_t nMetadataUsedBytes;
	uint64_t nTraceDroppedCount;
	uint64_t nReservedCommitCreditBytes;
};

// Backing activity counts OS calls separately from requests avoided by the
// manager's page bitmap. Managed committed bytes are not physical resident RAM.
struct SIRPageBackingStats
{
	uint64_t nManagedCommittedBytes;
	uint64_t nPendingDecommitBytes;
	uint64_t nRetainedReuseBytes;
	uint64_t nSuccessfulCommitCalls;
	uint64_t nSuccessfulDecommitCalls;
	uint64_t nFailedCommitCalls;
	uint64_t nFailedDecommitCalls;
	uint64_t nNoopCommitRequests;
	uint64_t nNoopDecommitRequests;
	uint64_t nNoopCommitBytes;
	uint64_t nNoopDecommitBytes;
	uint64_t nCommitBudgetDenials;
};

struct SIRPageDrainReport
{
	uint64_t nDecommittedBytes;
	uint64_t nRemainingPendingBytes;
	uint32_t nCompletedRuns;
	uint32_t nFailedRuns;
};

// One OS reservation, one commit authority, stable segment descriptors.
// Initialize once. All segment objects and metadata live inside the reservation.
// Segment layout never changes; segment creation and page-state changes are cold.
class SIRMemoryManager
{
public:
	static SIRMemoryManager *getExclusiveSegmentManager( SIRMemorySegment *const *ppSegments, uint32_t nCount ) noexcept;

	SIRMemoryManager( void );
	explicit SIRMemoryManager( const SIRMemoryConfig& config );
	SIRMemoryManager( const SIRMemoryConfig& config, const SIRMemoryBudgetProfile& budget );
	~SIRMemoryManager();

	SIRMemoryManager( const SIRMemoryManager& ) = delete;
	SIRMemoryManager& operator=( const SIRMemoryManager& ) = delete;

	bool init( const SIRMemoryConfig& config );
	bool initBudgeted( const SIRMemoryConfig& config, const SIRMemoryBudgetProfile& budget );
	bool setCommitBudgetBytes( uint64_t nNewBudget );
	bool isInitialized( void ) const;
	void shutdown( void );

	SIRMemorySegment *createSegment( SIRStringView name,
		uint64_t nBytes,
		uint64_t nCommitLimitBytes = 0,
		SIRMemoryDomain eDomain = SIRMemoryDomain::MemoryDomainGameplay );
	SIRMemorySegment *createSegment( const SIRMemorySegmentConfig& config );
	bool setDomainCommitLimit( SIRMemoryDomain eDomain, uint64_t nLimitBytes );
	// Install all finite domain budgets atomically; failure preserves the previous limits.
	bool setDomainCommitLimits( const uint64_t *pLimits, uint32_t nCount );
	SIRMemoryDomainStats getDomainStats( SIRMemoryDomain eDomain ) const;

	// Initialization-time allocator metadata, backed by the SAME reservation.
	// Bump-only storage; individual allocations are not freed until shutdown().
	void *allocateMetadata( uint64_t nBytes, uint64_t nAlignment, SIRMemoryDomain eDomain = SIRMemoryDomain::MemoryDomainGameplay );
	// Manager-owned, page-granular recyclable metadata in the same reservation.
	void *allocateRecyclableMetadataPage( SIRMemoryDomain eDomain = SIRMemoryDomain::MemoryDomainGameplay );
	bool releaseRecyclableMetadataPage( void *pPage, SIRMemoryDomain eDomain = SIRMemoryDomain::MemoryDomainGameplay );
	// Contiguous page-rounded ranges, exclusively owned by an allocator.
	void *allocateRecyclableMetadata( uint64_t nBytes, SIRMemoryDomain eDomain );
	bool releaseRecyclableMetadata( void *pMemory, uint64_t nBytes, SIRMemoryDomain eDomain );

	SIRMemoryStats getStats( void ) const;
	SIRPageBackingStats getPageBackingStats( void ) const;
	// Cold, bounded drain called only after allocator-owner retirement.
	SIRPageDrainReport drainPendingDecommits( uint64_t nMaxBytes );
	bool initTraceBuffer( uint32_t nEntries );
	uint32_t copyTrace( SIRMemoryTraceEvent *pOutput, uint32_t nCapacity ) const;
	uint64_t getPageSize( void ) const;

private:
	friend class SIRMemorySegment;
	friend class SIRMemoryColdPageStager;
	bool setCommitCredit( SIRMemorySegment *pSegment, uint64_t nBytes );
	uint64_t getCommitCredit( const SIRMemorySegment *pSegment ) const;
	uint32_t changeBackingBatch( SIRMemorySegment *pSegment, const SIRPageRange *pRanges, uint32_t nCount, bool bCommit );
	SIRColdStageReport commitStagedLocked( const SIRStageRange *pRanges, uint32_t nCount );
	bool commitLocked( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes );
	bool commitDisjoint( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes );
	void publishCommitLocked( SIRMemorySegment *pSegment, uint64_t nFirst, uint64_t nPages, uint64_t nAdditionalBytes );
	bool decommitLocked( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes );

	bool commit( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes );
	bool decommit( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes );
	bool bindRetirementOwner( SIRMemorySegment *pSegment, uint32_t nOwnerId, uint32_t nOwnerGeneration );
	bool retireIdleRange( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration );
	bool cancelRetiredRange( SIRMemorySegment *pSegment, uint64_t nOffset, uint64_t nBytes, uint32_t nOwnerId, uint32_t nOwnerGeneration );
	uint64_t countPendingPages( const SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount ) const;
	void markPendingPages( SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount, bool bPending );
	void clearPendingPages( SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount, bool bReused );
	uint64_t getSegmentCommittedBytes( const SIRMemorySegment *pSegment ) const;
	void *allocateMetadataLocked( uint64_t nBytes, uint64_t nAlignment, SIRMemoryDomain eDomain );
	uint64_t countCommittedPages( const SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount ) const;
	void recordTraceLocked( uint32_t nType, uint64_t nBytes, uint32_t nSegment );
	void markCommittedPages( SIRMemorySegment *pSegment, uint64_t nFirstPage, uint64_t nPageCount, bool bCommitted );

	mutable SIRMutex m_Mutex;
	uint8_t *m_pBase;
	SIRMemorySegment *m_pSegments;

	uint64_t m_nPageSize;
	uint32_t m_nPageShift;
	uint64_t m_nReservedBytes;
	uint64_t m_nCommitBudgetBytes;
	uint64_t m_nMaximumCommitBudgetBytes;
	uint64_t m_nCommitDeniedCount;
	uint64_t m_nCommitCallCount;
	uint64_t m_nDecommitCallCount;
	uint64_t m_nDecommittedBytes;
	uint64_t m_nPendingDecommitBytes;
	uint64_t m_nRetainedReuseBytes;
	uint64_t m_nFailedCommitCalls;
	uint64_t m_nFailedDecommitCalls;
	uint64_t m_nNoopCommitRequests;
	uint64_t m_nNoopDecommitRequests;
	uint64_t m_nNoopCommitBytes;
	uint64_t m_nNoopDecommitBytes;
	uint64_t m_nTraceDroppedCount;
	uint64_t m_nTraceSequence;
	SIRMemoryTraceEvent *m_pTrace;
	uint32_t m_nTraceCapacity;
	uint32_t m_nTraceCount;
	uint64_t m_nDomainCommittedBytes[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )];
	uint64_t m_nDomainMetadataCommittedBytes[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )];
	uint64_t m_nDomainPeakCommittedBytes[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )];
	uint64_t m_nDomainCommitLimits[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )];
	uint64_t m_nDomainCommitCredits[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )]{};
	uint64_t m_nCommitCredits = 0;
	uint64_t m_nCommittedBytes;
	uint64_t m_nPeakCommittedBytes;
	uint64_t m_nMetadataBytes;
	uint64_t m_nMetadataCommittedBytes;
	uint64_t m_nMetadataOffset;
	uint64_t m_szMetadataCursor[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )] = {};
	uint64_t m_szMetadataEnd[static_cast<size_t>( SIRMemoryDomain::MemoryDomainCount )] = {};
	uint64_t m_nRecyclableFloor;
	uint64_t m_nRecyclableCommittedBytes;
	uint64_t m_nRecyclableUsedBytes;
	uint64_t m_nRecyclableFreePages = 0;
	uint8_t *m_pRecyclableStates;
	uint64_t m_nSegmentCursor;
	uint32_t m_nMaxSegments;
	uint32_t m_nSegmentCount;
	SIRConditionVariable m_CommitComplete;
	uint32_t m_nInFlightCommits = 0;
	bool m_bShuttingDown = false;
};

#endif // __SIR_MEMORYMANAGER_H__
