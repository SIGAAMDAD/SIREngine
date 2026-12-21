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

#ifndef __SIR_JOBSCRATCHALLOCATOR_H__
#define __SIR_JOBSCRATCHALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <atomic>
#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <cstdint>

class SIRMemorySegment;
class SIRMemoryManager;

struct SIRJobScratchToken
{
	uint32_t nSlot;
	uint32_t nGeneration;
};

// Job owns the token, not the OS worker or fiber. A job must serialize its
// alloc/rewind and completion when migrating from one thread to another.
struct SIRJobSlot
{
	SIRLinearAllocator Linear;
	std::atomic<uint32_t> nState;
	std::atomic<uintptr_t> nPeakUsage;
	uint32_t nGeneration;
	SIRJobSlot( void );
};

class SIRJobScratchAllocator
{
public:
	SIRJobScratchAllocator( void );
	bool init( SIRMemorySegment *const *ppSegments, uint32_t nSlots );
	SIRJobScratchToken beginJob( uint32_t nSlot );
	// Select an idle slot large enough for a known job requirement.
	SIRJobScratchToken beginJobAny( uint64_t nMinimumCapacity );

	void *alloc( SIRJobScratchToken token, uint64_t nBytes, uint64_t nAlignment = 16 )
	{
		if ( !isActive( token ) ) {
			return nullptr;
		}
		SIRJobSlot& slot = m_pSlots[token.nSlot];
		void *pMemory = slot.Linear.alloc( nBytes, nAlignment );
		if ( pMemory != nullptr ) {
			const uintptr_t nUsed = static_cast<uintptr_t>( slot.Linear.getUsedBytes() );
			if ( nUsed > slot.nPeakUsage.load( std::memory_order_relaxed ) ) {
				// Only the job owner writes its slot peak.
				slot.nPeakUsage.store( nUsed, std::memory_order_relaxed );
			}
		}
		return pMemory;
	}

	void *allocCommitted( SIRJobScratchToken token, size_t nBytes, size_t nAlignment ) noexcept;

	template <size_t Bytes, size_t A = 16>
	bool reserveJobRange( SIRJobScratchToken token, SIRLinearRange& rRange ) noexcept
	{
		if ( !isActive( token ) ) {
			return false;
		}
		SIRJobSlot& slot = m_pSlots[token.nSlot];
		if ( !slot.Linear.reserveCommittedRange<Bytes, A>( rRange ) ) {
			return false;
		}
		const uintptr_t nUsed = static_cast<uintptr_t>( slot.Linear.getUsedBytes() );
		if ( nUsed > slot.nPeakUsage.load( std::memory_order_relaxed ) ) {
			slot.nPeakUsage.store( nUsed, std::memory_order_relaxed );
		}
		return true;
	}

	bool finishJobRange( SIRJobScratchToken token, SIRLinearRange& rRange ) noexcept
	{
		return isActive( token ) && m_pSlots[token.nSlot].Linear.finishRange( rRange );
	}

	void *allocPlanned( SIRJobScratchToken token, const SIRLifetimeLayout& layout );
	uint64_t mark( SIRJobScratchToken token ) const;
	bool rewind( SIRJobScratchToken token, uint64_t nMark );
	bool precommit( SIRJobScratchToken token, uint64_t nBytes );
	bool completeJob( SIRJobScratchToken token, bool bDecommit = false );
	bool completeJobRetaining( SIRJobScratchToken token, uint64_t nWarmBytes );
	bool shutdown( void );
	uint64_t getPeakUsageBytes( void ) const;

private:
	friend class SIRAllocationRouter;
	bool isActive( SIRJobScratchToken token ) const
	{
		return m_pSlots != nullptr && token.nSlot < m_nSlotCount && token.nGeneration != 0 &&
			   m_pSlots[token.nSlot].nState.load( std::memory_order_acquire ) == 1 && m_pSlots[token.nSlot].nGeneration == token.nGeneration;
	}

	bool finishJob( SIRJobScratchToken token, uint64_t nWarmBytes );
	SIRJobSlot *m_pSlots;
	uint32_t m_nSlotCount;
	uint32_t m_nGenerationSeed = 1;
	std::atomic<uint64_t> m_nPeakUsage;
};

#endif // __SIR_JOBSCRATCHALLOCATOR_H__
