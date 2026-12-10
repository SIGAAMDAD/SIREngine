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

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Memory/Allocators/SIRMediumPageAllocator.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Math/SIRMath.h>
#include <cstring>
#include <new>

uint32_t SIRMediumPageAllocator::blockBytes( const SIRBlock *pBlock )
{
	return pBlock->nSizeFlags & ~15u;
}

bool SIRMediumPageAllocator::isFree( const SIRBlock *pBlock )
{
	return ( pBlock->nSizeFlags & SIR_FREE ) != 0;
}

SIRMediumPageAllocator::SIRMediumPageAllocator( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_pExtents( nullptr ),
	  m_pLiveStarts( nullptr ),
	  m_nExtentBytes( 0 ),
	  m_nExtentCount( 0 ),
	  m_nLive( 0 )
{
}

bool SIRMediumPageAllocator::init( SIRMemorySegment *pSegment, uint32_t nExtentBytes )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || !SIR_IS_POWER_OF_TWO( nExtentBytes ) || nExtentBytes < 4096 ||
		 nExtentBytes < pSegment->getPageSize() || nExtentBytes % pSegment->getPageSize() != 0 || pSegment->getReservedBytes() == 0 ||
		 pSegment->getReservedBytes() % nExtentBytes != 0 || pSegment->getReservedBytes() / 16 > UINT32_MAX ) {
		return false;
	}
	const uint32_t nCount = static_cast<uint32_t>( pSegment->getReservedBytes() / nExtentBytes );
	const uint64_t nUnits = pSegment->getReservedBytes() / 16;
	const uint64_t nDescriptorBytes = static_cast<uint64_t>( nCount ) * sizeof( SIRMediumPageExtent );
	const uint64_t nBitBytes = ( SIR_ROUND_UP_MULTIPLE( nUnits, 64ull ) / 64 ) * sizeof( uint64_t );
	// Exact bins cover normal extent geometry (up to 256 KiB). Larger
	// extents use eight logarithmic subdivisions per power of two.
	m_nExactBins = nExtentBytes / 16 < 16384 ? nExtentBytes / 16 : 16384;
	m_nBinCount = m_nExactBins + 1 + ( nExtentBytes > 262144 ? 256 : 0 );
	m_nBinWords = ( m_nBinCount + 63 ) / 64;
	m_nSummaryWords = ( m_nBinWords + 63 ) / 64;
	const uint64_t nIndexBytes = uint64_t( m_nBinWords + m_nSummaryWords ) * sizeof( uint64_t ) + uint64_t( m_nBinCount ) * sizeof( uint32_t );
	void *pMetadata = pSegment->getManager()->allocateMetadata( nDescriptorBytes + nBitBytes + nIndexBytes, alignof( uint64_t ), pSegment->getDomain() );
	if ( pMetadata == nullptr ) {
		return false;
	}
	m_pLiveStarts = reinterpret_cast<uint64_t *>( static_cast<uint8_t *>( pMetadata ) + nDescriptorBytes );
	m_pBinBits = reinterpret_cast<uint64_t *>( static_cast<uint8_t *>( pMetadata ) + nDescriptorBytes + nBitBytes );
	m_pBinSummary = m_pBinBits + m_nBinWords;
	m_pBinHeads = reinterpret_cast<uint32_t *>( m_pBinSummary + m_nSummaryWords );
	std::memset( m_pBinHeads, 0xff, m_nBinCount * sizeof( uint32_t ) );
	std::memset( m_pBinBits, 0, ( m_nBinWords + m_nSummaryWords ) * sizeof( uint64_t ) );
	m_iUncommitted = 0;
	m_pSegment = pSegment;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_pExtents = static_cast<SIRMediumPageExtent *>( pMetadata );
	m_nExtentCount = nCount;
	m_nCapacity = pSegment->getReservedBytes();
	m_nPageBytes = pSegment->getPageSize();
	m_nPendingExtent = SIR_NONE;
	m_nDeferred = 0;
	m_bPreviousFree = false;
	for ( uint32_t i = 0; i < DEFERRED_COUNT; ++i ) {
		m_Deferred[i] = SIR_NONE;
	}
	m_nExtentBytes = nExtentBytes;
	m_nExtentShift = 0;
	for ( uint32_t n = nExtentBytes; n > 1; n >>= 1 ) {
		++m_nExtentShift;
	}
	for ( uint32_t i = 0; i < nCount; ++i ) {
		m_pExtents[i] = { 0, 0, 0, false };
	}
	return true;
}

