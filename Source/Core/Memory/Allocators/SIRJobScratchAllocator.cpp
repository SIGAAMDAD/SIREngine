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

#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <atomic>
#include <Core/Memory/Allocators/SIRJobScratchAllocator.h>
#include <Core/Memory/SIRMemoryLayoutPlanner.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <new>

SIRJobSlot::SIRJobSlot( void )
	: nState( 0 ),
	  nPeakUsage( 0 ),
	  nGeneration( 1 )
{
}

SIRJobScratchAllocator::SIRJobScratchAllocator( void )
	: m_pSlots( nullptr ),
	  m_nSlotCount( 0 ),
	  m_nPeakUsage( 0 )
{
}

bool SIRJobScratchAllocator::init( SIRMemorySegment *const *ppSegments, uint32_t nSlots )
{
	if ( m_pSlots != nullptr || ppSegments == nullptr || nSlots == 0 || m_nGenerationSeed == 0 ) {
		return false;
	}
	SIRMemoryManager *pManager = SIRMemoryManager::getExclusiveSegmentManager( ppSegments, nSlots );
	if ( !pManager ) {
		return false;
	}

	SIRJobSlot *pSlots =
		( ( SIRJobSlot * )( pManager->allocateRecyclableMetadata( static_cast<uint64_t>( nSlots ) * sizeof( SIRJobSlot ), ppSegments[0]->getDomain() ) ) );
	if ( pSlots == nullptr ) {
		return false;
	}
	for ( uint32_t i = 0; i < nSlots; ++i ) {
		new ( pSlots + i ) SIRJobSlot();
		pSlots[i].nGeneration = m_nGenerationSeed;
		if ( !pSlots[i].Linear.init( ppSegments[i] ) ) {
			for ( uint32_t j = 0; j < i; ++j ) {
				pSlots[j].Linear.shutdown();
				pSlots[j].~SIRJobSlot();
			}
			pSlots[i].~SIRJobSlot();
			pManager->releaseRecyclableMetadata( pSlots, uint64_t( nSlots ) * sizeof( SIRJobSlot ), ppSegments[0]->getDomain() );
			return false;
		}
	}
	m_pSlots = pSlots;
	m_nSlotCount = nSlots;
	m_nPeakUsage.store( 0, std::memory_order_relaxed );
	return true;
}

SIRJobScratchToken SIRJobScratchAllocator::beginJob( uint32_t nSlot )
{
	if ( m_pSlots == nullptr || nSlot >= m_nSlotCount ) {
		return { UINT32_MAX, 0 };
	}
	SIRJobSlot& slot = m_pSlots[nSlot];
	uint32_t nExpected = 0;
	if ( !slot.nState.compare_exchange_strong( nExpected, 1, std::memory_order_acq_rel ) ) {
		return { UINT32_MAX, 0 };
	}
	if ( slot.nGeneration == 0 ) {
		slot.nState.store( 0, std::memory_order_release );
		return { UINT32_MAX, 0 };
	}
	slot.nPeakUsage.store( 0, std::memory_order_relaxed );
	return { nSlot, slot.nGeneration };
}

SIRJobScratchToken SIRJobScratchAllocator::beginJobAny( uint64_t nMinimumCapacity )
{
	for ( uint32_t i = 0; i < m_nSlotCount; ++i ) {
		if ( m_pSlots[i].Linear.getCapacity() < nMinimumCapacity ) {
			continue;
		}
		const SIRJobScratchToken token = beginJob( i );
		if ( token.nGeneration != 0 ) {
			return token;
		}
	}
	return { UINT32_MAX, 0 };
}

uint64_t SIRJobScratchAllocator::mark( SIRJobScratchToken token ) const
{
	return isActive( token ) ? m_pSlots[token.nSlot].Linear.getMark() : UINT64_MAX;
}

bool SIRJobScratchAllocator::rewind( SIRJobScratchToken token, uint64_t nMark )
{
	return isActive( token ) && m_pSlots[token.nSlot].Linear.rewind( nMark );
}

