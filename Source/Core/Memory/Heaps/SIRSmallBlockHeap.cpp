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

#include <Core/Memory/Heaps/SIRSmallBlockHeap.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <new>

uint32_t SIRSmallBlockHeap::init( SIRMemorySegment *pSegment, uint32_t nReserveBytes, const SIRSmallBlockHeapConfig& config )
{
	const uint32_t nCapacity = uint32_t( pSegment->getReservedBytes() );
	m_pSegment = pSegment;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() ) + nCapacity;
	m_pSlabs = nullptr;
	m_pLive = nullptr;
	m_nPageBytes = uint32_t( pSegment->getPageSize() );
	m_nSlabBytes = 0;
	m_nSlabShift = 0;
	m_nSlabCount = 0;
	m_nBitmapWords = 0;
	m_bFineClasses = config.bFineClasses;
	m_nClassCount = m_bFineClasses ? CLASS_COUNT : SIRFixedSlotStorage::COARSE_CLASS_COUNT;
	m_nInitialized = 0;
	m_nDataBytes = 0;
	m_nMetadataBytes = 0;
	m_nDescriptorBytes = 0;
	m_nMetadataCommitted = 0;
	m_nCommitted = 0;
	m_iEmpty = NONE;
	m_iWarmEmpty = NONE;
	for ( uint32_t i = 0; i < CLASS_COUNT; ++i ) {
		m_szPartial[i] = NONE;
	}
	if ( nReserveBytes == 0 ) {
		return nCapacity;
	}
	if ( nReserveBytes > nCapacity / 2 || m_nPageBytes < MAX_BLOCK_BYTES || m_nPageBytes > MAX_SLAB_BYTES ) {
		return 0;
	}
	if ( ( m_nPageBytes & ( m_nPageBytes - 1 ) ) != 0 ) {
		return 0;
	}
	// Preserve the previous reservation rounding and parent capacity.
	uint32_t nReserve = m_nPageBytes * SIRFixedSlotStorage::COARSE_CLASS_COUNT;
	if ( nReserveBytes < nReserve * 2 ) {
		return 0;
	}
	while ( nReserve <= nReserveBytes / 2 ) {
		nReserve <<= 1;
	}
	uint32_t nSlab = config.nSlabBytes;
	if ( nSlab < m_nPageBytes || nSlab > MAX_SLAB_BYTES || ( nSlab & ( nSlab - 1 ) ) != 0 ) {
		return 0;
	}
	if ( nSlab < m_nPageBytes ) {
		nSlab = m_nPageBytes;
	}
	while ( nSlab > m_nPageBytes && nSlab > nReserve / 4 ) {
		nSlab >>= 1;
	}
	m_nBitmapWords = nSlab / 16 / 64;
	uint32_t nCount = nReserve / nSlab;
	uint32_t nMetadata = 0;
	uint32_t nDescriptors = 0;
	while ( nCount != 0 ) {
		nDescriptors = uint32_t( ( uint64_t( nCount ) * sizeof( Slab ) + m_nPageBytes - 1 ) & ~( uint64_t( m_nPageBytes ) - 1 ) );
		nMetadata =
			nDescriptors + uint32_t( ( uint64_t( nCount ) * m_nBitmapWords * sizeof( uint64_t ) + m_nPageBytes - 1 ) & ~( uint64_t( m_nPageBytes ) - 1 ) );
		if ( uint64_t( nCount ) * nSlab + nMetadata <= nReserve ) {
			break;
		}
		--nCount;
	}
	if ( nCount == 0 ) {
		return 0;
	}
	m_nSlabBytes = nSlab;
	for ( uint32_t i = 0; i < m_nClassCount; ++i ) {
		const uint32_t nStride = slotBytes( i );
		m_szReciprocals[i] = static_cast<uint16_t>( ( ( 1u << 16 ) + nStride - 1 ) / nStride );
		m_szClassCapacities[i] = static_cast<uint16_t>( nSlab / nStride );
	}
	for ( uint32_t n = nSlab; n > 1; n >>= 1 ) {
		++m_nSlabShift;
	}
	m_nBitmapShift = m_nSlabShift - 10;
	m_nSlabCount = nCount;
	m_nDataBytes = nCount * nSlab;
	m_nMetadataBytes = nMetadata;
	m_nDescriptorBytes = nDescriptors;
	const uint32_t nPrefix = nCapacity - nReserve;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() ) + nPrefix;
	m_pSlabs = reinterpret_cast<Slab *>( m_pBase + m_nDataBytes );
	m_pLive = reinterpret_cast<uint64_t *>( m_pBase + m_nDataBytes + m_nDescriptorBytes );
	return nPrefix;
}