SIRBlock *SIRMediumPageAllocator::block( uint32_t nExtent, uint32_t nOffset ) const
{
	const uint64_t nGlobal = static_cast<uint64_t>( nExtent ) * m_nExtentBytes + nOffset;
	return m_ExternalHeaders.get( nGlobal, reinterpret_cast<SIRBlock *>( m_pBase + nGlobal ) );
}

uint32_t SIRMediumPageAllocator::sizeBin( uint32_t nBytes ) const
{
	const uint32_t nUnits = nBytes >> 4;
	if ( nUnits <= m_nExactBins ) {
		return nUnits;
	}
	const uint32_t nLog = SIRBitOps::lastBit32( nUnits );
	return m_nExactBins + 1 + nLog * 8 + ( ( nUnits >> ( nLog - 3 ) ) & 7 );
}

uint32_t SIRMediumPageAllocator::findBin( uint32_t nFirst ) const
{
	if ( nFirst >= m_nBinCount ) {
		return SIR_NONE;
	}
	uint32_t nWord = nFirst >> 6;
	const uint64_t nBits = m_pBinBits[nWord] & ( UINT64_MAX << ( nFirst & 63 ) );
	if ( nBits != 0 ) {
		return nWord * 64 + SIRBitOps::firstBit( nBits );
	}
	if ( ++nWord >= m_nBinWords ) {
		return SIR_NONE;
	}
	uint32_t nSummary = nWord >> 6;
	uint64_t nAvailable = m_pBinSummary[nSummary] & ( UINT64_MAX << ( nWord & 63 ) );
	while ( nAvailable == 0 ) {
		if ( ++nSummary == m_nSummaryWords ) {
			return SIR_NONE;
		}
		nAvailable = m_pBinSummary[nSummary];
	}
	nWord = nSummary * 64 + SIRBitOps::firstBit( nAvailable );
	return nWord * 64 + SIRBitOps::firstBit( m_pBinBits[nWord] );
}

uint32_t SIRMediumPageAllocator::blockIndex( uint32_t nExtent, uint32_t nOffset ) const
{
	return ( nExtent << ( m_nExtentShift - 4 ) ) + ( nOffset >> 4 );
}

SIRBlock *SIRMediumPageAllocator::blockFromIndex( uint32_t nIndex ) const
{
	const uint64_t nGlobal = uint64_t( nIndex ) * 16;
	return m_ExternalHeaders.get( nGlobal, reinterpret_cast<SIRBlock *>( m_pBase + nGlobal ) );
}

bool SIRMediumPageAllocator::ensureExtent( uint32_t nExtent )
{
	SIRMediumPageExtent& extent = m_pExtents[nExtent];
	if ( extent.bCommitted ) {
		return true;
	}
	if ( !m_pSegment->commit( static_cast<uint64_t>( nExtent ) * m_nExtentBytes, m_nExtentBytes ) ) {
		return false;
	}
	extent = { 0, 0, 0, true };
	*block( nExtent, 0 ) = { 0, m_nExtentBytes | SIR_FREE, SIR_NONE, SIR_NONE };
	insertFree( nExtent, 0 );
	return true;
}

void SIRMediumPageAllocator::removeFree( uint32_t nExtent, uint32_t nOffset )
{
	removeFree( block( nExtent, nOffset ) );
}

void SIRMediumPageAllocator::removeFree( SIRBlock *pBlock )
{
	if ( pBlock->nPrevFree == SIR_NONE ) {
		const uint32_t nBin = sizeBin( blockBytes( pBlock ) );
		m_pBinHeads[nBin] = pBlock->nNextFree;
		if ( pBlock->nNextFree == SIR_NONE ) {
			const uint32_t nWord = nBin >> 6;
			m_pBinBits[nWord] &= ~( uint64_t( 1 ) << ( nBin & 63 ) );
			if ( m_pBinBits[nWord] == 0 ) {
				m_pBinSummary[nWord >> 6] &= ~( uint64_t( 1 ) << ( nWord & 63 ) );
			}
		}
	} else {
		blockFromIndex( pBlock->nPrevFree )->nNextFree = pBlock->nNextFree;
	}
	if ( pBlock->nNextFree != SIR_NONE ) {
		blockFromIndex( pBlock->nNextFree )->nPrevFree = pBlock->nPrevFree;
	}
}

