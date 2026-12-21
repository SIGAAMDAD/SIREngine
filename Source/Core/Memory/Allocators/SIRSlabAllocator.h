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

#ifndef __SIR_SLABALLOCATOR_H__
#define __SIR_SLABALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <atomic>
#include <cstdint>
#include <cstring>

class SIRMemorySegment;
class SIRThreadLocalAllocator;

// Fixed-slot slabs with out-of-band descriptors and explicit empty-slab trim.
// One allocator owns one exclusive segment. No malloc or virtual dispatch.
enum class SIRSlabState : uint32_t
{
	SlabDormant = 0,
	SlabEmpty,
	SlabPartial,
	SlabActive, // Cached allocation slab, intentionally off global lists.
	SlabFull,
	SlabDecommitted
};

struct SIRSlabDesc
{
	uint32_t nNext;
	uint32_t nPrev;
	uint32_t nFreeHead;
	uint16_t nMagazine[8];
	uint32_t nMagazineCount;
	uint32_t nFresh;
	uint32_t nLive;
	uint32_t nState;
};

static_assert( sizeof( SIRSlabDesc ) == 44, "Compact slab directory" );

class SIRSlabAllocator
{
public:
	SIRSlabAllocator( void );
	SIRSlabAllocator( const SIRSlabAllocator& ) = delete;
	SIRSlabAllocator& operator=( const SIRSlabAllocator& ) = delete;

	static uint64_t getRequiredMetadataBytes( uint64_t nSegmentBytes, uint64_t nSlabBytes, uint32_t nObjectBytes = 16, uint32_t nAlignment = 16 );
	bool init( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment = 16, uint64_t nSlabBytes = 16384 );

	void *alloc( void )
	{
		return allocIndexed( nullptr );
	}

	uint32_t allocMany( void **ppMemory, uint32_t nCount )
	{
		return allocManyInternal<true>( ppMemory, nCount, nullptr );
	}

	uint32_t freeMany( void *const *ppMemory, uint32_t nCount )
	{
		if ( ppMemory == nullptr ) {
			return 0;
		}
		uint32_t nFreed = 0;
		for ( uint32_t i = 0; i < nCount; ++i ) {
			nFreed += free( ppMemory[i] );
		}
		return nFreed;
	}

	bool free( void *pMemory );
	bool precommitSlabs( uint32_t nSlabCount );
	bool trimEmptySlabs( void );
	bool trimEmptySlabsTo( uint32_t nKeepWarm );
	bool owns( const void *pMemory ) const;
	bool containsSlotAddress( const void *pMemory ) const;
	bool getSlotIndex( const void *pMemory, uint64_t *pIndex ) const;
	uint64_t getSlotIndexCapacity( void ) const;
	uint64_t getColdActivations( void ) const;
	bool shutdown( void );

	uint32_t getLiveSlots( void ) const;
	uint32_t getSlotsPerSlab( void ) const;
	uint32_t getSlabCount( void ) const;
	uint32_t getCommittedSlabs( void ) const;

private:
	friend class SIRThreadLocalAllocator;