void *SIRJobScratchAllocator::allocCommitted( SIRJobScratchToken token, size_t nBytes, size_t nAlignment ) noexcept
{
	if ( !isActive( token ) ) {
		return nullptr;
	}
	SIRJobSlot& slot = m_pSlots[token.nSlot];
	void *pMemory = slot.Linear.allocCommitted( nBytes, nAlignment );
	if ( pMemory != nullptr ) {
		const uintptr_t nUsed = static_cast<uintptr_t>( slot.Linear.getUsedBytes() );
		if ( nUsed > slot.nPeakUsage.load( std::memory_order_relaxed ) ) {
			slot.nPeakUsage.store( nUsed, std::memory_order_relaxed );
		}
	}
	return pMemory;
}

bool SIRJobScratchAllocator::precommit( SIRJobScratchToken token, uint64_t nBytes )
{
	return isActive( token ) && m_pSlots[token.nSlot].Linear.precommit( nBytes );
}

bool SIRJobScratchAllocator::completeJob( SIRJobScratchToken token, bool bDecommit )
{
	return finishJob( token, bDecommit ? 0 : UINT64_MAX );
}

bool SIRJobScratchAllocator::completeJobRetaining( SIRJobScratchToken token, uint64_t nWarmBytes )
{
	return finishJob( token, nWarmBytes );
}

bool SIRJobScratchAllocator::finishJob( SIRJobScratchToken token, uint64_t nWarmBytes )
{
	if ( !isActive( token ) ) {
		return false;
	}
	SIRJobSlot& slot = m_pSlots[token.nSlot];
	if ( !slot.Linear.reset( false ) ) {
		return false;
	}
	if ( nWarmBytes != UINT64_MAX ) {
		const uint64_t nKeep = nWarmBytes < slot.Linear.getCapacity() ? nWarmBytes : slot.Linear.getCapacity();
		if ( !slot.Linear.trimTo( nKeep ) ) {
			return false;
		}
	}
	const uint64_t nCompletedPeak = slot.nPeakUsage.load( std::memory_order_relaxed );
	uint64_t nOld = m_nPeakUsage.load( std::memory_order_relaxed );
	while ( nCompletedPeak > nOld && !m_nPeakUsage.compare_exchange_weak( nOld, nCompletedPeak, std::memory_order_relaxed ) ) {
	}
	++slot.nGeneration;
	slot.nState.store( 0, std::memory_order_release );
	return true;
}

bool SIRJobScratchAllocator::shutdown( void )
{
	if ( m_pSlots == nullptr ) {
		return false;
	}
	for ( uint32_t i = 0; i < m_nSlotCount; ++i ) {
		if ( m_pSlots[i].nState.load( std::memory_order_acquire ) != 0 ) {
			return false;
		}
	}
	SIRMemoryManager *pManager = m_pSlots[0].Linear.getSegment()->getManager();
	const SIRMemoryDomain eDomain = m_pSlots[0].Linear.getSegment()->getDomain();
	uint32_t nSeed = m_nGenerationSeed;
	for ( uint32_t i = 0; i < m_nSlotCount; ++i ) {
		const uint32_t nGeneration = m_pSlots[i].nGeneration;
		if ( nGeneration == 0 ) {
			nSeed = 0;
		} else if ( nSeed != 0 && nGeneration > nSeed ) {
			nSeed = nGeneration;
		}
	}
	for ( uint32_t i = 0; i < m_nSlotCount; ++i ) {
		if ( !m_pSlots[i].Linear.shutdown() ) {
			return false;
		}
		m_pSlots[i].~SIRJobSlot();
	}
	const bool bReleased = pManager->releaseRecyclableMetadata( m_pSlots, uint64_t( m_nSlotCount ) * sizeof( SIRJobSlot ), eDomain );
	m_nGenerationSeed = nSeed;
	m_pSlots = nullptr;
	m_nSlotCount = 0;
	return bReleased;
}

uint64_t SIRJobScratchAllocator::getPeakUsageBytes( void ) const
{
	uint64_t nPeak = m_nPeakUsage.load( std::memory_order_acquire );
	for ( uint32_t i = 0; i < m_nSlotCount; ++i ) {
		if ( m_pSlots[i].nState.load( std::memory_order_acquire ) == 1 ) {
			const uint64_t nActive = m_pSlots[i].nPeakUsage.load( std::memory_order_relaxed );
			if ( nActive > nPeak ) {
				nPeak = nActive;
			}
		}
	}
	return nPeak;
}

void *SIRJobScratchAllocator::allocPlanned( SIRJobScratchToken token, const SIRLifetimeLayout& layout )
{
	return alloc( token, layout.nBytes, layout.nAlignment );
}
