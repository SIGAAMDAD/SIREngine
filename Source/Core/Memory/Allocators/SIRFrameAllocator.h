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

#ifndef __SIR_FRAMEALLOCATOR_H__
#define __SIR_FRAMEALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <cstdint>

class SIRMemorySegment;

// Fixed-depth rotating linear arenas. Each slot exclusively owns a segment.
// The caller provides monotonically increasing epoch/completion numbers.
// No frame is reused until its previous epoch has completed.
// All mutable operations require a single owner thread.
struct SIRFrameSlot
{
	SIRLinearAllocator Linear;
	uint64_t nEpoch;
	bool bInFlight;

	SIRFrameSlot( void );
};

class SIRFrameAllocator
{
public:
	SIRFrameAllocator( void );
	SIRFrameAllocator( const SIRFrameAllocator& ) = delete;
	SIRFrameAllocator& operator=( const SIRFrameAllocator& ) = delete;
	SIRFrameAllocator( SIRFrameAllocator&& ) = delete;
	SIRFrameAllocator& operator=( SIRFrameAllocator&& ) = delete;

	// The slot descriptors live in SIRMemoryManager's precommitted metadata.
	static uint64_t getRequiredMetadataBytes( uint32_t nSlotCount );

	bool init( SIRMemorySegment *const *ppSegments, uint32_t nSlotCount, uint64_t nCommitIncrementBytes = 0 );
	bool beginEpoch( uint64_t nEpoch, uint64_t nCompletedEpoch );

	void *alloc( uint64_t nBytes, uint64_t nAlignment = 16 )
	{
		if ( m_pActiveLinear == nullptr ) {
			return nullptr;
		}
		return m_pActiveLinear->alloc( nBytes, nAlignment );
	}

	template <size_t N, size_t A = 16>
	void *allocCommittedFixed( void ) noexcept
	{
		return m_pActiveLinear != nullptr ? m_pActiveLinear->allocCommittedFixed<N, A>() : nullptr;
	}

	template <size_t Bytes, size_t A = 16>
	bool reserveActiveRange( SIRLinearRange& rRange ) noexcept
	{
		return m_pActiveLinear != nullptr && m_pActiveLinear->reserveCommittedRange<Bytes, A>( rRange );
	}

	bool finishActiveRange( SIRLinearRange& rRange ) noexcept
	{
		return m_pActiveLinear != nullptr && m_pActiveLinear->finishRange( rRange );
	}

	// Valid only during an admitted epoch; caller must not retain the allocator.
	SIRLinearAllocator *getActiveLinear( void ) noexcept
	{
		return m_pActiveLinear;
	}

	void *allocPlanned( const SIRLifetimeLayout& layout );
	bool precommitSlot( uint32_t nSlot, uint64_t nBytes );
	bool submitEpoch( uint64_t nEpoch );
	bool releaseCompleted( uint64_t nCompletedEpoch );
	bool trimIdle( void );
	bool trimIdleRetaining( uint64_t nWarmBytes );
	bool shutdown( void );

	uint64_t getLifetimeGeneration( void ) const;
	uint32_t getSlotCount( void ) const;
	uint64_t getCurrentEpoch( void ) const;
	uint64_t getLastCompletedEpoch( void ) const;
	uint64_t getActiveUsedBytes( void ) const;

private:
	friend class SIRAllocationRouter;
	static constexpr uint32_t SIR_FRAME_INVALID_SLOT = std::numeric_limits<uint32_t>::max();

	SIRFrameSlot *m_pSlots;
	SIRLinearAllocator *m_pActiveLinear = nullptr;
	uint64_t m_nLastEpoch;
	uint64_t m_nLifetimeGeneration;
	uint64_t m_nCompletedEpoch;
	uint32_t m_nSlotCount;
	uint32_t m_nActiveSlot;
};

#endif // __SIR_FRAMEALLOCATOR_H__