	template <bool bTrackLive>
	uint32_t allocManyInternal( void **ppMemory, uint32_t nCount, std::atomic<uint8_t> *pClaims )
	{
		if ( ppMemory == nullptr || m_pSegment == nullptr ) {
			return 0;
		}
		uint32_t nAllocated = 0;
		while ( nAllocated < nCount ) {
			uint32_t nSlab = m_nActiveSlab;
			if ( nSlab == SIR_SLAB_NONE ) {
				nSlab = selectActiveSlab();
				if ( nSlab == SIR_SLAB_NONE ) {
					break;
				}
			}
			SIRSlabDesc& desc = m_pDescs[nSlab];
			const uint32_t nBefore = nAllocated;
			const uint32_t nFlat = nSlab * m_nSlotsPerSlab;
			uint8_t *pSlabBase = slot( nSlab, 0 );
			const size_t nStride = m_nStride;
			while ( nAllocated < nCount && desc.nMagazineCount != 0 ) {
				const uint32_t nSlot = desc.nMagazine[--desc.nMagazineCount];
				if constexpr ( bTrackLive ) {
					SIRFixedSlotStorage::markLive( m_pLiveBits, nFlat + nSlot );
				} else {
					pClaims[nFlat + nSlot].store( 1, std::memory_order_release );
				}
				ppMemory[nAllocated++] = pSlabBase + nSlot * nStride;
			}
			while ( nAllocated < nCount && desc.nFreeHead != SIR_SLAB_NONE ) {
				const uint32_t nSlot = desc.nFreeHead;
				uint8_t *pSlot = pSlabBase + nSlot * nStride;
				SIRFixedSlotStorage::pop( desc.nFreeHead, pSlot );
				if constexpr ( bTrackLive ) {
					SIRFixedSlotStorage::markLive( m_pLiveBits, nFlat + nSlot );
				} else {
					pClaims[nFlat + nSlot].store( 1, std::memory_order_release );
				}
				ppMemory[nAllocated++] = pSlot;
			}
			const uint32_t nAvailable = m_nSlotsPerSlab - desc.nFresh;
			const uint32_t nRemaining = nCount - nAllocated;
			const uint32_t nTake = nAvailable < nRemaining ? nAvailable : nRemaining;
			if ( nTake != 0 ) {
				const uint32_t nFresh = desc.nFresh;
				uint8_t *pFirst = pSlabBase + nFresh * nStride;
				if constexpr ( bTrackLive ) {
					SIRFixedSlotStorage::markLiveRange( m_pLiveBits, nFlat + nFresh, nTake );
				} else {
					for ( uint32_t i = 0; i < nTake; ++i ) {
						pClaims[nFlat + nFresh + i].store( 1, std::memory_order_release );
					}
				}
				for ( uint32_t i = 0; i < nTake; ++i ) {
					ppMemory[nAllocated + i] = pFirst + i * nStride;
				}
				nAllocated += nTake;
				desc.nFresh += nTake;
			}
			const uint32_t nAdded = nAllocated - nBefore;
			desc.nLive += nAdded;
			m_nLiveSlots += nAdded;
			if ( desc.nLive == m_nSlotsPerSlab ) {
				desc.nState = static_cast<uint32_t>( SIRSlabState::SlabFull );
				m_nActiveSlab = SIR_SLAB_NONE;
			}
			if ( nAdded == 0 ) {
				break;
			}
		}
		return nAllocated;
	}

	bool initInternal( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment, uint64_t nSlabBytes, bool bTrackLive );
	uint32_t selectActiveSlab( void );

	template <bool bTrackLive = true>
	void *allocIndexed( uint64_t *pIndex )
	{
		if ( m_pSegment == nullptr ) {
			return nullptr;
		}
		uint32_t nSlab = m_nActiveSlab;
		if ( nSlab == SIR_SLAB_NONE ) {
			nSlab = selectActiveSlab();
			if ( nSlab == SIR_SLAB_NONE ) {
				return nullptr;
			}
		}
		return allocFromActive<bTrackLive>( pIndex, nSlab );
	}

	template <bool bTrackLive>
	void *allocFromActive( uint64_t *pIndex, uint32_t nSlab )
	{
		SIRSlabDesc& desc = m_pDescs[nSlab];
		uint32_t nSlot = desc.nFreeHead;
		if ( desc.nMagazineCount != 0 ) {
			nSlot = desc.nMagazine[--desc.nMagazineCount];
		} else if ( nSlot != SIR_SLAB_NONE ) {
			SIRFixedSlotStorage::pop( desc.nFreeHead, slot( nSlab, nSlot ) );
		} else {
			if ( desc.nFresh >= m_nSlotsPerSlab ) {
				return nullptr;
			}
			nSlot = desc.nFresh++;
		}
		++desc.nLive;
		++m_nLiveSlots;
		const uint32_t nFlat = nSlab * m_nSlotsPerSlab + nSlot;
		if constexpr ( bTrackLive ) {
			SIRFixedSlotStorage::markLive( m_pLiveBits, nFlat );
		}
		if ( pIndex != nullptr ) {
			*pIndex = nFlat;
		}
		if ( desc.nLive == m_nSlotsPerSlab ) {
			// Full slabs do not belong to any list until one slot is freed.
			desc.nState = static_cast<uint32_t>( SIRSlabState::SlabFull );
			m_nActiveSlab = SIR_SLAB_NONE;
		}
		return slot( nSlab, nSlot );
	}

	bool getGeometryIndex( const void *pMemory, uint64_t *pIndex ) const;

