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

#ifndef __SIR_SMALL_BLOCK_HEAP_H__
#define __SIR_SMALL_BLOCK_HEAP_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Memory/Allocators/SIRFixedSlotStorage.h>
#include <cstring>

struct SIRSmallBlockHeapConfig
{
	uint32_t nSlabBytes = 64u << 10;
	bool bFineClasses = false;
};

// Owner-exclusive fixed slots. Empty slabs are reassigned between classes.
class SIRSmallBlockHeap
{
public:
	static constexpr uint32_t MAX_BLOCK_BYTES = SIRFixedSlotStorage::MAX_BLOCK_BYTES;
	static constexpr uint32_t CLASS_COUNT = SIRFixedSlotStorage::FINE_CLASS_COUNT;
	SIRSmallBlockHeap( void ) = default;
	SIRSmallBlockHeap( const SIRSmallBlockHeap& ) = delete;
	SIRSmallBlockHeap& operator=( const SIRSmallBlockHeap& ) = delete;
	uint32_t init( SIRMemorySegment *pSegment, uint32_t nReserveBytes, const SIRSmallBlockHeapConfig& config = {} );
	void *alloc( uint32_t nBytes, uint32_t nAlignment, uint32_t *pSlotBytes );
	bool owns( const void *pMemory ) const noexcept;
	uint32_t free( void *pMemory ) noexcept;
	uint32_t getUsableSize( const void *pMemory ) const noexcept;

	uint32_t getCommittedBytes( void ) const noexcept
	{
		return m_nCommitted;
	}

	uint32_t getLargestFreeSlot( void ) const noexcept;
	uint32_t getLiveCount( void ) const noexcept;
	uint32_t getAllocatedSlotBytes( void ) const noexcept;
	bool trimUnusedPages( void );
	void *moveLower( void *pMemory, uint32_t nPayloadBytes, uint32_t *pCursors ) noexcept;
	void rebuildFreeLists( void ) noexcept;

private:
	static constexpr uint32_t NONE = UINT32_MAX;
	static constexpr uint32_t MAX_SLAB_BYTES = 64u << 10;
	static constexpr uint32_t COMMIT_INCREMENT = 16u << 10;

	struct alignas( 32 ) Slab
	{
		uint32_t iClass;
		uint32_t iNext;
		uint32_t iPrevious;
		uint32_t iFreeHead;
		uint32_t nCommitted;
		uint32_t nReciprocal;
		uint16_t nHighWater;
		uint16_t nAvailable;
		uint16_t nStride;
		uint16_t nCapacity;
	};

	static_assert( sizeof( Slab ) == 32, "32-byte slab descriptor" );

	uint64_t *liveBits( uint32_t iSlab ) const noexcept
	{
		return m_pLive + ( iSlab << m_nBitmapShift );
	}

	uint32_t slotBytes( uint32_t iClass ) const noexcept
	{
		return m_bFineClasses ? SIRFixedSlotStorage::fineBytes( iClass ) : SIRFixedSlotStorage::coarseBytes( iClass );
	}

	static uint32_t slotIndex( uint32_t nOffset, const Slab& slab ) noexcept
	{
		// For divisible offsets below 64 KiB, the ceiling reciprocal is exact.
		return ( nOffset * slab.nReciprocal ) >> 16;
	}

	uint32_t classFor( uint32_t nBytes, uint32_t nAlignment ) const noexcept;
	bool initializeMetadata( uint32_t iSlab );
	uint32_t acquireSlab( uint32_t iClass );
	bool grow( uint32_t iSlab, uint32_t nRequired );
	void *allocBackedPartial( uint32_t iClass, uint32_t iRejected, uint32_t *pSlotBytes ) noexcept;
	void linkPartial( uint32_t iSlab ) noexcept;
	void unlinkPartial( uint32_t iSlab ) noexcept;
	void releaseSlab( uint32_t iSlab ) noexcept;

	bool hasWarmEmpty( void ) const noexcept
	{
		return m_iWarmEmpty != NONE && m_pSlabs[m_iWarmEmpty].iClass != NONE && m_pSlabs[m_iWarmEmpty].nAvailable == m_pSlabs[m_iWarmEmpty].nCapacity;
	}

	uint8_t *slabBase( uint32_t iSlab ) const noexcept
	{
		return m_pBase + ( iSlab << m_nSlabShift );
	}

	uint32_t slabCapacity( uint32_t iClass ) const noexcept
	{
		return m_szClassCapacities[iClass];
	}

	SIRMemorySegment *m_pSegment = nullptr;
	uint8_t *m_pBase = nullptr;
	Slab *m_pSlabs = nullptr;
	uint64_t *m_pLive = nullptr;
	uint32_t m_nSlabBytes = 0;
	uint32_t m_nSlabShift = 0;
	uint32_t m_nSlabCount = 0;
	uint32_t m_nBitmapWords = 0;
	uint32_t m_nBitmapShift = 0;
	uint32_t m_nClassCount = SIRFixedSlotStorage::COARSE_CLASS_COUNT;
	bool m_bFineClasses = false;
	uint16_t m_szReciprocals[CLASS_COUNT]{};
	uint16_t m_szClassCapacities[CLASS_COUNT]{};
	uint32_t m_nInitialized = 0;
	uint32_t m_nDataBytes = 0;
	uint32_t m_nMetadataBytes = 0;
	uint32_t m_nDescriptorBytes = 0;
	uint32_t m_nMetadataCommitted = 0;
	uint32_t m_nPageBytes = 0;
	uint32_t m_nCommitted = 0;
	uint32_t m_iEmpty = NONE;
	uint32_t m_iWarmEmpty = NONE;
	uint32_t m_szPartial[CLASS_COUNT]{};
};

