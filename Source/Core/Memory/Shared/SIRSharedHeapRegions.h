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

#ifndef __SIR_SHAREDHEAPREGIONS_H__
#define __SIR_SHAREDHEAPREGIONS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Threading/SIRSync.h>

struct SIRHeapRegionConfig
{
	uint32_t nLargeMinimumBytes = 8192;
	bool bUseTLSF = true;
};

struct SIRHeapRemoteFreeProgress
{
	uint32_t nProcessed = 0;
	uint32_t nRejected = 0;
};

// Shared overflow or primary variable-size backing. Contiguous equal-size
// exclusive manager segments can change role only while completely empty.
// Each region owns its lock; no backend-wide mutex is acquired.
class SIRSharedHeapRegions
{
public:
	static constexpr uint32_t REMOTE_FREE_CAPACITY = 64;

	// Non-transferable owner-thread session. Explicit release drains the inbox.
	// Ordinary heap operations do not enter a leased region; use this session
	// for local operations and enqueueRemoteFrees for cross-thread retirement.
	class WorkerLease
	{
	public:
		WorkerLease( void ) = default;
		WorkerLease( const WorkerLease& ) = delete;
		WorkerLease& operator=( const WorkerLease& ) = delete;
		~WorkerLease( void );
		void *alloc( size_t nBytes, size_t nAlignment = 16 );
		bool free( void *pMemory );
		size_t getUsableSize( const void *pMemory ) const;
		bool resizeInPlace( void *pMemory, size_t nBytes );
		SIRHeapRemoteFreeProgress serviceRemoteFrees( uint32_t nMaximum );
		bool tryRelease( SIRHeapRemoteFreeProgress& rProgress ) noexcept;

	private:
		friend class SIRSharedHeapRegions;
		bool isOwnerThread( void ) const noexcept;
		SIRSharedHeapRegions *m_pHeap = nullptr;
		const void *m_pThread = nullptr;
		uint32_t m_iRegion = UINT32_MAX;
	};

	SIRSharedHeapRegions( void ) = default;
	SIRSharedHeapRegions( const SIRSharedHeapRegions& ) = delete;
	SIRSharedHeapRegions& operator=( const SIRSharedHeapRegions& ) = delete;
	static uint64_t getRequiredMetadataBytes( uint32_t nCount, uint64_t nRegionBytes, uint64_t nPageBytes );
	bool init( SIRMemorySegment *const *ppSegments, uint32_t nCount, const SIRHeapRegionConfig& config = {} );
	void *alloc( size_t nBytes, size_t nAlignment = 16 );
	bool free( void *pMemory );
	// Claim an empty region. The role remains fixed until release.
	bool tryAcquireWorkerRegion( uint32_t iRegion, bool bLarge, WorkerLease& rLease ) noexcept;
	// Enqueue a prefix belonging to one leased region. Success means publication,
	// not completed deallocation; the caller must own each submitted live block.
	// Failed entries remain with the caller. Invalid/duplicate requests discovered
	// during draining are counted in nRejected, never silently treated as freed.
	uint32_t enqueueRemoteFrees( void *const *ppMemory, uint32_t nCount ) noexcept;
	bool tryEnqueueRemoteFree( void *pMemory ) noexcept;
	// Synchronous, bounded lock batches; caller retains unsuccessful entries.
	uint32_t allocMany( void **ppMemory, uint32_t nCount, size_t nBytes, size_t nAlignment = 16 );
	uint32_t freeMany( void *const *ppMemory, uint32_t nCount );
	size_t getUsableSize( const void *pMemory ) const;
	bool resizeInPlace( void *pMemory, size_t nBytes );
	bool owns( const void *pMemory ) const;
	bool overlaps( const SIRMemorySegment *pSegment ) const;
	bool isConfiguredFor( const SIRMemorySegment *pSegment ) const;
	uint64_t getLiveCount( void ) const;
	uint32_t trimEmpty( void );
	bool shutdown( void );

private:
	enum class RegionKind : uint32_t
	{
		Neutral,
		Medium,
		Large
	};
	struct Region;
	uint32_t indexFor( const void *pMemory ) const;
	bool assign( Region& region, RegionKind kind );
	bool neutralize( Region& region );
	void *allocateFrom( Region& region, size_t nBytes, size_t nAlignment );
	bool freeFrom( Region& region, void *pMemory );
	size_t usableFrom( const Region& region, const void *pMemory ) const;
	bool resizeFrom( Region& region, void *pMemory, size_t nBytes );
	SIRHeapRemoteFreeProgress drainRemoteLocked( Region& region, uint32_t nMaximum );
	static const void *currentThreadToken( void ) noexcept;

	Region *m_pRegions = nullptr;
	uintptr_t m_nBase = 0;
	uint64_t m_nRegionBytes = 0;
	uint64_t m_nTotalBytes = 0;
	uint32_t m_nRegionCount = 0;
	uint32_t m_nRegionShift = 0;
	std::atomic<uint32_t> m_nNextMedium{ 0 };
	std::atomic<uint32_t> m_nNextLarge{ 0 };
	SIRHeapRegionConfig m_Config{};
};

#endif // __SIR_SHAREDHEAPREGIONS_H__