void SIRMediumPageAllocator::insertFree( uint32_t nExtent, uint32_t nOffset )
{
	SIRBlock *pBlock = block( nExtent, nOffset );
	const uint32_t nIndex = blockIndex( nExtent, nOffset );
	const uint32_t nBin = sizeBin( blockBytes( pBlock ) );
	pBlock->nSizeFlags |= SIR_FREE;
	pBlock->nNextFree = m_pBinHeads[nBin];
	pBlock->nPrevFree = SIR_NONE;
	if ( pBlock->nNextFree != SIR_NONE ) {
		blockFromIndex( pBlock->nNextFree )->nPrevFree = nIndex;
	} else {
		const uint32_t nWord = nBin >> 6;
		m_pBinBits[nWord] |= uint64_t( 1 ) << ( nBin & 63 );
		m_pBinSummary[nWord >> 6] |= uint64_t( 1 ) << ( nWord & 63 );
	}
	m_pBinHeads[nBin] = nIndex;
}

bool SIRMediumPageAllocator::ensureBlockBacked( uint32_t nExtent, uint32_t nOffset, uint32_t nBytes )
{
	const uint64_t nStart = static_cast<uint64_t>( nExtent ) * m_nExtentBytes + nOffset;
	const uint64_t nFirst = nStart / m_nPageBytes;
	const uint64_t nEnd = SIR_ROUND_UP_MULTIPLE( nStart + nBytes, m_nPageBytes ) / m_nPageBytes;
	const uint64_t nPages = nEnd - nFirst;
	const uint32_t nMissing = static_cast<uint32_t>( nPages - m_pSegment->countCommittedPages( nFirst, nPages ) );
	if ( nMissing == 0 ) {
		return true;
	}
	if ( !m_pSegment->commit( nFirst * m_nPageBytes, ( nEnd - nFirst ) * m_nPageBytes ) ) {
		return false;
	}
	m_pExtents[nExtent].nMissingPages -= nMissing;
	return true;
}

void *SIRMediumPageAllocator::tryAllocateBlock( uint32_t nIndex, uint32_t nBytes, uint32_t nAlignment )
{
	const uint64_t nGlobal = uint64_t( nIndex ) * 16;
	const uint32_t nExtent = static_cast<uint32_t>( nGlobal >> m_nExtentShift );
	const uint32_t n = static_cast<uint32_t>( nGlobal & ( m_nExtentBytes - 1 ) );
	SIRMediumPageExtent& extent = m_pExtents[nExtent];
	SIRBlock *pBlock = blockFromIndex( nIndex );
	const uintptr_t nStart = reinterpret_cast<uintptr_t>( m_pBase + nGlobal );
	const uintptr_t nUser = nAlignment <= 16 ? nStart + 16 : SIR_ALIGN_UP( nStart + 16, nAlignment );
	const uint64_t nUsed = SIR_ALIGN_UP( nUser - nStart + nBytes, 16ull );
	const uint32_t nSize = blockBytes( pBlock );
	if ( nUsed > nSize ) {
		return nullptr;
	}
	const uint32_t nPrev = pBlock->nPrevBytes;
	const uint32_t nFinal = nSize - nUsed >= 32 ? static_cast<uint32_t>( nUsed ) : nSize;
	const uint32_t nBacked = nFinal < nSize ? nFinal + sizeof( SIRBlock ) : nSize;
	if ( extent.nMissingPages != 0 && !ensureBlockBacked( nExtent, n, nBacked ) ) {
		return nullptr;
	}
	removeFree( pBlock );
	pBlock = m_ExternalHeaders.materialize( nGlobal, reinterpret_cast<SIRBlock *>( m_pBase + nGlobal ) );
	if ( nFinal < nSize ) {
		const uint32_t nTail = n + nFinal;
		*block( nExtent, nTail ) = { nFinal, ( nSize - nFinal ) | SIR_FREE, SIR_NONE, SIR_NONE };
		insertFree( nExtent, nTail );
	}
	*pBlock = { nPrev, nFinal, static_cast<uint32_t>( nUser - nStart ), 0 };
	if ( n + nSize < m_nExtentBytes ) {
		block( nExtent, n + nSize )->nPrevBytes = nSize == nFinal ? nFinal : nSize - nFinal;
	}
	std::memcpy( reinterpret_cast<void *>( nUser - 4 ), &n, 4 );
	m_pLiveStarts[nIndex >> 6] |= uint64_t( 1 ) << ( nIndex & 63 );
	++extent.nLive;
	++m_nLive;
	return reinterpret_cast<void *>( nUser );
}

