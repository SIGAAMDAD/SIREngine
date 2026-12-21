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
	if ( m_bStandaloneOwner ) {
		return 0;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return 0;
	}
	const uint32_t nCapacity = initEmbedded( pSegment, nReserveBytes, config );
	if ( nCapacity != 0 ) {
		m_bStandaloneOwner = true;
		claim.retain();
	}
	return nCapacity;
}

bool SIRSmallBlockHeap::shutdown( void )
{
	if ( !m_bStandaloneOwner || getLiveCount() != 0 || !trimUnusedPages() ) {
		return false;
	}
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_bStandaloneOwner = false;
	m_pSegment = nullptr;
	m_pBase = nullptr;
	m_nDataBytes = 0;
	m_nSlabCount = 0;
	return true;
}

uint32_t SIRSmallBlockHeap::initEmbedded( SIRMemorySegment *pSegment, uint32_t nReserveBytes, const SIRSmallBlockHeapConfig& config )
{
	if ( pSegment == nullptr || pSegment->getReservedBytes() > UINT32_MAX ) {
		return 0;
	}
	const uint32_t nCapacity = static_cast<uint32_t>( pSegment->getReservedBytes() );
	const bool bAutomatic = nReserveBytes == AUTO_RESERVE;
	if ( bAutomatic ) {
		m_AutomaticConfig = config;
		m_nAutomaticPrefix = nCapacity;
		const uint64_t nPageBytes = pSegment->getPageSize();
		const uint32_t nAutomatic = nCapacity / 8 < ( 1u << 20 ) ? nCapacity / 8 : ( 1u << 20 );
		const uint64_t nMinimum = nPageBytes * SIRFixedSlotStorage::COARSE_CLASS_COUNT * 2;
		nReserveBytes = nAutomatic >= nMinimum && nPageBytes >= MAX_BLOCK_BYTES && nPageBytes <= MAX_SLAB_BYTES ? nAutomatic : 0;
	}
	m_pSegment = pSegment;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() ) + nCapacity;
	m_pSlabs = nullptr;
	m_pLive = nullptr;
	m_nPageBytes = uint32_t( pSegment->getPageSize() );
	m_nSlabBytes = 0;
	m_nSlabShift = 0;
	m_nSlabCount = 0;
	m_nBitmapWords = 0;
	m_nBitmapUsedWords = 0;
	std::memset( m_szBitmapFree, 0xff, sizeof( m_szBitmapFree ) );
	m_bAdaptiveCommit = config.bAdaptiveCommit;
	m_bFineClasses = config.bFineClasses;
	m_nClassCount = m_bFineClasses ? SIRFixedSlotStorage::FINE_CLASS_COUNT : SIRFixedSlotStorage::COARSE_CLASS_COUNT;
	m_nMaximumSlotBytes = MAX_BLOCK_BYTES;
	if ( config.bMediumClasses ) {
		m_nClassCount += MEDIUM_CLASS_COUNT;
	}
	m_nInitialized = 0;
	m_nLoanedSlabs = 0;
	m_nLoanedBytes = 0;
	m_nDataBytes = 0;
	m_nMetadataBytes = 0;
	m_nDescriptorBytes = 0;
	m_nMetadataCommitted = 0;
	m_nCommitted = 0;
	m_iEmpty = NONE;
	std::memset( m_szWarmEmpty, 0xff, sizeof( m_szWarmEmpty ) );
	m_nWarmMask = 0;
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
	if ( config.bMediumClasses ) {
		m_nMaximumSlotBytes = nSlab < MAX_MEDIUM_BYTES ? nSlab : MAX_MEDIUM_BYTES;
	}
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
	if ( bAutomatic ) {
		m_nAutomaticPrefix = nPrefix;
	}
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() ) + nPrefix;
	m_pSlabs = reinterpret_cast<Slab *>( m_pBase + m_nDataBytes );
	m_pLive = reinterpret_cast<uint64_t *>( m_pBase + m_nDataBytes + m_nDescriptorBytes );
	return nPrefix;
}