bool SIRSmallBlockHeap::initializeMetadata( uint32_t iSlab )
{
	const uint32_t nBitmapBytes = ( iSlab + 1 ) * m_nBitmapWords * sizeof( uint64_t );
	const uint32_t nRequired = m_nDescriptorBytes + ( ( nBitmapBytes + m_nPageBytes - 1 ) & ~( m_nPageBytes - 1 ) );
	if ( nRequired <= m_nMetadataCommitted ) {
		return true;
	}
	if ( nRequired > m_nMetadataBytes ) {
		return false;
	}
	const uint32_t nOffset = uint32_t( m_pBase - static_cast<uint8_t *>( m_pSegment->getBase() ) ) + m_nDataBytes;
	const uint32_t nGrow = nRequired - m_nMetadataCommitted;
	if ( !m_pSegment->commit( nOffset + m_nMetadataCommitted, nGrow ) ) {
		return false;
	}
	m_nCommitted += nGrow;
	m_nMetadataCommitted = nRequired;
	return true;
}

uint32_t SIRSmallBlockHeap::acquireSlab( uint32_t iClass )
{
	uint32_t iSlab = m_iEmpty;
	if ( iSlab != NONE ) {
		m_iEmpty = m_pSlabs[iSlab].iNext;
	} else if ( hasWarmEmpty() ) {
		iSlab = m_iWarmEmpty;
		unlinkPartial( iSlab );
		m_iWarmEmpty = NONE;
	} else {
		if ( m_nInitialized == m_nSlabCount || !initializeMetadata( m_nInitialized ) ) {
			return NONE;
		}
		iSlab = m_nInitialized++;
		new ( &m_pSlabs[iSlab] ) Slab{};
		std::memset( liveBits( iSlab ), 0, m_nBitmapWords * sizeof( uint64_t ) );
	}
	Slab& slab = m_pSlabs[iSlab];
	slab.iClass = iClass;
	slab.nStride = uint16_t( slotBytes( iClass ) );
	slab.nCapacity = uint16_t( slabCapacity( iClass ) );
	slab.nAvailable = slab.nCapacity;
	slab.nReciprocal = m_szReciprocals[iClass];
	slab.iFreeHead = NONE;
	slab.nHighWater = 0;
	linkPartial( iSlab );
	return iSlab;
}

void SIRSmallBlockHeap::releaseSlab( uint32_t iSlab ) noexcept
{
	Slab& slab = m_pSlabs[iSlab];
	if ( m_iWarmEmpty == iSlab ) {
		m_iWarmEmpty = NONE;
	}
	slab.iClass = NONE;
	slab.nHighWater = 0;
	slab.iFreeHead = NONE;
	slab.iNext = m_iEmpty;
	m_iEmpty = iSlab;
}

bool SIRSmallBlockHeap::grow( uint32_t iSlab, uint32_t nRequired )
{
	Slab& slab = m_pSlabs[iSlab];
	if ( nRequired > m_nSlabBytes ) {
		return false;
	}
	const uint32_t nOffset = uint32_t( slabBase( iSlab ) - static_cast<uint8_t *>( m_pSegment->getBase() ) );
	const uint32_t nMinimum = ( nRequired + m_nPageBytes - 1 ) & ~( m_nPageBytes - 1 );
	const uint32_t nIncrement = m_nPageBytes > COMMIT_INCREMENT ? m_nPageBytes : COMMIT_INCREMENT;
	uint32_t nTarget = slab.nCommitted + nIncrement;
	if ( nTarget > m_nSlabBytes ) {
		nTarget = m_nSlabBytes;
	}
	if ( nTarget < nMinimum ) {
		nTarget = nMinimum;
	}
	if ( !m_pSegment->commit( nOffset + slab.nCommitted, nTarget - slab.nCommitted ) ) {
		nTarget = nMinimum;
		if ( !m_pSegment->commit( nOffset + slab.nCommitted, nTarget - slab.nCommitted ) ) {
			return false;
		}
	}
	m_nCommitted += nTarget - slab.nCommitted;
	slab.nCommitted = nTarget;
	return true;
}