void *SIRMediumPageAllocator::findFreeBlock( uint32_t nBytes, uint32_t nAlignment )
{
	const uint32_t nMinimum = SIR_ALIGN_UP( nBytes + 16, 16 );
	// Prefer a class that can satisfy every possible alignment padding.
	// Only inspect borderline classes if guaranteed-fit storage is absent.
	const uint32_t nFirst = sizeBin( nMinimum );
	const uint32_t nGuaranteed = sizeBin( nMinimum + ( nAlignment > 16 ? nAlignment - 16 : 0 ) );
	for ( uint32_t nBin = findBin( nGuaranteed ); nBin != SIR_NONE; nBin = findBin( nBin + 1 ) ) {
		for ( uint32_t i = m_pBinHeads[nBin]; i != SIR_NONE; i = blockFromIndex( i )->nNextFree ) {
			void *pMemory = tryAllocateBlock( i, nBytes, nAlignment );
			if ( pMemory != nullptr ) {
				return pMemory;
			}
		}
	}
	for ( uint32_t nBin = findBin( nFirst ); nBin != SIR_NONE && nBin < nGuaranteed; nBin = findBin( nBin + 1 ) ) {
		for ( uint32_t i = m_pBinHeads[nBin]; i != SIR_NONE; i = blockFromIndex( i )->nNextFree ) {
			void *pMemory = tryAllocateBlock( i, nBytes, nAlignment );
			if ( pMemory != nullptr ) {
				return pMemory;
			}
		}
	}
	return nullptr;
}

// Cold resize path: leave the previous free block alone because the reused
// allocation remains at its original address. Only the right neighbor can
// be consumed or joined with the new free tail.
bool SIRMediumPageAllocator::resizePendingBlock( uint32_t nExtent, uint32_t nOffset, uint32_t nUsed )
{
	SIRBlock *pBlock = block( nExtent, nOffset );
	const uint32_t nSize = blockBytes( pBlock );
	const uint32_t nNext = nOffset + nSize;
	uint32_t nTotal = nSize;
	if ( nNext < m_nExtentBytes && isFree( block( nExtent, nNext ) ) ) {
		nTotal += blockBytes( block( nExtent, nNext ) );
	}
	if ( nUsed > nTotal ) {
		return false;
	}
	const uint32_t nFinal = nTotal - nUsed >= 32 ? nUsed : nTotal;
	const uint32_t nBacked = nFinal != nTotal ? nFinal + sizeof( SIRBlock ) : nFinal;
	if ( m_pExtents[nExtent].nMissingPages != 0 && !ensureBlockBacked( nExtent, nOffset, nBacked ) ) {
		return false;
	}
	if ( nTotal != nSize ) {
		removeFree( nExtent, nNext );
		m_ExternalHeaders.discard( uint64_t( nExtent ) * m_nExtentBytes + nNext );
	}
	pBlock->nSizeFlags = nFinal;
	const uint32_t nTailSize = nTotal - nFinal;
	if ( nTailSize != 0 ) {
		const uint32_t nTail = nOffset + nFinal;
		*block( nExtent, nTail ) = { nFinal, nTailSize | SIR_FREE, SIR_NONE, SIR_NONE };
		insertFree( nExtent, nTail );
	}
	if ( nOffset + nTotal < m_nExtentBytes ) {
		block( nExtent, nOffset + nTotal )->nPrevBytes = nTailSize != 0 ? nTailSize : nFinal;
	}
	return true;
}

uint32_t SIRMediumPageAllocator::deferredClass( uint32_t nSize ) noexcept
{
	// Mix 16-byte units with their high bits: common page multiples
	// must not all collide in the same direct-mapped entry.
	const uint32_t nUnits = nSize >> 4;
	return ( nUnits ^ ( nUnits >> 5 ) ^ ( nUnits >> 9 ) ) & ( DEFERRED_COUNT - 1 );
}