	// A thread-local claim byte is authoritative for its exclusive slabs.
	// Decode once, then release without the standalone slab's second bitmap.
	uint64_t getSlotLocation( const void *pMemory ) const
	{
		const uint64_t nOffset = reinterpret_cast<uintptr_t>( pMemory ) - reinterpret_cast<uintptr_t>( m_pBase );
		if ( m_pBase == nullptr || pMemory == nullptr || nOffset >= static_cast<uint64_t>( m_nSlabCount ) * m_nSlabBytes ) {
			return UINT64_MAX;
		}
		const uint32_t nSlab = static_cast<uint32_t>( m_nSlabShift != 0 ? nOffset >> m_nSlabShift : nOffset / m_nSlabBytes );
		const uint32_t nInside = static_cast<uint32_t>( nOffset - static_cast<uint64_t>( nSlab ) * m_nSlabBytes );
		const uint32_t nSlot = m_nStrideShift != 0 ? nInside >> m_nStrideShift : nInside / m_nStride;
		if ( nSlot >= m_nSlotsPerSlab || nSlot * m_nStride != nInside ) {
			return UINT64_MAX;
		}
		return ( static_cast<uint64_t>( nSlab ) << 32 ) | nSlot;
	}

	uint32_t getFlatSlotIndex( const void *pMemory ) const
	{
		if ( m_pBase == nullptr || pMemory == nullptr ) {
			return UINT32_MAX;
		}
		if ( m_nSlabShift != 0 && m_nStrideShift != 0 ) {
			const uintptr_t nOffset = uintptr_t( pMemory ) - uintptr_t( m_pBase );
			const uintptr_t nFlat = nOffset >> m_nStrideShift;
			if ( nFlat >= m_nSlabCount * m_nSlotsPerSlab || ( nOffset & ( m_nStride - 1 ) ) != 0 ) {
				return UINT32_MAX;
			}
			return static_cast<uint32_t>( nFlat );
		}
		const uint64_t nLocation = getSlotLocation( pMemory );
		if ( nLocation == UINT64_MAX ) {
			return UINT32_MAX;
		}
		return static_cast<uint32_t>( nLocation >> 32 ) * m_nSlotsPerSlab + static_cast<uint32_t>( nLocation );
	}

	bool validClaimedSlot( uint32_t nSlab, uint32_t nSlot ) const noexcept
	{
		const SIRSlabDesc& desc = m_pDescs[nSlab];
		return nSlot < desc.nFresh &&
			   ( desc.nState == static_cast<uint32_t>( SIRSlabState::SlabPartial ) || desc.nState == static_cast<uint32_t>( SIRSlabState::SlabFull ) ||
				   desc.nState == static_cast<uint32_t>( SIRSlabState::SlabActive ) );
	}

	// Only the owning thread may call this after validating the descriptor
	// and successfully claiming the authoritative liveness state.
	void releaseValidated( void *pMemory, uint32_t nSlab, uint32_t nSlot );
	bool freeClaimed( void *pMemory, uint32_t nSlab, uint32_t nSlot );
	template <bool bTrackLive>
	bool freeSlot( void *pMemory, uint32_t nSlab, uint32_t nSlot );
	bool freeDecoded( void *pMemory, uint32_t nSlab, uint32_t nSlot );
	static constexpr uint32_t SIR_SLAB_NONE = SIRFixedSlotStorage::INVALID_SLOT;

	void unlink( uint32_t nIndex );
	void link( uint32_t nIndex, uint32_t nState );
	bool activateSlab( uint32_t nIndex );

	uint8_t *slot( uint32_t nSlab, uint32_t nSlot ) const
	{
		return SIRFixedSlotStorage::address( m_pBase + static_cast<uint64_t>( nSlab ) * m_nSlabBytes, nSlot, m_nStride );
	}

	SIRMemorySegment *m_pSegment;
	SIRSlabDesc *m_pDescs;
	uint8_t *m_pBase;
	uint64_t m_nSlabBytes;
	uint32_t m_nStride;
	uint32_t m_nSlabShift;
	uint32_t m_nStrideShift;
	uint32_t m_nSlabCount;
	uint32_t m_nSlotsPerSlab;
	uint32_t m_nNextDormant;
	uint32_t m_nActiveSlab;
	uint32_t m_nCommittedSlabs;
	uint64_t m_nColdActivations;
	uint32_t m_nLiveSlots;
	uint32_t m_nEmptyHead;
	uint32_t m_nEmptyCount = 0;
	uint32_t m_nPartialHead;
	uint32_t m_nDormantHead;
	uint64_t *m_pLiveBits;
};

#endif // __SIR_SLABALLOCATOR_H__