void *SIRSmallBlockHeap::allocBackedPartial( uint32_t iClass, uint32_t iRejected, uint32_t *pSlotBytes ) noexcept
{
	for ( uint32_t iSlab = m_szPartial[iClass]; iSlab != NONE; iSlab = m_pSlabs[iSlab].iNext ) {
		if ( iSlab == iRejected ) {
			continue;
		}
		Slab& slab = m_pSlabs[iSlab];
		const uint32_t nStride = slab.nStride;
		uint32_t iSlot = slab.iFreeHead;
		if ( iSlot == NONE ) {
			iSlot = slab.nHighWater;
			if ( ( iSlot + 1 ) * nStride > slab.nCommitted ) {
				continue;
			}
			++slab.nHighWater;
		} else {
			SIRFixedSlotStorage::pop( slab.iFreeHead, slabBase( iSlab ) + iSlot * nStride );
		}
		SIRFixedSlotStorage::markLive( liveBits( iSlab ), iSlot );
		if ( --slab.nAvailable == 0 ) {
			unlinkPartial( iSlab );
		}
		*pSlotBytes = nStride;
		return slabBase( iSlab ) + iSlot * nStride;
	}
	return nullptr;
}

uint32_t SIRSmallBlockHeap::getUsableSize( const void *pMemory ) const noexcept
{
	if ( !owns( pMemory ) ) {
		return 0;
	}
	const uint32_t nOffset = uint32_t( uintptr_t( pMemory ) - uintptr_t( m_pBase ) );
	const uint32_t iSlab = nOffset >> m_nSlabShift;
	if ( iSlab >= m_nInitialized ) {
		return 0;
	}
	const Slab& slab = m_pSlabs[iSlab];
	if ( slab.iClass == NONE ) {
		return 0;
	}
	const uint32_t nLocal = nOffset & ( m_nSlabBytes - 1 );
	const uint32_t nSlotBytes = slab.nStride;
	const uint32_t iSlot = slotIndex( nLocal, slab );
	if ( iSlot * nSlotBytes != nLocal || iSlot >= slab.nHighWater || !SIRFixedSlotStorage::isLive( liveBits( iSlab ), iSlot ) ) {
		return 0;
	}
	return nSlotBytes;
}

uint32_t SIRSmallBlockHeap::getLargestFreeSlot( void ) const noexcept
{
	if ( m_iEmpty != NONE || m_nInitialized < m_nSlabCount || hasWarmEmpty() ) {
		return MAX_BLOCK_BYTES;
	}
	for ( uint32_t i = m_nClassCount; i != 0; --i ) {
		if ( m_szPartial[i - 1] != NONE && m_nSlabCount != 0 ) {
			return slotBytes( i - 1 );
		}
	}
	return 0;
}

uint32_t SIRSmallBlockHeap::getLiveCount( void ) const noexcept
{
	uint32_t nCount = 0;
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		nCount += m_pSlabs[i].nCapacity - m_pSlabs[i].nAvailable;
	}
	return nCount;
}

uint32_t SIRSmallBlockHeap::getAllocatedSlotBytes( void ) const noexcept
{
	uint32_t nBytes = 0;
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		const Slab& slab = m_pSlabs[i];
		if ( slab.iClass != NONE ) {
			nBytes += ( slab.nCapacity - slab.nAvailable ) * slab.nStride;
		}
	}
	return nBytes;
}

void SIRSmallBlockHeap::rebuildFreeLists( void ) noexcept
{
	m_iEmpty = NONE;
	m_iWarmEmpty = NONE;
	constexpr uint32_t OCCUPANCY_BANDS = 8;
	uint32_t szBands[CLASS_COUNT][OCCUPANCY_BANDS];
	std::memset( szBands, 0xff, sizeof( szBands ) );
	for ( uint32_t i = 0; i < CLASS_COUNT; ++i ) {
		m_szPartial[i] = NONE;
	}
	for ( uint32_t i = m_nInitialized; i != 0; --i ) {
		const uint32_t iSlab = i - 1;
		Slab& slab = m_pSlabs[iSlab];
		if ( slab.nAvailable == slab.nCapacity ) {
			releaseSlab( iSlab );
			continue;
		}
		while ( slab.nHighWater != 0 && !SIRFixedSlotStorage::isLive( liveBits( iSlab ), slab.nHighWater - 1 ) ) {
			--slab.nHighWater;
		}
		slab.iFreeHead = NONE;
		for ( uint32_t j = slab.nHighWater; j != 0; --j ) {
			const uint32_t iSlot = j - 1;
			if ( !SIRFixedSlotStorage::isLive( liveBits( iSlab ), iSlot ) ) {
				SIRFixedSlotStorage::push( slab.iFreeHead, slabBase( iSlab ) + ( iSlot * slab.nStride ), iSlot );
			}
		}
		if ( slab.nAvailable != 0 ) {
			const uint32_t nBand = ( ( slab.nCapacity - slab.nAvailable ) * OCCUPANCY_BANDS ) / slab.nCapacity;
			slab.iNext = szBands[slab.iClass][nBand];
			szBands[slab.iClass][nBand] = iSlab;
		}
	}
	for ( uint32_t iClass = 0; iClass < m_nClassCount; ++iClass ) {
		for ( uint32_t iBand = 0; iBand < OCCUPANCY_BANDS; ++iBand ) {
			uint32_t iSlab = szBands[iClass][iBand];
			while ( iSlab != NONE ) {
				const uint32_t iNext = m_pSlabs[iSlab].iNext;
				linkPartial( iSlab );
				iSlab = iNext;
			}
		}
	}
}

