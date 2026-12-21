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

#include <Core/Memory/SIRMemoryLayoutPlanner.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Memory/Allocators/SIRCompactBucketAllocator.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <limits>

static bool sirAddLayoutBytes( uint64_t *pTotal, uint64_t nBytes )
{
	if ( nBytes > ( std::numeric_limits<uint64_t>::max )() - *pTotal ) {
		return false;
	}
	*pTotal += nBytes;
	return true;
}

bool SIRMemoryLayoutPlanner::preflight( const SIRMemoryConfig& config,
	const SIRMemoryBudgetProfile& budget,
	const SIRMemoryLayoutEntry *pEntries,
	uint32_t nEntryCount,
	SIRMemoryLayoutResult *pResult )
{
	if ( pResult == nullptr || ( pEntries == nullptr && nEntryCount != 0 ) || nEntryCount > config.nMaxSegments || config.nMaxSegments == 0 ) {
		return false;
	}
	const uint64_t nPage = SIRVirtualMemory::getPageSize();
	uint64_t nReserve = 0;
	uint64_t nMetadata = 0;
	if ( !SIR_IS_POWER_OF_TWO( nPage ) ) {
		return false;
	}
	if ( !SIRArithmeticOps::alignAddress( config.nReserveBytes, nPage, &nReserve ) ) {
		return false;
	}
	if ( !SIRArithmeticOps::alignAddress( config.nMetadataBytes, nPage, &nMetadata ) ) {
		return false;
	}
	if ( nMetadata == 0 || nReserve <= nMetadata || budget.nInitialCommitBudgetBytes == 0 ||
		 budget.nInitialCommitBudgetBytes > budget.nMaximumCommitBudgetBytes || budget.nMaximumCommitBudgetBytes > nReserve ||
		 ( budget.nInitialCommitBudgetBytes % nPage ) != 0 || ( budget.nMaximumCommitBudgetBytes % nPage ) != 0 ) {
		return false;
	}
	uint64_t nRequiredMetadata = static_cast<uint64_t>( config.nMaxSegments ) * sizeof( SIRMemorySegment );
	uint64_t nTotalData = 0;
	for ( uint32_t i = 0; i < nEntryCount; ++i ) {
		const SIRMemoryLayoutEntry& entry = pEntries[i];
		uint64_t nBytes = 0;
		if ( entry.nReserveBytes == 0 ) {
			return false;
		}
		if ( !SIRArithmeticOps::alignAddress( entry.nReserveBytes, nPage, &nBytes ) ) {
			return false;
		}
		if ( ( entry.bUse32BitOffsets && nBytes > UINT32_MAX ) || ( entry.bBuddyPowerOfTwo && !SIR_IS_POWER_OF_TWO( nBytes ) ) ) {
			return false;
		}
		uint64_t nLimit = nBytes;
		if ( entry.nCommitLimitBytes != 0 ) {
			if ( !SIRArithmeticOps::alignAddress( entry.nCommitLimitBytes, nPage, &nLimit ) ) {
				return false;
			}
			if ( nLimit > nBytes ) {
				return false;
			}
		}
		const uint64_t nAlignment = entry.nPlacementAlignment == 0 ? nPage : entry.nPlacementAlignment;
		if ( !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment < nPage || !sirAddLayoutBytes( &nTotalData, nAlignment - nPage ) ) {
			return false;
		}
		const uint64_t nPageCount = nBytes / nPage;
		const uint64_t nWords = nPageCount / 64 + ( nPageCount % 64 != 0 );
		if ( !sirAddLayoutBytes( &nTotalData, nBytes ) || !sirAddLayoutBytes( &nRequiredMetadata, nWords * 16 + 8 ) ||
			 !sirAddLayoutBytes( &nRequiredMetadata, entry.nAllocatorMetadataBytes ) || !sirAddLayoutBytes( &nRequiredMetadata, 64 ) ) {
			return false;
		}
	}
	if ( nRequiredMetadata > nMetadata || nTotalData > nReserve - nMetadata || nRequiredMetadata > budget.nInitialCommitBudgetBytes ) {
		return false;
	}
	*pResult = { nTotalData, nRequiredMetadata, nReserve - nMetadata - nTotalData, nEntryCount };
	return true;
}

uint64_t SIRMemoryLayoutPlanner::estimateCompactBucketMetadata( uint64_t nSegmentBytes, uint32_t nSlabBytes, uint32_t nWorkerSeats, uint32_t nAlignment )
{
	const SIRCompactBucketConfig config = { 2048, nAlignment, nSlabBytes, nWorkerSeats, 0 };
	return SIRCompactBucketAllocator::getRequiredMetadataBytes( nSegmentBytes, config );
}