void *SIRMediumPageAllocator::alloc( uint32_t nBytes, uint32_t nAlignment )
{
	if ( m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > m_nExtentBytes ||
		 static_cast<uint64_t>( nBytes ) + nAlignment + 32 > m_nExtentBytes ) {
		return nullptr;
	}
	m_bPreviousFree = false;
	const uint32_t nNaturalSize = SIR_ALIGN_UP( nBytes + 16, 16 );
	if ( nNaturalSize > SIR_RESIZE_LIMIT && m_nDeferred != 0 ) {
		const uint32_t iClass = deferredClass( nNaturalSize );
		const uint32_t nIndex = m_Deferred[iClass];
		if ( nIndex != SIR_NONE ) {
			SIRBlock *pBlock = blockFromIndex( nIndex );
			uint8_t *pUser = m_pBase + uint64_t( nIndex ) * 16 + 16;
			if ( blockBytes( pBlock ) == nNaturalSize && ( reinterpret_cast<uintptr_t>( pUser ) & ( nAlignment - 1 ) ) == 0 ) {
				m_Deferred[iClass] = SIR_NONE;
				--m_nDeferred;
				m_pLiveStarts[nIndex >> 6] |= uint64_t( 1 ) << ( nIndex & 63 );
				++m_pExtents[nIndex >> ( m_nExtentShift - 4 )].nLive;
				++m_nLive;
				return pUser;
			}
		}
	}
	if ( m_nPendingExtent != SIR_NONE ) {
		const uint32_t nExtent = m_nPendingExtent;
		const uint32_t nOffset = m_nPendingOffset;
		SIRBlock *pBlock = block( nExtent, nOffset );
		const uintptr_t nStart = reinterpret_cast<uintptr_t>( pBlock );
		const uintptr_t nUser = SIR_ALIGN_UP( nStart + 16, nAlignment );
		const uint64_t nUsed = SIR_ALIGN_UP( nUser - nStart + nBytes, 16ull );
		const uint32_t nSize = blockBytes( pBlock );
		// Avoid breaking up large extent runs for opportunistic reuse.
		const bool bExact = nUsed <= nSize && nSize - nUsed < 32;
		const bool bSmall = nSize <= SIR_RESIZE_LIMIT && nUsed <= SIR_RESIZE_LIMIT;
		if ( bExact || ( bSmall && resizePendingBlock( nExtent, nOffset, static_cast<uint32_t>( nUsed ) ) ) ) {
			const uint32_t nUserOffset = static_cast<uint32_t>( nUser - nStart );
			if ( pBlock->nNextFree != nUserOffset ) {
				pBlock->nNextFree = nUserOffset;
				std::memcpy( reinterpret_cast<void *>( nUser - 4 ), &nOffset, 4 );
			}
			const uint64_t nIndex = ( static_cast<uint64_t>( nExtent ) * m_nExtentBytes + nOffset ) / 16;
			m_pLiveStarts[nIndex >> 6] |= uint64_t( 1 ) << ( nIndex & 63 );
			++m_pExtents[nExtent].nLive;
			++m_nLive;
			m_nPendingExtent = SIR_NONE;
			return reinterpret_cast<void *>( nUser );
		}
		flushPending();
	}
	void *pMemory = findFreeBlock( nBytes, nAlignment );
	if ( pMemory != nullptr ) {
		return pMemory;
	}
	if ( m_nDeferred != 0 ) {
		flushDeferred();
		pMemory = findFreeBlock( nBytes, nAlignment );
		if ( pMemory != nullptr ) {
			return pMemory;
		}
	}
	while ( m_iUncommitted < m_nExtentCount && m_pExtents[m_iUncommitted].bCommitted ) {
		++m_iUncommitted;
	}
	if ( m_iUncommitted < m_nExtentCount && ensureExtent( m_iUncommitted ) ) {
		return tryAllocateBlock( blockIndex( m_iUncommitted++, 0 ), nBytes, nAlignment );
	}
	return nullptr;
}

