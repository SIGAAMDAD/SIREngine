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

#ifndef __SIR_ALLOCATIONTRACEREPLAY_H__
#define __SIR_ALLOCATIONTRACEREPLAY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRAllocationTrace.h>
#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>

struct SIRTraceReplayEntry
{
	uint64_t nId = 0;
	uint32_t nSlotBytes = 0;
	uint32_t nBytes = 0;
	bool bLive = false;
};

struct SIRTraceSlabRecommendation
{
	SIRSmallBlockHeapConfig Config{};
	uint64_t nPeakIdealBytes = 0;
	uint64_t nPeakRequestedBytes = 0;
	uint64_t nFallbackRequests = 0;
	uint64_t nAllocationRequests = 0;
};

// Offline ideal-packing model, not a measurement of a real slab allocator.
// Scratch must have power-of-two capacity greater than peak live ID count.
// Filter by one budgeting domain; complete balanced traces only.
class SIRAllocationTraceReplay
{
public:
	static bool recommend( const SIRAllocationTrace& rTrace, SIRMemoryDomain eDomain,
		SIRTraceReplayEntry *pScratch, uint32_t nScratch, uint32_t nPageBytes,
		bool bMediumClasses, SIRTraceSlabRecommendation& rOutput ) noexcept;

private:
	static uint32_t hash( uint64_t nId, uint32_t nMask ) noexcept;
	static uint32_t locate( const SIRTraceReplayEntry *pEntries, uint32_t nMask, uint64_t nId ) noexcept;
	static void erase( SIRTraceReplayEntry *pEntries, uint32_t nMask, uint32_t iSlot ) noexcept;
	static uint64_t packedCost( uint32_t nSlotBytes, uint32_t nCount, uint32_t nSlabBytes ) noexcept;
	static bool evaluate( const SIRAllocationTrace& rTrace, SIRMemoryDomain eDomain,
		SIRTraceReplayEntry *pScratch, uint32_t nScratch, SIRTraceSlabRecommendation& rResult ) noexcept;
};

inline uint32_t SIRAllocationTraceReplay::hash( uint64_t nId, uint32_t nMask ) noexcept
{
	nId ^= nId >> 33;
	nId *= 0xff51afd7ed558ccdull;
	nId ^= nId >> 33;
	return static_cast<uint32_t>( nId ) & nMask;
}

inline uint32_t SIRAllocationTraceReplay::locate( const SIRTraceReplayEntry *pEntries, uint32_t nMask, uint64_t nId ) noexcept
{
	uint32_t iSlot = hash( nId, nMask );
	while ( pEntries[iSlot].bLive && pEntries[iSlot].nId != nId ) {
		iSlot = ( iSlot + 1 ) & nMask;
	}
	return iSlot;
}

inline void SIRAllocationTraceReplay::erase( SIRTraceReplayEntry *pEntries, uint32_t nMask, uint32_t iSlot ) noexcept
{
	uint32_t iNext = ( iSlot + 1 ) & nMask;
	while ( pEntries[iNext].bLive ) {
		const uint32_t iHome = hash( pEntries[iNext].nId, nMask );
		if ( ( ( iSlot - iHome ) & nMask ) < ( ( iNext - iHome ) & nMask ) ) {
			pEntries[iSlot] = pEntries[iNext];
			iSlot = iNext;
		}
		iNext = ( iNext + 1 ) & nMask;
	}
	pEntries[iSlot] = {};
}

inline uint64_t SIRAllocationTraceReplay::packedCost( uint32_t nSlotBytes, uint32_t nCount, uint32_t nSlabBytes ) noexcept
{
	const uint32_t nCapacity = nSlabBytes / nSlotBytes;
	const uint64_t nSlabs = ( uint64_t( nCount ) + nCapacity - 1 ) / nCapacity;
	const uint32_t nBitmapWords = ( nCapacity + 63 ) >> 6;
	const uint32_t nBitmapBytes = 8u << ( nBitmapWords <= 1 ? 0 : SIRBitOps::lastBit32( nBitmapWords - 1 ) + 1 );
	return nSlabs * ( nSlabBytes + 32u + nBitmapBytes );
}