bool SIRSmallBlockHeap::initializeMetadata( uint32_t nBitmapWords )
{
	const uint32_t nBitmapBytes = nBitmapWords * sizeof( uint64_t );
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

// Bitmap chunks are powers of two in 64-bit words. Only occupied backing
// pages are committed; buddy merging happens on cold slab reassignment.
uint32_t SIRSmallBlockHeap::bitmapOrder( uint32_t nCapacity ) noexcept
{
	const uint32_t nWords = ( nCapacity + 63 ) >> 6;
	return nWords <= 1 ? 0 : SIRBitOps::lastBit32( nWords - 1 ) + 1;
}

uint32_t SIRSmallBlockHeap::acquireBitmap( uint32_t nCapacity )
{
	const uint32_t nOrder = bitmapOrder( nCapacity );
	uint32_t iOrder = nOrder;
	while ( iOrder <= m_nBitmapShift && m_szBitmapFree[iOrder] == NONE ) {
		++iOrder;
	}
	uint32_t iBitmap = NONE;
	if ( iOrder > m_nBitmapShift ) {
		const uint32_t nWords = m_nBitmapUsedWords + m_nBitmapWords;
		if ( nWords > m_nSlabCount * m_nBitmapWords || !initializeMetadata( nWords ) ) {
			return NONE;
		}
		iBitmap = m_nBitmapUsedWords;
		m_nBitmapUsedWords = nWords;
		iOrder = m_nBitmapShift;
	} else {
		iBitmap = m_szBitmapFree[iOrder];
		m_szBitmapFree[iOrder] = static_cast<uint32_t>( m_pLive[iBitmap] );
	}
	while ( iOrder > nOrder ) {
		--iOrder;
		const uint32_t iBuddy = iBitmap + ( 1u << iOrder );
		m_pLive[iBuddy] = m_szBitmapFree[iOrder];
		m_szBitmapFree[iOrder] = iBuddy;
	}
	std::memset( m_pLive + iBitmap, 0, sizeof( uint64_t ) << nOrder );
	return iBitmap;
}

void SIRSmallBlockHeap::releaseBitmap( uint32_t iBitmap, uint32_t nCapacity ) noexcept
{
	uint32_t iOrder = bitmapOrder( nCapacity );
	while ( iOrder < m_nBitmapShift ) {
		const uint32_t iBuddy = iBitmap ^ ( 1u << iOrder );
		uint32_t iPrevious = NONE;
		uint32_t iCurrent = m_szBitmapFree[iOrder];
		while ( iCurrent != NONE && iCurrent != iBuddy ) {
			iPrevious = iCurrent;
			iCurrent = static_cast<uint32_t>( m_pLive[iCurrent] );
		}
		if ( iCurrent == NONE ) {
			break;
		}
		const uint32_t iNext = static_cast<uint32_t>( m_pLive[iCurrent] );
		if ( iPrevious == NONE ) {
			m_szBitmapFree[iOrder] = iNext;
		} else {
			m_pLive[iPrevious] = iNext;
		}
		iBitmap &= ~( 1u << iOrder );
		++iOrder;
	}
	m_pLive[iBitmap] = m_szBitmapFree[iOrder];
	m_szBitmapFree[iOrder] = iBitmap;
}

uint32_t SIRSmallBlockHeap::acquireSlab( uint32_t iClass )
{
	const uint32_t nCapacity = slabCapacity( iClass );
	if ( nCapacity == 0 ) {
		return NONE;
	}
	uint32_t iSlab = m_iEmpty;
	if ( iSlab != NONE ) {
		m_iEmpty = m_pSlabs[iSlab].iNext;
	} else if ( m_nInitialized != m_nSlabCount && initializeMetadata( m_nBitmapUsedWords ) ) {
		iSlab = m_nInitialized++;
		new ( &m_pSlabs[iSlab] ) Slab{};
		m_pSlabs[iSlab].iClass = INVALID_CLASS;
	} else {
		iSlab = findWarmEmpty();
		if ( iSlab == NONE ) {
			return NONE;
		}
		clearWarm( m_pSlabs[iSlab].iClass );
		unlinkPartial( iSlab );
		releaseBitmap( m_pSlabs[iSlab].nBitmapOffset, m_pSlabs[iSlab].nCapacity );
		m_pSlabs[iSlab].iClass = INVALID_CLASS;
	}
	Slab& slab = m_pSlabs[iSlab];
	const uint32_t iBitmap = acquireBitmap( nCapacity );
	if ( iBitmap == NONE ) {
		releaseSlab( iSlab );
		return NONE;
	}
	slab.nBitmapOffset = iBitmap;
	slab.iClass = static_cast<uint16_t>( iClass );
	slab.nStride = static_cast<uint16_t>( slotBytes( iClass ) );
	slab.nCapacity = static_cast<uint16_t>( nCapacity );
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
	if ( slab.iClass != INVALID_CLASS ) {
		if ( m_szWarmEmpty[slab.iClass] == iSlab ) {
			clearWarm( slab.iClass );
		}
		releaseBitmap( slab.nBitmapOffset, slab.nCapacity );
	}
	slab.iClass = INVALID_CLASS;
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
	uint32_t nQuantum = COMMIT_INCREMENT;
	if ( m_bAdaptiveCommit && slab.nCommitted < COMMIT_INCREMENT ) {
		nQuantum = slab.nCommitted == 0 ? m_nPageBytes : slab.nCommitted;
	}
	const uint32_t nIncrement = m_nPageBytes > nQuantum ? m_nPageBytes : nQuantum;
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
		if ( m_szWarmEmpty[iClass] == iSlab ) {
			clearWarm( iClass );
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
	if ( slab.iClass == INVALID_CLASS ) {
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
	if ( m_iEmpty != NONE || m_nInitialized < m_nSlabCount || findWarmEmpty() != NONE ) {
		return m_nMaximumSlotBytes;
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
	for ( uint32_t i = m_nLoanedSlabs; i < m_nInitialized; ++i ) {
		nCount += m_pSlabs[i].nCapacity - m_pSlabs[i].nAvailable;
	}
	return nCount;
}

uint32_t SIRSmallBlockHeap::getAllocatedSlotBytes( void ) const noexcept
{
	uint32_t nBytes = 0;
	for ( uint32_t i = m_nLoanedSlabs; i < m_nInitialized; ++i ) {
		const Slab& slab = m_pSlabs[i];
		if ( slab.iClass != INVALID_CLASS ) {
			nBytes += ( slab.nCapacity - slab.nAvailable ) * slab.nStride;
		}
	}
	return nBytes;
}

void SIRSmallBlockHeap::rebuildFreeLists( void ) noexcept
{
	m_iEmpty = NONE;
	std::memset( m_szWarmEmpty, 0xff, sizeof( m_szWarmEmpty ) );
	m_nWarmMask = 0;
	constexpr uint32_t OCCUPANCY_BANDS = 8;
	uint32_t szBands[CLASS_COUNT][OCCUPANCY_BANDS];
	std::memset( szBands, 0xff, sizeof( szBands ) );
	for ( uint32_t i = 0; i < CLASS_COUNT; ++i ) {
		m_szPartial[i] = NONE;
	}
	for ( uint32_t i = m_nInitialized; i > m_nLoanedSlabs; --i ) {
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
	for ( uint32_t i = m_nLoanedSlabs; i < m_nInitialized; ++i ) {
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
		m_nInitialized = m_nLoanedSlabs;
		m_nBitmapUsedWords = 0;
		std::memset( m_szBitmapFree, 0xff, sizeof( m_szBitmapFree ) );
		m_iEmpty = NONE;
		std::memset( m_szWarmEmpty, 0xff, sizeof( m_szWarmEmpty ) );
		m_nWarmMask = 0;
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
	if ( nCursor < m_nLoanedBytes ) {
		nCursor = m_nLoanedBytes;
	}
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
		if ( m_szWarmEmpty[iClass] == iSlab ) {
			clearWarm( iClass );
		}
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

uint32_t SIRSmallBlockHeap::capacityBoundary( void ) const noexcept
{
	return static_cast<uint32_t>( m_pBase - static_cast<uint8_t *>( m_pSegment->getBase() ) ) + m_nLoanedBytes;
}

// Only a contiguous, empty prefix can be transferred. The descriptor and bitmap
// addresses remain fixed, so live slots and handle references never move.
uint32_t SIRSmallBlockHeap::yieldCapacity( uint64_t nRequiredEnd, uint32_t nAlignment )
{
	const uint32_t nBoundary = capacityBoundary();
	if ( nRequiredEnd <= nBoundary || nRequiredEnd > m_pSegment->getReservedBytes() || m_nSlabCount == 0 ) {
		return nBoundary;
	}
	if ( getLiveCount() == 0 ) {
		return trimUnusedPages() ? initEmbedded( m_pSegment, 0 ) : nBoundary;
	}

	const uint64_t nPrefix = nBoundary - m_nLoanedBytes;
	const uint32_t nGranularity = nAlignment > m_nSlabBytes ? nAlignment : m_nSlabBytes;
	const uint64_t nLoanBytes = ( nRequiredEnd - nPrefix + nGranularity - 1 ) & ~( uint64_t( nGranularity ) - 1 );
	if ( nLoanBytes > m_nDataBytes ) {
		return nBoundary;
	}
	const uint32_t nLoanSlabs = static_cast<uint32_t>( nLoanBytes >> m_nSlabShift );
	for ( uint32_t i = m_nLoanedSlabs; i < nLoanSlabs; ++i ) {
		if ( i < m_nInitialized && m_pSlabs[i].nAvailable != m_pSlabs[i].nCapacity ) {
			return nBoundary;
		}
	}
	if ( !trimUnusedPages() ) {
		return nBoundary;
	}

	m_nLoanedSlabs = nLoanSlabs;
	m_nLoanedBytes = static_cast<uint32_t>( nLoanBytes );
	rebuildFreeLists();
	return capacityBoundary();
}

uint32_t SIRSmallBlockHeap::reclaimCapacity( uint32_t nParentEnd, uint32_t nAlignment )
{
	const uint32_t nBoundary = capacityBoundary();
	if ( m_nAutomaticPrefix == 0 || nParentEnd > nBoundary ) {
		return nBoundary;
	}
	if ( m_nSlabCount == 0 ) {
		if ( nParentEnd <= m_nAutomaticPrefix && m_nAutomaticPrefix < nBoundary ) {
			const uint32_t nRestored = initEmbedded( m_pSegment, AUTO_RESERVE, m_AutomaticConfig );
			return nRestored != 0 ? nRestored : nBoundary;
		}
		return nBoundary;
	}

	const uint32_t nPrefix = nBoundary - m_nLoanedBytes;
	const uint32_t nGranularity = nAlignment > m_nSlabBytes ? nAlignment : m_nSlabBytes;
	const uint64_t nLoanBytes = nParentEnd > nPrefix ? ( uint64_t( nParentEnd - nPrefix ) + nGranularity - 1 ) & ~( uint64_t( nGranularity ) - 1 ) : 0;
	if ( nLoanBytes >= m_nLoanedBytes ) {
		return nBoundary;
	}
	const uint32_t nLoanSlabs = static_cast<uint32_t>( nLoanBytes >> m_nSlabShift );
	if ( m_nMetadataCommitted == 0 ) {
		m_nInitialized = nLoanSlabs;
	} else {
		for ( uint32_t i = nLoanSlabs; i < m_nLoanedSlabs; ++i ) {
			m_pSlabs[i] = {};
			m_pSlabs[i].iClass = INVALID_CLASS;
		}
	}
	m_nLoanedSlabs = nLoanSlabs;
	m_nLoanedBytes = static_cast<uint32_t>( nLoanBytes );
	rebuildFreeLists();
	return capacityBoundary();
}