bool SIRSmallBlockHeap::trimUnusedPages( void )
{
	if ( m_nMetadataCommitted == 0 ) {
		return true;
	}
	rebuildFreeLists();
	bool bEmpty = true;
	for ( uint32_t i = 0; i < m_nInitialized; ++i ) {
		Slab& slab = m_pSlabs[i];
		uint32_t nKeep = 0;
		if ( slab.nAvailable != slab.nCapacity ) {
			bEmpty = false;
			const uint32_t nUsed = slab.nHighWater * slab.nStride;
			nKeep = ( nUsed + m_nPageBytes - 1 ) & ~( m_nPageBytes - 1 );
		}
		if ( nKeep < slab.nCommitted ) {
			const uint32_t nOffset = uint32_t( slabBase( i ) - static_cast<uint8_t *>( m_pSegment->getBase() ) );
			if ( !m_pSegment->decommit( nOffset + nKeep, slab.nCommitted - nKeep ) ) {
				return false;
			}
			m_nCommitted -= slab.nCommitted - nKeep;
			slab.nCommitted = nKeep;
		}
	}
	if ( bEmpty ) {
		const uint32_t nOffset = uint32_t( m_pBase - static_cast<uint8_t *>( m_pSegment->getBase() ) ) + m_nDataBytes;
		if ( !m_pSegment->decommit( nOffset, m_nMetadataCommitted ) ) {
			return false;
		}
		m_nCommitted -= m_nMetadataCommitted;
		m_nMetadataCommitted = 0;
		m_nInitialized = 0;
		m_iEmpty = NONE;
		m_iWarmEmpty = NONE;
	}
	return true;
}

void *SIRSmallBlockHeap::moveLower( void *pMemory, uint32_t nPayloadBytes, uint32_t *pCursors ) noexcept
{
	const uint32_t nOffset = uint32_t( uintptr_t( pMemory ) - uintptr_t( m_pBase ) );
	const uint32_t iOldSlab = nOffset >> m_nSlabShift;
	Slab& oldSlab = m_pSlabs[iOldSlab];
	const uint32_t iClass = oldSlab.iClass;
	const uint32_t nSlotBytes = oldSlab.nStride;
	uint32_t& nCursor = pCursors[iClass];
	while ( nCursor < nOffset ) {
		const uint32_t iSlab = nCursor >> m_nSlabShift;
		Slab& slab = m_pSlabs[iSlab];
		const uint32_t nLocal = nCursor & ( m_nSlabBytes - 1 );
		if ( slab.iClass != iClass || nLocal + nSlotBytes > slab.nCommitted || nLocal + nSlotBytes > m_nSlabBytes ) {
			nCursor = ( iSlab + 1 ) << m_nSlabShift;
			continue;
		}
		const uint32_t iSlot = slotIndex( nLocal, slab );
		uint8_t *pNew = m_pBase + nCursor;
		nCursor += nSlotBytes;
		if ( nLocal + 2 * nSlotBytes > m_nSlabBytes ) {
			nCursor = ( iSlab + 1 ) << m_nSlabShift;
		}
		if ( SIRFixedSlotStorage::isLive( liveBits( iSlab ), iSlot ) ) {
			continue;
		}
		SIRMemoryOps::moveBytes( pNew, pMemory, nPayloadBytes );
		SIRFixedSlotStorage::markLive( liveBits( iSlab ), iSlot );
		const uint32_t iOldSlot = slotIndex( nOffset & ( m_nSlabBytes - 1 ), oldSlab );
		SIRFixedSlotStorage::clearLive( liveBits( iOldSlab ), iOldSlot );
		--slab.nAvailable;
		++oldSlab.nAvailable;
		if ( slab.nHighWater <= iSlot ) {
			slab.nHighWater = iSlot + 1;
		}
		return pNew;
	}
	return pMemory;
}