uint64_t SIRMemoryLayoutPlanner::estimateCompactBucketColdMetadata( uint64_t nSegmentBytes, uint32_t nSlabBytes, uint32_t nWorkerSeats, uint32_t nAlignment )
{
	const SIRCompactBucketConfig config = { 2048, nAlignment, nSlabBytes, nWorkerSeats, 0 };
	if ( SIRCompactBucketAllocator::getRequiredMetadataBytes( nSegmentBytes, config ) == 0 ) {
		return 0;
	}
	// The state-block pool is empty after init; its high-water bound is
	// included in the conservative estimateCompactBucketMetadata result.
	const uint64_t nSlabs = nSegmentBytes / nSlabBytes;
	const uint64_t nSlotsPerSlab = nSlabBytes / nAlignment;
	const uint64_t nStateUpper = nSlabs * ( ( ( ( ( nSlotsPerSlab + 31 ) / 32 ) * 8 + 63 ) & ~63ull ) + 64 );
	return estimateCompactBucketMetadata( nSegmentBytes, nSlabBytes, nWorkerSeats, nAlignment ) - nStateUpper;
}

bool SIRMemoryLayoutPlanner::planLifetimes( const SIRLifetimeLayoutEntry *pEntries, uint32_t nCount, uint64_t *pOffsets, SIRLifetimeLayout *pResult )
{
	if ( pResult == nullptr || ( nCount != 0 && pEntries == nullptr ) || ( nCount != 0 && pOffsets == nullptr ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRLifetimeLayoutEntry& entry = pEntries[i];
		if ( entry.nBytes == 0 || entry.nBegin >= entry.nEnd || !SIR_IS_POWER_OF_TWO( entry.nAlignment ) ) {
			return false;
		}
	}
	SIRLifetimeLayout layout = { 0, 1 };
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRLifetimeLayoutEntry& entry = pEntries[i];
		uint64_t nCandidate = 0;
		for ( ;; ) {
			if ( nCandidate > UINT64_MAX - ( entry.nAlignment - 1 ) ) {
				return false;
			}
			nCandidate = ( nCandidate + entry.nAlignment - 1 ) & ~( entry.nAlignment - 1 );
			if ( entry.nBytes > UINT64_MAX - nCandidate ) {
				return false;
			}
			const uint64_t nEnd = nCandidate + entry.nBytes;
			uint64_t nAdvance = nCandidate;
			for ( uint32_t j = 0; j < i; ++j ) {
				const SIRLifetimeLayoutEntry& other = pEntries[j];
				if ( entry.nBegin >= other.nEnd || other.nBegin >= entry.nEnd ) {
					continue;
				}
				const uint64_t nOtherEnd = pOffsets[j] + other.nBytes;
				if ( nCandidate < nOtherEnd && pOffsets[j] < nEnd && nOtherEnd > nAdvance ) {
					nAdvance = nOtherEnd;
				}
			}
			if ( nAdvance == nCandidate ) {
				pOffsets[i] = nCandidate;
				if ( nEnd > layout.nBytes ) {
					layout.nBytes = nEnd;
				}
				break;
			}
			nCandidate = nAdvance;
		}
		if ( entry.nAlignment > layout.nAlignment ) {
			layout.nAlignment = entry.nAlignment;
		}
	}
	*pResult = layout;
	return true;
}

// The caller still establishes happens-before for the supplied lifetimes.
bool SIRMemoryLayoutPlanner::validateLifetimes( const SIRLifetimeLayoutEntry *pEntries, uint32_t nCount, const uint64_t *pOffsets,
	const SIRLifetimeLayout& rLayout ) noexcept
{
	if ( !SIR_IS_POWER_OF_TWO( rLayout.nAlignment ) || ( nCount != 0 && ( pEntries == nullptr || pOffsets == nullptr ) ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRLifetimeLayoutEntry& entry = pEntries[i];
		const uint64_t nOffset = pOffsets[i];
		if ( entry.nBytes == 0 || entry.nBegin >= entry.nEnd || !SIR_IS_POWER_OF_TWO( entry.nAlignment ) ) {
			return false;
		}
		if ( entry.nAlignment > rLayout.nAlignment || ( nOffset & ( entry.nAlignment - 1 ) ) != 0 || nOffset > rLayout.nBytes ) {
			return false;
		}
		if ( entry.nBytes > rLayout.nBytes - nOffset ) {
			return false;
		}
		for ( uint32_t j = 0; j < i; ++j ) {
			const SIRLifetimeLayoutEntry& other = pEntries[j];
			if ( entry.nBegin >= other.nEnd || other.nBegin >= entry.nEnd ) {
				continue;
			}
			if ( nOffset < pOffsets[j] + other.nBytes && pOffsets[j] < nOffset + entry.nBytes ) {
				return false;
			}
		}
	}
	return true;
}