bool SIRMediumPageAllocator::resolve( const void *pMemory, uint32_t *pExtent, uint32_t *pOffset, uint32_t *pUsable ) const
{
	if ( m_pSegment == nullptr || pMemory == nullptr ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( m_pBase );
	const uintptr_t nUser = reinterpret_cast<uintptr_t>( pMemory );
	if ( nUser < nBase + 16 || nUser - nBase >= m_nCapacity || ( nUser & 15 ) != 0 ) {
		return false;
	}
	const uint64_t nGlobal = nUser - nBase;
	const uint32_t nExtent = static_cast<uint32_t>( nGlobal >> m_nExtentShift );
	const uint32_t nInner = static_cast<uint32_t>( nGlobal & ( m_nExtentBytes - 1 ) );
	if ( !m_pExtents[nExtent].bCommitted || nInner < 16 || m_pExtents[nExtent].nLive == 0 ) {
		return false;
	}
	if ( m_pExtents[nExtent].nMissingPages != 0 && !m_pSegment->isPageCommitted( ( nGlobal - 4 ) / m_nPageBytes ) ) {
		return false;
	}
	uint32_t nOffset = SIR_NONE;
	std::memcpy( &nOffset, ( reinterpret_cast<const void *>( nUser - 4 ) ), 4 );
	if ( nOffset % 16 != 0 || nOffset > m_nExtentBytes - 32 || nOffset >= nInner ) {
		return false;
	}
	const uint64_t nIndex = ( static_cast<uint64_t>( nExtent ) * m_nExtentBytes + nOffset ) / 16;
	if ( ( m_pLiveStarts[nIndex >> 6] & ( uint64_t( 1 ) << ( nIndex & 63 ) ) ) == 0 ) {
		return false;
	}
	const SIRBlock *pBlock = block( nExtent, nOffset );
	const uint32_t nSize = blockBytes( pBlock );
	if ( isFree( pBlock ) || nSize < 32 || nSize > m_nExtentBytes - nOffset || nOffset + pBlock->nNextFree != nInner || nInner >= nOffset + nSize ) {
		return false;
	}
	if ( pExtent != nullptr ) {
		*pExtent = nExtent;
	}
	if ( pOffset != nullptr ) {
		*pOffset = nOffset;
	}
	if ( pUsable != nullptr ) {
		*pUsable = nOffset + nSize - nInner;
	}
	return true;
}

uint32_t SIRMediumPageAllocator::getUsableSize( const void *pMemory ) const
{
	uint32_t nSize = 0;
	return resolve( pMemory, nullptr, nullptr, &nSize ) ? nSize : 0;
}

bool SIRMediumPageAllocator::free( void *pMemory )
{
	uint32_t nExtent = 0, nOffset = 0;
	if ( !resolve( pMemory, &nExtent, &nOffset, nullptr ) ) {
		return false;
	}
	SIRMediumPageExtent& extent = m_pExtents[nExtent];
	const uint32_t nIndex = blockIndex( nExtent, nOffset );
	const SIRBlock *pBlock = block( nExtent, nOffset );
	const uint32_t nSize = blockBytes( pBlock );
	m_pLiveStarts[nIndex >> 6] &= ~( uint64_t( 1 ) << ( nIndex & 63 ) );
	--extent.nLive;
	--m_nLive;
	const bool bBurst = m_bPreviousFree;
	m_bPreviousFree = true;
	if ( bBurst && m_nDeferred != 0 ) {
		flushDeferred();
	}
	if ( !bBurst && nSize > SIR_RESIZE_LIMIT && pBlock->nNextFree == 16 ) {
		const uint32_t iClass = deferredClass( nSize );
		const uint32_t nPrevious = m_Deferred[iClass];
		m_Deferred[iClass] = nIndex;
		if ( nPrevious != SIR_NONE ) {
			const uint32_t nPreviousExtent = nPrevious >> ( m_nExtentShift - 4 );
			const uint32_t nPreviousOffset = ( nPrevious << 4 ) & ( m_nExtentBytes - 1 );
			coalesceFree( nPreviousExtent, nPreviousOffset );
		} else {
			++m_nDeferred;
		}
		return true;
	}
	flushPending();
	m_nPendingExtent = nExtent;
	m_nPendingOffset = nOffset;
	return true;
}

void SIRMediumPageAllocator::flushPending( void )
{
	if ( m_nPendingExtent == SIR_NONE ) {
		return;
	}
	const uint32_t nExtent = m_nPendingExtent;
	const uint32_t nOffset = m_nPendingOffset;
	m_nPendingExtent = SIR_NONE;
	coalesceFree( nExtent, nOffset );
}

void SIRMediumPageAllocator::flushDeferred( void )
{
	for ( uint32_t i = 0; i < DEFERRED_COUNT; ++i ) {
		const uint32_t nIndex = m_Deferred[i];
		if ( nIndex != SIR_NONE ) {
			m_Deferred[i] = SIR_NONE;
			coalesceFree( nIndex >> ( m_nExtentShift - 4 ), ( nIndex << 4 ) & ( m_nExtentBytes - 1 ) );
		}
	}
	m_nDeferred = 0;
}

void SIRMediumPageAllocator::coalesceFree( uint32_t nExtent, uint32_t nOffset )
{
	SIRBlock *pBlock = block( nExtent, nOffset );
	uint32_t nSize = blockBytes( pBlock );
	const uint32_t nPrev = pBlock->nPrevBytes;
	const uint32_t nNext = nOffset + nSize;
	if ( nNext < m_nExtentBytes ) {
		SIRBlock *pNext = block( nExtent, nNext );
		if ( isFree( pNext ) ) {
			nSize += blockBytes( pNext );
			removeFree( nExtent, nNext );
			m_ExternalHeaders.discard( uint64_t( nExtent ) * m_nExtentBytes + nNext );
		}
	}
	if ( nPrev != 0 ) {
		const uint32_t nBefore = nOffset - nPrev;
		SIRBlock *pPrevious = block( nExtent, nBefore );
		if ( isFree( pPrevious ) ) {
			removeFree( nExtent, nBefore );
			nOffset = nBefore;
			pBlock = pPrevious;
			nSize += nPrev;
		}
	}
	pBlock->nSizeFlags = nSize;
	if ( nOffset + nSize < m_nExtentBytes ) {
		block( nExtent, nOffset + nSize )->nPrevBytes = nSize;
	}
	insertFree( nExtent, nOffset );
}

uint64_t SIRMediumPageAllocator::trimEmptyPages( uint32_t nMaximumWarmPages )
{
	if ( m_pSegment == nullptr ) {
		return 0;
	}
	flushPending();
	flushDeferred();
	uint64_t nReleased = 0;
	uint32_t nWarm = 0;
	for ( uint32_t i = 0; i < m_nExtentCount; ++i ) {
		SIRMediumPageExtent& extent = m_pExtents[i];
		if ( !extent.bCommitted ) {
			continue;
		}
		if ( extent.nLive != 0 ) {
			const uint64_t nBase = static_cast<uint64_t>( i ) * m_nExtentBytes;
			for ( uint32_t n = 0; n < m_nExtentBytes; ) {
				SIRBlock *pBlock = block( i, n );
				const uint32_t nSize = blockBytes( pBlock );
				if ( isFree( pBlock ) ) {
					const uint64_t nStart = SIR_ROUND_UP_MULTIPLE( nBase + n + sizeof( SIRBlock ), m_nPageBytes );
					const uint64_t nEnd = ( nBase + n + nSize ) & ~( m_nPageBytes - 1 );
					const uint64_t nBefore = m_pSegment->getCommittedBytes();
					if ( nEnd > nStart ) {
						m_pSegment->decommit( nStart, nEnd - nStart );
					}
					m_ExternalHeaders.evacuate( nBase + n, nSize, *pBlock );
					const uint64_t nDelta = nBefore - m_pSegment->getCommittedBytes();
					extent.nMissingPages += static_cast<uint32_t>( nDelta / m_nPageBytes );
					nReleased += nDelta;
				}
				n += nSize;
			}
			continue;
		}
		if ( ++nWarm <= nMaximumWarmPages ) {
			continue;
		}
		const uint64_t nBefore = m_pSegment->getCommittedBytes();
		removeFree( i, 0 );
		if ( m_pSegment->decommit( static_cast<uint64_t>( i ) * m_nExtentBytes, m_nExtentBytes ) ) {
			m_ExternalHeaders.discard( uint64_t( i ) * m_nExtentBytes );
			extent = { 0, 0, 0, false };
			if ( i < m_iUncommitted ) {
				m_iUncommitted = i;
			}
			nReleased += nBefore - m_pSegment->getCommittedBytes();
		} else {
			insertFree( i, 0 );
		}
	}
	return nReleased;
}

bool SIRMediumPageAllocator::shutdown( void )
{
	if ( m_nLive != 0 ) {
		return false;
	}
	m_nPendingExtent = SIR_NONE;
	m_nDeferred = 0;
	m_ExternalHeaders.reset();
	m_pSegment = nullptr;
	m_pBase = nullptr;
	m_pExtents = nullptr;
	m_pLiveStarts = nullptr;
	m_pBinHeads = nullptr;
	m_pBinBits = nullptr;
	m_pBinSummary = nullptr;
	return true;
}

bool SIRMediumPageAllocator::enableExternalFreeHeaders( void )
{
	return m_pSegment != nullptr && m_ExternalHeaders.enable( m_pSegment );
}