inline uint32_t SIRSmallBlockHeap::classFor( uint32_t nBytes, uint32_t nAlignment ) const noexcept
{
	if ( !m_bFineClasses ) {
		return SIRFixedSlotStorage::coarseClass( nBytes > nAlignment ? nBytes : nAlignment );
	}
	const uint32_t nRounded = ( nBytes + nAlignment - 1 ) & ~( nAlignment - 1 );
	return SIRFixedSlotStorage::fineClass( nRounded );
}

inline bool SIRSmallBlockHeap::owns( const void *pMemory ) const noexcept
{
	return uintptr_t( pMemory ) - uintptr_t( m_pBase ) < m_nDataBytes;
}

inline void SIRSmallBlockHeap::linkPartial( uint32_t iSlab ) noexcept
{
	Slab& slab = m_pSlabs[iSlab];
	uint32_t& iHead = m_szPartial[slab.iClass];
	slab.iPrevious = NONE;
	slab.iNext = iHead;
	if ( iHead != NONE ) {
		m_pSlabs[iHead].iPrevious = iSlab;
	}
	iHead = iSlab;
}

inline void SIRSmallBlockHeap::unlinkPartial( uint32_t iSlab ) noexcept
{
	Slab& slab = m_pSlabs[iSlab];
	if ( slab.iPrevious != NONE ) {
		m_pSlabs[slab.iPrevious].iNext = slab.iNext;
	} else {
		m_szPartial[slab.iClass] = slab.iNext;
	}
	if ( slab.iNext != NONE ) {
		m_pSlabs[slab.iNext].iPrevious = slab.iPrevious;
	}
}

inline void *SIRSmallBlockHeap::alloc( uint32_t nBytes, uint32_t nAlignment, uint32_t *pSlotBytes )
{
	if ( nBytes - 1 >= MAX_BLOCK_BYTES || m_nSlabCount == 0 || pSlotBytes == nullptr ) {
		return nullptr;
	}
	if ( nAlignment - 1 >= MAX_BLOCK_BYTES || ( nAlignment & ( nAlignment - 1 ) ) != 0 ) {
		return nullptr;
	}
	const uint32_t iClass = classFor( nBytes, nAlignment );
	if ( iClass == NONE ) {
		return nullptr;
	}
	uint32_t iSlab = m_szPartial[iClass];
	if ( iSlab == NONE ) {
		iSlab = acquireSlab( iClass );
		if ( iSlab == NONE ) {
			return nullptr;
		}
	}
	Slab& slab = m_pSlabs[iSlab];
	const uint32_t nSlotBytes = slab.nStride;
	uint32_t iSlot = slab.iFreeHead;
	uint8_t *pMemory = nullptr;
	if ( iSlot != NONE ) {
		pMemory = slabBase( iSlab ) + ( iSlot * nSlotBytes );
		SIRFixedSlotStorage::pop( slab.iFreeHead, pMemory );
	} else {
		iSlot = slab.nHighWater;
		const uint32_t nEnd = ( iSlot + 1 ) * nSlotBytes;
		if ( nEnd > slab.nCommitted && !grow( iSlab, nEnd ) ) {
			if ( slab.nAvailable == slab.nCapacity ) {
				unlinkPartial( iSlab );
				releaseSlab( iSlab );
			}
			return allocBackedPartial( iClass, iSlab, pSlotBytes );
		}
		pMemory = slabBase( iSlab ) + ( iSlot * nSlotBytes );
		++slab.nHighWater;
	}
	SIRFixedSlotStorage::markLive( liveBits( iSlab ), iSlot );
	if ( --slab.nAvailable == 0 ) {
		unlinkPartial( iSlab );
	}
	*pSlotBytes = nSlotBytes;
	return pMemory;
}

inline uint32_t SIRSmallBlockHeap::free( void *pMemory ) noexcept
{
	const uintptr_t nOffset = uintptr_t( pMemory ) - uintptr_t( m_pBase );
	if ( nOffset >= m_nDataBytes ) {
		return 0;
	}
	const uint32_t iSlab = uint32_t( nOffset ) >> m_nSlabShift;
	if ( iSlab >= m_nInitialized ) {
		return 0;
	}
	Slab& slab = m_pSlabs[iSlab];
	const uint32_t iClass = slab.iClass;
	if ( iClass == NONE ) {
		return 0;
	}
	const uint32_t nLocal = uint32_t( nOffset ) & ( m_nSlabBytes - 1 );
	const uint32_t nSlotBytes = slab.nStride;
	const uint32_t iSlot = slotIndex( nLocal, slab );
	if ( iSlot * nSlotBytes != nLocal || iSlot >= slab.nHighWater ) {
		return 0;
	}
	if ( !SIRFixedSlotStorage::clearLive( liveBits( iSlab ), iSlot ) ) {
		return 0;
	}
	if ( slab.nAvailable == 0 ) {
		linkPartial( iSlab );
	}
	if ( ++slab.nAvailable == slab.nCapacity ) {
		if ( m_iWarmEmpty != iSlab && hasWarmEmpty() ) {
			unlinkPartial( iSlab );
			releaseSlab( iSlab );
		} else {
			// Empty slab remains transferable, but the same class can reuse it directly.
			m_iWarmEmpty = iSlab;
			slab.nHighWater = 0;
			slab.iFreeHead = NONE;
		}
	} else {
		SIRFixedSlotStorage::push( slab.iFreeHead, pMemory, iSlot );
	}
	return nSlotBytes;
}
#endif // __SIR_SMALL_BLOCK_HEAP_H__