inline bool SIRAllocationTraceReplay::evaluate( const SIRAllocationTrace& rTrace, SIRMemoryDomain eDomain,
	SIRTraceReplayEntry *pScratch, uint32_t nScratch, SIRTraceSlabRecommendation& rResult ) noexcept
{
	constexpr uint32_t SLOT_QUANTA = SIRSmallBlockHeap::MAX_MEDIUM_BYTES / 16 + 1;
	uint32_t szCounts[SLOT_QUANTA]{};
	for ( uint32_t i = 0; i < nScratch; ++i ) {
		pScratch[i] = {};
	}
	uint32_t nLive = 0;
	uint64_t nPayload = 0;
	uint64_t nCost = 0;
	const uint32_t nMask = nScratch - 1;
	for ( uint32_t i = 0; i < rTrace.size(); ++i ) {
		const SIRAllocationTraceRecord& rRecord = rTrace.data()[i];
		if ( rRecord.eDomain != eDomain ) {
			continue;
		}
		const uint32_t iSlot = locate( pScratch, nMask, rRecord.nId );
		if ( rRecord.eKind == SIRAllocationTraceKind::Allocate ) {
			if ( pScratch[iSlot].bLive || nLive == nMask || rRecord.nBytes == 0 ) {
				return false;
			}
			if ( !SIR_IS_POWER_OF_TWO( rRecord.nAlignment ) ) {
				return false;
			}
			const uint32_t nSlot = SIRSmallBlockHeap::getConfiguredSlotBytes( rResult.Config, rRecord.nBytes, rRecord.nAlignment );
			pScratch[iSlot] = { rRecord.nId, nSlot, rRecord.nBytes, true };
			++nLive;
			++rResult.nAllocationRequests;
			nPayload += rRecord.nBytes;
			if ( nSlot == 0 ) {
				++rResult.nFallbackRequests;
				nCost += rRecord.nBytes;
			} else {
				uint32_t& rCount = szCounts[nSlot / 16];
				const uint64_t nOld = packedCost( nSlot, rCount, rResult.Config.nSlabBytes );
				++rCount;
				nCost += packedCost( nSlot, rCount, rResult.Config.nSlabBytes ) - nOld;
			}
		} else if ( rRecord.eKind == SIRAllocationTraceKind::Free ) {
			if ( !pScratch[iSlot].bLive ) {
				return false;
			}
			const SIRTraceReplayEntry rEntry = pScratch[iSlot];
			if ( rEntry.nSlotBytes == 0 ) {
				nCost -= rEntry.nBytes;
			} else {
				uint32_t& rCount = szCounts[rEntry.nSlotBytes / 16];
				const uint64_t nOld = packedCost( rEntry.nSlotBytes, rCount, rResult.Config.nSlabBytes );
				--rCount;
				nCost -= nOld - packedCost( rEntry.nSlotBytes, rCount, rResult.Config.nSlabBytes );
			}
			nPayload -= rEntry.nBytes;
			--nLive;
			erase( pScratch, nMask, iSlot );
		} else {
			return false;
		}
		if ( nCost > rResult.nPeakIdealBytes ) {
			rResult.nPeakIdealBytes = nCost;
		}
		if ( nPayload > rResult.nPeakRequestedBytes ) {
			rResult.nPeakRequestedBytes = nPayload;
		}
	}
	return nLive == 0 && rResult.nAllocationRequests != 0;
}

inline bool SIRAllocationTraceReplay::recommend( const SIRAllocationTrace& rTrace, SIRMemoryDomain eDomain,
	SIRTraceReplayEntry *pScratch, uint32_t nScratch, uint32_t nPageBytes,
	bool bMediumClasses, SIRTraceSlabRecommendation& rOutput ) noexcept
{
	if ( !rTrace.complete() || pScratch == nullptr || nScratch < 2 ) {
		return false;
	}
	if ( !SIR_IS_POWER_OF_TWO( nScratch ) || !SIR_IS_POWER_OF_TWO( nPageBytes ) || eDomain >= SIRMemoryDomain::MemoryDomainCount ) {
		return false;
	}
	if ( nPageBytes < 2048 || nPageBytes > 65536 ) {
		return false;
	}
	SIRTraceSlabRecommendation rBest{};
	rBest.nPeakIdealBytes = UINT64_MAX;
	rBest.nFallbackRequests = UINT64_MAX;
	for ( uint32_t nSlab = nPageBytes; nSlab <= 65536; nSlab <<= 1 ) {
		for ( uint32_t iFine = 0; iFine < 2; ++iFine ) {
			SIRTraceSlabRecommendation rCandidate{};
			rCandidate.Config = { nSlab, iFine != 0, bMediumClasses, true };
			if ( !evaluate( rTrace, eDomain, pScratch, nScratch, rCandidate ) ) {
				return false;
			}
			if ( rCandidate.nFallbackRequests < rBest.nFallbackRequests ||
				 ( rCandidate.nFallbackRequests == rBest.nFallbackRequests && rCandidate.nPeakIdealBytes < rBest.nPeakIdealBytes ) ) {
				rBest = rCandidate;
			}
		}
	}
	rOutput = rBest;
	return true;
}

#endif // __SIR_ALLOCATIONTRACEREPLAY_H__
