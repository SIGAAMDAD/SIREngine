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

#ifndef __SIR_RECLAIMABLESIZECLASSALLOCATOR_H__
#define __SIR_RECLAIMABLESIZECLASSALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <Core/Memory/Allocators/SIRSlabAllocator.h>
#include <cstdint>
#include <Core/Base/SIRArithmeticOps.h>

class SIRMemorySegment;

// Opt-in slab composite; original pool-backed size-class implementation stays intact.
// The caller allocates the segment layout before Init. No runtime createSegment.
struct SIRClassState
{
	uint64_t nLastActivations;
	uint32_t nWarmSlabs;
	uint32_t nQuietEpochs;
};

class SIRReclaimableSizeClassAllocator
{
public:
	SIRReclaimableSizeClassAllocator( void );
	bool init( SIRMemorySegment *const *ppSegments, bool bFine = false, uint64_t nSlabBytes = 16384, uint32_t nAlignment = 16 );
	// One page-multiple slab size per existing coarse/fine class. Geometry is selected at initialization.
	bool initClassGeometry( SIRMemorySegment *const *ppSegments, const uint32_t *pSlabBytes, bool bFine, uint32_t nAlignment = 16 );
	void *alloc( uint32_t nBytes, uint32_t nAlignment = 16 );

	uint32_t allocMany( void **ppMemory, uint32_t nCount, uint32_t nBytes, uint32_t nAlignment = 16 )
	{
		if ( !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
			return 0;
		}
		const uint32_t nClass = m_bFine ? SIRFixedSlotStorage::fineClass( nBytes ) : SIRFixedSlotStorage::coarseClass( nBytes );
		if ( nClass >= m_nInitialized ) {
			return 0;
		}
		const uint32_t nAllocated = m_pSlabs[nClass].allocMany( ppMemory, nCount );
		m_nLiveRequestedBytes += uint64_t( nAllocated ) * nBytes;
		return nAllocated;
	}

	bool free( void *pMemory, uint32_t nBytes );

	template <uint32_t nBytes>
	SIRBoundSizeClass<SIRSlabAllocator, nBytes, true> bindClass( void ) noexcept
	{
		const uint32_t nClass = m_bFine ? SIRFixedSlotStorage::fineClass( nBytes ) : SIRFixedSlotStorage::coarseClass( nBytes );
		return { nClass < m_nInitialized ? m_pSlabs + nClass : nullptr, &m_nLiveRequestedBytes };
	}

	bool precommitClass( uint32_t nClass, uint32_t nSlabs );
	bool trimIdle( void );
	bool trimTo( uint32_t nMaximumWarmSlabs );
	bool setWarmSlabs( uint32_t nClass, uint32_t nWarm );
	bool setAdaptiveRetention( bool bEnabled );
	bool advanceRetentionEpoch( void );
	bool shutdown( void );
	uint32_t getClassCount( void ) const;
	uint64_t getLiveRequestedBytes( void ) const;
	uint64_t getClassCommittedBytes( uint32_t nClass ) const;

private:
	friend class SIRAllocationRouter;
	bool initGeometry( SIRMemorySegment *const *ppSegments, const uint32_t *pSlabBytes, bool bFine, uint64_t nSlabBytes, uint32_t nAlignment );
	SIRSlabAllocator *m_pSlabs;
	SIRMemorySegment **m_ppSegments;
	SIRClassState *m_pClassState;
	uint32_t m_nClassCount;
	uint32_t m_nInitialized;
	uint32_t m_nAlignment;
	uint64_t m_nControllerBytes;
	uint64_t m_nLiveRequestedBytes;
	bool m_bFine;
	bool m_bAdaptive;
};

inline void *SIRReclaimableSizeClassAllocator::alloc( uint32_t nBytes, uint32_t nAlignment )
{
	if ( !SIRFixedSlotStorage::validSmallAlignment( nAlignment, m_nAlignment ) ) {
		return nullptr;
	}
	const uint32_t nClass = m_bFine ? SIRFixedSlotStorage::fineClass( nBytes ) : SIRFixedSlotStorage::coarseClass( nBytes );
	if ( nClass >= m_nInitialized ) {
		return nullptr;
	}
	void *pData = m_pSlabs[nClass].alloc();
	if ( pData != nullptr ) {
		m_nLiveRequestedBytes += nBytes;
	}
	return pData;
}

inline bool SIRReclaimableSizeClassAllocator::free( void *pMemory, uint32_t nBytes )
{
	const uint32_t nClass = m_bFine ? SIRFixedSlotStorage::fineClass( nBytes ) : SIRFixedSlotStorage::coarseClass( nBytes );
	if ( nClass >= m_nInitialized || m_nLiveRequestedBytes < nBytes || !m_pSlabs[nClass].free( pMemory ) ) {
		return false;
	}
	m_nLiveRequestedBytes -= nBytes;
	return true;
}

#endif // __SIR_RECLAIMABLESIZECLASSALLOCATOR_H__
