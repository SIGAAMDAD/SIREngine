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

#include <Core/Memory/Heaps/SIRHandleHeap.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <new>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>

#include <cstring>
#include <limits>
#include <Core/SIMD/SIRSIMD.h>

SIRHandleHeap::SIRHandleHeap( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_pHandles( nullptr ),
	  m_pCold( nullptr ),
	  m_nCapacity( 0 ),
	  m_nCommitted( 0 ),
	  m_nHighWater( 0 ),
	  m_nMaxHandles( 0 ),
	  m_nNextHandle( 0 ),
	  m_nFreeHandleHead( SIR_HANDLE_NONE ),
	  m_nLiveCount( 0 ),
	  m_nLifetimeGeneration( 1 ),
	  m_nExtentCapacity( 0 ),
	  m_nExtentCount( 0 )
{
}

uint32_t SIRHandleHeap::flatHashCount( uint32_t nSlots ) noexcept
{
	uint32_t nCount = 8;
	while ( nCount < nSlots * 2 ) {
		nCount <<= 1;
	}
	return nCount;
}

inline uint32_t SIRHandleHeap::flatHash( uint32_t nKey ) const noexcept
{
	return ( ( nKey >> 4 ) * 0x9e3779b1u ) >> m_nFlatHashShift;
}

template <bool bEnd>
inline uint32_t SIRHandleHeap::flatKey( uint32_t iSlot ) const noexcept
{
	return m_pExtentOffsets[iSlot] + ( bEnd ? m_pExtentSizes[iSlot] : 0 );
}

template <bool bEnd>
uint32_t SIRHandleHeap::findFlatBoundary( uint32_t nKey ) const noexcept
{
	const uint16_t *pTable = bEnd ? m_pFlatEnd : m_pFlatStart;
	const uint32_t nMask = m_nFlatHashCount - 1;
	uint32_t i = flatHash( nKey );
	while ( pTable[i] != SIR_FLAT_NONE ) {
		const uint32_t iSlot = pTable[i];
		if ( flatKey<bEnd>( iSlot ) == nKey ) {
			return iSlot;
		}
		i = ( i + 1 ) & nMask;
	}
	return SIR_EXTENT_NONE;
}

template <bool bEnd>
void SIRHandleHeap::linkFlatBoundary( uint32_t iSlot ) noexcept
{
	uint16_t *pTable = bEnd ? m_pFlatEnd : m_pFlatStart;
	const uint32_t nMask = m_nFlatHashCount - 1;
	uint32_t i = flatHash( flatKey<bEnd>( iSlot ) );
	while ( pTable[i] != SIR_FLAT_NONE ) {
		i = ( i + 1 ) & nMask;
	}
	pTable[i] = static_cast<uint16_t>( iSlot );
}

template <bool bEnd>
void SIRHandleHeap::unlinkFlatBoundary( uint32_t iSlot ) noexcept
{
	uint16_t *pTable = bEnd ? m_pFlatEnd : m_pFlatStart;
	const uint32_t nMask = m_nFlatHashCount - 1;
	uint32_t iHole = flatHash( flatKey<bEnd>( iSlot ) );
	while ( pTable[iHole] != iSlot ) {
		iHole = ( iHole + 1 ) & nMask;
	}
	// Backshift deletion keeps all probe chains valid without tombstones.
	for ( uint32_t i = ( iHole + 1 ) & nMask; pTable[i] != SIR_FLAT_NONE; i = ( i + 1 ) & nMask ) {
		const uint32_t iHome = flatHash( flatKey<bEnd>( pTable[i] ) );
		if ( ( ( i - iHome ) & nMask ) >= ( ( i - iHole ) & nMask ) ) {
			pTable[iHole] = pTable[i];
			iHole = i;
		}
	}
	pTable[iHole] = SIR_FLAT_NONE;
}

uint64_t SIRHandleHeap::getRequiredMetadataBytes( uint32_t nMaxHandles )
{
	const uint64_t nNodes = uint64_t( nMaxHandles ) + 1;
	const uint64_t nPages = ( nNodes + SIR_EXTENTS_PER_PAGE - 1 ) / SIR_EXTENTS_PER_PAGE;
	if ( nMaxHandles == 0 || nMaxHandles == UINT32_MAX ) {
		return 0;
	}
	const uint64_t nPageBytes = SIRVirtualMemory::getPageSize();
	const uint32_t nFlatCount = static_cast<uint32_t>( nNodes < SIR_FLAT_EXTENTS ? nNodes : SIR_FLAT_EXTENTS );
	const uint64_t nController = uint64_t( nMaxHandles ) * ( sizeof( SIRHandleDesc ) + sizeof( SIRHandleCold ) ) + nPages * sizeof( SIRHandleExtentNode * ) +
		uint64_t( nFlatCount ) * ( 2 * sizeof( uint32_t ) + 2 * sizeof( uint16_t ) ) + uint64_t( flatHashCount( nFlatCount ) ) * 2 * sizeof( uint16_t ) + 3 * 64;
	return SIR_ALIGN_UP( nController, nPageBytes ) + nPages * SIR_ALIGN_UP( SIR_EXTENTS_PER_PAGE * sizeof( SIRHandleExtentNode ), nPageBytes ) +
		   SIRPagedExtentIndex::getRequiredMetadataBytes( nMaxHandles + 1 );
}

bool SIRHandleHeap::init( SIRMemorySegment *pSegment, uint32_t nMaxHandles, uint32_t nSmallReserveBytes, const SIRSmallBlockHeapConfig& config )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || nMaxHandles == 0 || nMaxHandles == UINT32_MAX || pSegment->getReservedBytes() > UINT32_MAX - 15 ||
		 m_nGenerationSeed == 0 ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}
	const uint32_t nUsable = m_SmallHeap.initEmbedded( pSegment, nSmallReserveBytes, config );
	if ( nUsable == 0 ) {
		return false;
	}
	SIRMemoryManager *pManager = pSegment->getManager();
	const uint64_t nCapacity = static_cast<uint64_t>( nMaxHandles );
	const uint64_t nExtentBound = pSegment->getReservedBytes() / 32 + 2;
	const uint32_t nExtentCapacity = static_cast<uint32_t>( nExtentBound < nCapacity + 1 ? nExtentBound : nCapacity + 1 );
	const uint64_t nPages = ( uint64_t( nExtentCapacity ) + SIR_EXTENTS_PER_PAGE - 1 ) / SIR_EXTENTS_PER_PAGE;
	const uint32_t nFlatCount = nExtentCapacity < SIR_FLAT_EXTENTS ? nExtentCapacity : SIR_FLAT_EXTENTS;
	const uint64_t nColdOffset = SIR_ALIGN_UP( nCapacity * sizeof( SIRHandleDesc ), 64ull );
	const uint64_t nPagesOffset = SIR_ALIGN_UP( nColdOffset + nCapacity * sizeof( SIRHandleCold ), 64ull );
	const uint64_t nFlatOffset = SIR_ALIGN_UP( nPagesOffset + nPages * sizeof( SIRHandleExtentNode * ), 64ull );
	const uint32_t nHashCount = flatHashCount( nFlatCount );
	const uint64_t nController = nFlatOffset + uint64_t( nFlatCount ) * ( 2 * sizeof( uint32_t ) + 2 * sizeof( uint16_t ) ) + uint64_t( nHashCount ) * 2 * sizeof( uint16_t );
	uint8_t *pController = static_cast<uint8_t *>( pManager->allocateRecyclableMetadata( nController, pSegment->getDomain() ) );
	if ( pController == nullptr ) {
		return false;
	}
	SIRHandleDesc *pHandles = reinterpret_cast<SIRHandleDesc *>( pController );
	SIRHandleCold *pCold = reinterpret_cast<SIRHandleCold *>( pController + nColdOffset );
	SIRHandleExtentNode **pPages = reinterpret_cast<SIRHandleExtentNode **>( pController + nPagesOffset );
	uint32_t *pFlat = reinterpret_cast<uint32_t *>( pController + nFlatOffset );
	if ( !m_SizeIndex.init( pSegment, nExtentCapacity ) ) {
		pManager->releaseRecyclableMetadata( pController, nController, pSegment->getDomain() );
		return false;
	}
	m_nControllerBytes = nController;
	for ( uint32_t i = 0; i < nMaxHandles; ++i ) {
		pHandles[i].nGeneration = m_nGenerationSeed;
		pHandles[i].nStatePin = 0;
	}
	m_nCommitted = 0;
	m_nPendingBytes = 0;
	m_nHighWater = 0;
	m_nNextHandle = 0;
	m_nCompactionCursor = 0;
	m_nCompactionSearchOffset = 0;
	m_nCompactionGeneration = 0;
	m_nFreeHandleHead = SIR_HANDLE_NONE;
	m_nLiveCount = 0;
	m_nExtentProvisioned = 0;
	m_nMovableLive = 0;
	m_bSortedValid = false;
	m_nMissingPages = 0;
	m_pSegment = pSegment;
	m_nPageBytes = pSegment->getPageSize();
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_pHandles = pHandles;
	m_pCold = pCold;
	m_pExtentPages = pPages;
	m_pExtentOffsets = pFlat;
	m_pExtentSizes = pFlat + nFlatCount;
	m_pFlatNext = reinterpret_cast<uint16_t *>( pFlat + nFlatCount * 2 );
	m_pFlatPrevious = m_pFlatNext + nFlatCount;
	m_pFlatStart = m_pFlatPrevious + nFlatCount;
	m_pFlatEnd = m_pFlatStart + nHashCount;
	m_nFlatHashCount = nHashCount;
	m_nFlatHashShift = 32 - SIRBitOps::lastBit32( nHashCount );
	resetExtentIndex();
	m_nMaxHandles = nMaxHandles;
	m_nExtentCapacity = nExtentCapacity;
	m_nCapacity = nUsable;
	m_bAutoSmallReserve = nSmallReserveBytes == SIRSmallBlockHeap::AUTO_RESERVE;
	claim.retain();
	return true;
}

bool SIRHandleHeap::configurePinnedSegment( SIRMemorySegment *pSegment )
{
	if ( m_pSegment == nullptr || pSegment == nullptr || m_pPinnedHeap != nullptr ) {
		return false;
	}
	if ( pSegment == m_pSegment || pSegment->getManager() != m_pSegment->getManager() || pSegment->getDomain() != m_pSegment->getDomain() ||
		 pSegment->getReservedBytes() > UINT32_MAX - m_pSegment->getReservedBytes() ) {
		return false;
	}
	void *pStorage = m_pSegment->getManager()->allocateRecyclableMetadata( sizeof( SIRFreeListAllocator ), m_pSegment->getDomain() );
	if ( pStorage == nullptr ) {
		return false;
	}
	SIRFreeListAllocator *pHeap = new ( pStorage ) SIRFreeListAllocator();
	if ( !pHeap->init( pSegment ) ) {
		pHeap->~SIRFreeListAllocator();
		m_pSegment->getManager()->releaseRecyclableMetadata( pHeap, sizeof( SIRFreeListAllocator ), m_pSegment->getDomain() );
		return false;
	}
	m_pPinnedBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_pPinnedHeap = pHeap;
	return true;
}

void *SIRHandleHeap::allocPinned( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle )
{
	if ( m_pPinnedHeap == nullptr || pHandle == nullptr || nBytes == 0 ) {
		return nullptr;
	}
	if ( !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > m_nPageBytes ) {
		return nullptr;
	}
	if ( m_nFreeHandleHead == SIR_HANDLE_NONE && m_nNextHandle == m_nMaxHandles ) {
		return nullptr;
	}
	void *pMemory = m_pPinnedHeap->alloc( nBytes, nAlignment );
	if ( pMemory == nullptr ) {
		return nullptr;
	}
	uint32_t nIndex = SIR_HANDLE_NONE;
	if ( !acquireHandle( &nIndex ) ) {
		m_pPinnedHeap->free( pMemory );
		return nullptr;
	}
	SIRHandleDesc& desc = m_pHandles[nIndex];
	desc.nBlockOffset = SIR_HANDLE_NONE;
	desc.nUserOffset = static_cast<uint32_t>( static_cast<uint8_t *>( pMemory ) - m_pPinnedBase );
	desc.nStatePin = 3 | alignmentState( nAlignment );
	m_pCold[nIndex] = { 0, nBytes, SIR_HANDLE_NONE };
	++m_nLiveCount;
	*pHandle = { nIndex, desc.nGeneration };
	return pMemory;
}

SIRHandleDesc *SIRHandleHeap::validate( SIRMemoryHandle handle ) const
{
	if ( m_pHandles == nullptr || handle.nIndex >= m_nNextHandle ) {
		return nullptr;
	}
	SIRHandleDesc *pDesc = m_pHandles + handle.nIndex;
	return ( pDesc->nStatePin & 1 ) != 0 && pDesc->nGeneration == handle.nGeneration ? pDesc : nullptr;
}

bool SIRHandleHeap::acquireHandle( uint32_t *pIndex )
{
	if ( m_nFreeHandleHead != SIR_HANDLE_NONE ) {
		*pIndex = m_nFreeHandleHead;
		m_nFreeHandleHead = m_pHandles[*pIndex].nBlockOffset;
		return true;
	}
	if ( m_nNextHandle >= m_nMaxHandles ) {
		return false;
	}
	*pIndex = m_nNextHandle++;
	return true;
}

void SIRHandleHeap::recycleHandle( uint32_t nIndex )
{
	SIRHandleDesc& desc = m_pHandles[nIndex];
	desc.nStatePin = 0;
	++desc.nGeneration;
	if ( desc.nGeneration != 0 ) {
		desc.nBlockOffset = m_nFreeHandleHead;
		m_nFreeHandleHead = nIndex;
	}
}

uint32_t SIRHandleHeap::alignmentState( uint32_t nAlignment )
{
#if defined( _MSC_VER )
	unsigned long nLog = 0;
	_BitScanForward( &nLog, nAlignment );
#else
	const uint32_t nLog = static_cast<uint32_t>( __builtin_ctz( nAlignment ) );
#endif
	return static_cast<uint32_t>( nLog ) << 17;
}

uint32_t SIRHandleHeap::pinCount( const SIRHandleDesc& desc )
{
	return ( desc.nStatePin >> 1 ) & std::numeric_limits<uint16_t>::max();
}

uint32_t SIRHandleHeap::handleAlignment( const SIRHandleDesc& desc )
{
	return 1u << ( desc.nStatePin >> 17 );
}

SIRHandleExtentNode& SIRHandleHeap::extentNode( uint32_t nIndex ) const
{
	return m_pExtentPages[nIndex / SIR_EXTENTS_PER_PAGE][nIndex % SIR_EXTENTS_PER_PAGE];
}

bool SIRHandleHeap::provisionExtents( uint32_t nRequired )
{
	if ( nRequired <= SIR_FLAT_EXTENTS ) {
		return true;
	}
	if ( !m_SizeIndex.reserve( nRequired ) ) {
		return false;
	}
	if ( nRequired <= m_nExtentProvisioned ) {
		return true;
	}
	if ( nRequired > m_nExtentCapacity ) {
		nRequired = m_nExtentCapacity;
	}
	while ( m_nExtentProvisioned < nRequired ) {
		const uint32_t nPage = m_nExtentProvisioned / SIR_EXTENTS_PER_PAGE;
		SIRHandleExtentNode *pPage = static_cast<SIRHandleExtentNode *>(
			m_pSegment->getManager()->allocateRecyclableMetadata( SIR_EXTENTS_PER_PAGE * sizeof( SIRHandleExtentNode ), m_pSegment->getDomain() ) );
		if ( pPage == nullptr ) {
			return false;
		}
		m_pExtentPages[nPage] = pPage;
		m_nExtentProvisioned += SIR_EXTENTS_PER_PAGE;
	}
	return true;
}

void SIRHandleHeap::resetExtentIndex( void )
{
	m_nExtentCount = 0;
	m_nCompactionSearchOffset = 0;
	m_nFlatHighWater = 0;
	m_iFlatFree = SIR_HANDLE_NONE;
	std::memset( m_pFlatStart, 0xff, m_nFlatHashCount * sizeof( uint16_t ) );
	std::memset( m_pFlatEnd, 0xff, m_nFlatHashCount * sizeof( uint16_t ) );
	std::memset( m_szFlatBinHeads, 0xff, sizeof( m_szFlatBinHeads ) );
	std::memset( m_szFlatBinBits, 0, sizeof( m_szFlatBinBits ) );
	m_nNextExtent = 0;
	m_nFreeExtentHead = SIR_EXTENT_NONE;
	m_nAddressRoot = SIR_EXTENT_NONE;
	m_SizeIndex.reset();
	m_bTreeExtents = false;
}

void SIRHandleHeap::promoteExtents( void )
{
	m_nExtentCount = 0;
	m_bTreeExtents = true;
	m_nCompactionSearchOffset = 0;
	for ( uint32_t i = 0; i < m_nFlatHighWater; ++i ) {
		if ( m_pExtentSizes[i] == 0 ) {
			continue;
		}
		const uint32_t nIndex = acquireExtent();
		SIRHandleExtentNode& node = extentNode( nIndex );
		node.nOffset = m_pExtentOffsets[i];
		node.nBytes = m_pExtentSizes[i];
		treeInsert<false>( nIndex );
		m_SizeIndex.insert( extentSizeKey( nIndex ), nIndex );
	}
}

void SIRHandleHeap::demoteExtents( void )
{
	uint32_t nCount = 0;
	for ( uint32_t i = treeFirst<false>( m_nAddressRoot ); i != SIR_EXTENT_NONE; i = treeNext<false>( i ) ) {
		const SIRHandleExtentNode& node = extentNode( i );
		m_pExtentOffsets[nCount] = node.nOffset;
		m_pExtentSizes[nCount] = node.nBytes;
		++nCount;
	}
	resetExtentIndex();
	m_nExtentCount = nCount;
	m_nFlatHighWater = nCount;
	m_nCompactionSearchOffset = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		linkFlatBin( i );
		linkFlatBoundary<false>( i );
		linkFlatBoundary<true>( i );
	}
}

uint32_t SIRHandleHeap::extentOffset( uint32_t nIndex ) const
{
	return m_bTreeExtents ? extentNode( nIndex ).nOffset : m_pExtentOffsets[nIndex];
}

uint32_t SIRHandleHeap::extentBytes( uint32_t nIndex ) const
{
	return m_bTreeExtents ? extentNode( nIndex ).nBytes : m_pExtentSizes[nIndex];
}

void SIRHandleHeap::unlinkTreeExtent( uint32_t nIndex )
{
	m_SizeIndex.remove( extentSizeKey( nIndex ) );
	treeRemove<false>( nIndex );
}

void SIRHandleHeap::consumeExtent( uint32_t nIndex, uint32_t nBytes )
{
	if ( nBytes == extentBytes( nIndex ) ) {
		removeExtent( nIndex );
		return;
	}
	if ( m_bTreeExtents ) {
		m_SizeIndex.remove( extentSizeKey( nIndex ) );
		SIRHandleExtentNode& node = extentNode( nIndex );
		node.nOffset += nBytes;
		node.nBytes -= nBytes;
		// No other extent can be inside this extent; address ordering is unchanged.
		m_SizeIndex.insert( extentSizeKey( nIndex ), nIndex );
	} else {
		consumeFlatSlot( nIndex, nBytes );
	}
}

// The size-bin lookup returns a stable physical slot, not an address position.
// Splitting a free extent therefore never searches or shifts the address index.
void SIRHandleHeap::consumeFlatSlot( uint32_t iSlot, uint32_t nBytes )
{
	if ( nBytes == m_pExtentSizes[iSlot] ) {
		removeExtent( iSlot );
		return;
	}
	unlinkFlatBoundary<false>( iSlot );
	m_pExtentOffsets[iSlot] += nBytes;
	resizeFlatSlot( iSlot, m_pExtentSizes[iSlot] - nBytes );
	linkFlatBoundary<false>( iSlot );
}

void SIRHandleHeap::treeNeighbors( uint32_t nOffset, uint32_t *pPrevious, uint32_t *pNext ) const
{
	*pPrevious = SIR_EXTENT_NONE;
	*pNext = SIR_EXTENT_NONE;
	uint32_t nCurrent = m_nAddressRoot;
	while ( nCurrent != SIR_EXTENT_NONE ) {
		if ( extentNode( nCurrent ).nOffset < nOffset ) {
			*pPrevious = nCurrent;
			nCurrent = getLinks<false>( nCurrent ).nRight;
		} else {
			*pNext = nCurrent;
			nCurrent = getLinks<false>( nCurrent ).nLeft;
		}
	}
}

uint32_t SIRHandleHeap::acquireExtent( void )
{
	if ( m_nFreeExtentHead != SIR_EXTENT_NONE ) {
		const uint32_t nIndex = m_nFreeExtentHead;
		m_nFreeExtentHead = extentNode( nIndex ).address.nLeft;
		++m_nExtentCount;
		return nIndex;
	}
	if ( m_nNextExtent >= m_nExtentProvisioned ) {
		return SIR_EXTENT_NONE;
	}
	++m_nExtentCount;
	return m_nNextExtent++;
}

void SIRHandleHeap::recycleExtent( uint32_t nIndex )
{
	extentNode( nIndex ).address.nLeft = m_nFreeExtentHead;
	m_nFreeExtentHead = nIndex;
	--m_nExtentCount;
}

template <bool bSizeTree>
SIRHandleExtentLinks& SIRHandleHeap::getLinks( uint32_t nIndex )
{
	static_assert( !bSizeTree, "Address AVL only" );
	return extentNode( nIndex ).address;
}

template <bool bSizeTree>
const SIRHandleExtentLinks& SIRHandleHeap::getLinks( uint32_t nIndex ) const
{
	static_assert( !bSizeTree, "Address AVL only" );
	return extentNode( nIndex ).address;
}

template <bool bSizeTree>
uint32_t& SIRHandleHeap::root( void )
{
	static_assert( !bSizeTree, "Address AVL only" );
	return m_nAddressRoot;
}

template <bool bSizeTree>
uint32_t SIRHandleHeap::rootValue( void ) const
{
	static_assert( !bSizeTree, "Address AVL only" );
	return m_nAddressRoot;
}

template <bool bSizeTree>
uint8_t SIRHandleHeap::treeHeight( uint32_t nNode ) const
{
	if ( nNode == SIR_EXTENT_NONE ) {
		return 0;
	}
	const SIRHandleExtentLinks& links = getLinks<bSizeTree>( nNode );
	return static_cast<uint8_t>( links.nHeightLow | ( links.nHeightHigh << 4 ) );
}

template <bool bSizeTree>
void SIRHandleHeap::updateHeight( uint32_t nNode )
{
	SIRHandleExtentLinks& links = getLinks<bSizeTree>( nNode );
	const uint8_t nLeft = treeHeight<bSizeTree>( links.nLeft );
	const uint8_t nRight = treeHeight<bSizeTree>( links.nRight );
	const uint32_t nHeight = ( nLeft > nRight ? nLeft : nRight ) + 1;
	links.nHeightLow = nHeight & 15;
	links.nHeightHigh = nHeight >> 4;
}

template <bool bSizeTree>
void SIRHandleHeap::replaceNode( uint32_t nNode, uint32_t nReplacement )
{
	const uint32_t nParent = getLinks<bSizeTree>( nNode ).nParent;
	if ( nParent == SIR_EXTENT_NONE ) {
		root<bSizeTree>() = nReplacement;
	} else if ( getLinks<bSizeTree>( nParent ).nLeft == nNode ) {
		getLinks<bSizeTree>( nParent ).nLeft = nReplacement;
	} else {
		getLinks<bSizeTree>( nParent ).nRight = nReplacement;
	}
	if ( nReplacement != SIR_EXTENT_NONE ) {
		getLinks<bSizeTree>( nReplacement ).nParent = nParent;
	}
}

template <bool bSizeTree>
uint32_t SIRHandleHeap::rotateLeft( uint32_t nNode )
{
	const uint32_t nNewRoot = getLinks<bSizeTree>( nNode ).nRight;
	const uint32_t nMiddle = getLinks<bSizeTree>( nNewRoot ).nLeft;
	replaceNode<bSizeTree>( nNode, nNewRoot );
	getLinks<bSizeTree>( nNewRoot ).nLeft = nNode;
	getLinks<bSizeTree>( nNode ).nParent = nNewRoot;
	getLinks<bSizeTree>( nNode ).nRight = nMiddle;
	if ( nMiddle != SIR_EXTENT_NONE ) {
		getLinks<bSizeTree>( nMiddle ).nParent = nNode;
	}
	updateHeight<bSizeTree>( nNode );
	updateHeight<bSizeTree>( nNewRoot );
	return nNewRoot;
}

template <bool bSizeTree>
uint32_t SIRHandleHeap::rotateRight( uint32_t nNode )
{
	const uint32_t nNewRoot = getLinks<bSizeTree>( nNode ).nLeft;
	const uint32_t nMiddle = getLinks<bSizeTree>( nNewRoot ).nRight;
	replaceNode<bSizeTree>( nNode, nNewRoot );
	getLinks<bSizeTree>( nNewRoot ).nRight = nNode;
	getLinks<bSizeTree>( nNode ).nParent = nNewRoot;
	getLinks<bSizeTree>( nNode ).nLeft = nMiddle;
	if ( nMiddle != SIR_EXTENT_NONE ) {
		getLinks<bSizeTree>( nMiddle ).nParent = nNode;
	}
	updateHeight<bSizeTree>( nNode );
	updateHeight<bSizeTree>( nNewRoot );
	return nNewRoot;
}

template <bool bSizeTree>
void SIRHandleHeap::rebalance( uint32_t nNode )
{
	while ( nNode != SIR_EXTENT_NONE ) {
		SIRHandleExtentLinks& links = getLinks<bSizeTree>( nNode );
		const uint32_t nOldHeight = links.nHeightLow | ( links.nHeightHigh << 4 );
		const uint32_t nLeftHeight = treeHeight<bSizeTree>( links.nLeft );
		const uint32_t nRightHeight = treeHeight<bSizeTree>( links.nRight );
		const int nBalance = static_cast<int>( nLeftHeight ) - static_cast<int>( nRightHeight );
		const uint32_t nHeight = ( nLeftHeight > nRightHeight ? nLeftHeight : nRightHeight ) + 1;
		if ( nBalance >= -1 && nBalance <= 1 && nHeight == nOldHeight ) {
			return;
		}
		links.nHeightLow = nHeight & 15;
		links.nHeightHigh = nHeight >> 4;
		if ( nBalance > 1 ) {
			const SIRHandleExtentLinks& left = getLinks<bSizeTree>( links.nLeft );
			if ( treeHeight<bSizeTree>( left.nRight ) > treeHeight<bSizeTree>( left.nLeft ) ) {
				rotateLeft<bSizeTree>( links.nLeft );
			}
			nNode = rotateRight<bSizeTree>( nNode );
		} else if ( nBalance < -1 ) {
			const SIRHandleExtentLinks& right = getLinks<bSizeTree>( links.nRight );
			if ( treeHeight<bSizeTree>( right.nLeft ) > treeHeight<bSizeTree>( right.nRight ) ) {
				rotateRight<bSizeTree>( links.nRight );
			}
			nNode = rotateLeft<bSizeTree>( nNode );
		}
		nNode = getLinks<bSizeTree>( nNode ).nParent;
	}
}

template <bool bSizeTree>
void SIRHandleHeap::treeInsert( uint32_t nIndex )
{
	SIRHandleExtentNode& node = extentNode( nIndex );
	SIRHandleExtentLinks& links = node.address;
	links.nLeft = SIR_EXTENT_NONE;
	links.nRight = SIR_EXTENT_NONE;
	links.nParent = SIR_EXTENT_NONE;
	links.nHeightLow = 1;
	links.nHeightHigh = 0;
	const uint32_t nOffset = node.nOffset;
	const uint32_t nBytes = node.nBytes;
	uint32_t nParent = SIR_EXTENT_NONE;
	uint32_t nCurrent = rootValue<bSizeTree>();
	bool bLeft = false;
	while ( nCurrent != SIR_EXTENT_NONE ) {
		nParent = nCurrent;
		const SIRHandleExtentNode& current = extentNode( nCurrent );
		const SIRHandleExtentLinks& children = current.address;
		bLeft = bSizeTree && nBytes != current.nBytes ? nBytes < current.nBytes : nOffset < current.nOffset;
		nCurrent = bLeft ? children.nLeft : children.nRight;
	}
	if ( nParent == SIR_EXTENT_NONE ) {
		root<bSizeTree>() = nIndex;
		return;
	}
	links.nParent = nParent;
	if ( bLeft ) {
		getLinks<bSizeTree>( nParent ).nLeft = nIndex;
	} else {
		getLinks<bSizeTree>( nParent ).nRight = nIndex;
	}
	rebalance<bSizeTree>( nParent );
}

template <bool bSizeTree>
uint32_t SIRHandleHeap::treeFirst( uint32_t nNode ) const
{
	while ( nNode != SIR_EXTENT_NONE && getLinks<bSizeTree>( nNode ).nLeft != SIR_EXTENT_NONE ) {
		nNode = getLinks<bSizeTree>( nNode ).nLeft;
	}
	return nNode;
}

template <bool bSizeTree>
uint32_t SIRHandleHeap::treeLast( uint32_t nNode ) const
{
	while ( nNode != SIR_EXTENT_NONE && getLinks<bSizeTree>( nNode ).nRight != SIR_EXTENT_NONE ) {
		nNode = getLinks<bSizeTree>( nNode ).nRight;
	}
	return nNode;
}

template <bool bSizeTree>
uint32_t SIRHandleHeap::treeNext( uint32_t nIndex ) const
{
	if ( getLinks<bSizeTree>( nIndex ).nRight != SIR_EXTENT_NONE ) {
		return treeFirst<bSizeTree>( getLinks<bSizeTree>( nIndex ).nRight );
	}
	uint32_t nParent = getLinks<bSizeTree>( nIndex ).nParent;
	while ( nParent != SIR_EXTENT_NONE && getLinks<bSizeTree>( nParent ).nRight == nIndex ) {
		nIndex = nParent;
		nParent = getLinks<bSizeTree>( nIndex ).nParent;
	}
	return nParent;
}

template <bool bSizeTree>
void SIRHandleHeap::treeRemove( uint32_t nIndex )
{
	const SIRHandleExtentLinks links = getLinks<bSizeTree>( nIndex );
	if ( links.nLeft == SIR_EXTENT_NONE || links.nRight == SIR_EXTENT_NONE ) {
		const uint32_t nChild = links.nLeft != SIR_EXTENT_NONE ? links.nLeft : links.nRight;
		replaceNode<bSizeTree>( nIndex, nChild );
		rebalance<bSizeTree>( links.nParent );
		return;
	}

	const uint32_t nSuccessor = treeFirst<bSizeTree>( links.nRight );
	const uint32_t nSuccessorParent = getLinks<bSizeTree>( nSuccessor ).nParent;
	uint32_t nRebalanceFrom = nSuccessor;
	if ( nSuccessorParent != nIndex ) {
		const uint32_t nSuccessorRight = getLinks<bSizeTree>( nSuccessor ).nRight;
		replaceNode<bSizeTree>( nSuccessor, nSuccessorRight );
		getLinks<bSizeTree>( nSuccessor ).nRight = links.nRight;
		getLinks<bSizeTree>( links.nRight ).nParent = nSuccessor;
		nRebalanceFrom = nSuccessorParent;
	}
	replaceNode<bSizeTree>( nIndex, nSuccessor );
	getLinks<bSizeTree>( nSuccessor ).nLeft = links.nLeft;
	getLinks<bSizeTree>( links.nLeft ).nParent = nSuccessor;
	getLinks<bSizeTree>( nSuccessor ).nHeightLow = links.nHeightLow;
	getLinks<bSizeTree>( nSuccessor ).nHeightHigh = links.nHeightHigh;
	rebalance<bSizeTree>( nRebalanceFrom );
}

bool SIRHandleHeap::insertTreeExtent( uint32_t nOffset, uint32_t nBytes )
{
	if ( nBytes == 0 ) {
		return true;
	}
	uint32_t nPrevious = SIR_EXTENT_NONE;
	uint32_t nNext = SIR_EXTENT_NONE;
	uint32_t nCurrent = m_nAddressRoot;
	while ( nCurrent != SIR_EXTENT_NONE ) {
		if ( extentNode( nCurrent ).nOffset < nOffset ) {
			nPrevious = nCurrent;
			nCurrent = getLinks<false>( nCurrent ).nRight;
		} else {
			nNext = nCurrent;
			nCurrent = getLinks<false>( nCurrent ).nLeft;
		}
	}

	const bool bMergePrevious =
		nPrevious != SIR_EXTENT_NONE && ( static_cast<uint64_t>( extentNode( nPrevious ).nOffset ) ) + extentNode( nPrevious ).nBytes == nOffset;
	const bool bMergeNext = nNext != SIR_EXTENT_NONE && static_cast<uint64_t>( nOffset ) + nBytes == extentNode( nNext ).nOffset;
	if ( bMergePrevious ) {
		// Offset of the left extent stays unchanged. Only its size index
		// must be updated; retain its existing address-tree position.
		m_SizeIndex.remove( extentSizeKey( nPrevious ) );
		extentNode( nPrevious ).nBytes += nBytes;
		if ( bMergeNext ) {
			unlinkTreeExtent( nNext );
			extentNode( nPrevious ).nBytes += extentNode( nNext ).nBytes;
			recycleExtent( nNext );
		}
		m_SizeIndex.insert( extentSizeKey( nPrevious ), nPrevious );
		return true;
	}
	if ( bMergeNext ) {
		// The extent grows into the immediately preceding gap, so its
		// relative address-tree position cannot change.
		m_SizeIndex.remove( extentSizeKey( nNext ) );
		extentNode( nNext ).nOffset = nOffset;
		extentNode( nNext ).nBytes += nBytes;
		m_SizeIndex.insert( extentSizeKey( nNext ), nNext );
		return true;
	}
	const uint32_t nNew = acquireExtent();
	if ( nNew == SIR_EXTENT_NONE ) {
		return false;
	}
	extentNode( nNew ).nOffset = nOffset;
	extentNode( nNew ).nBytes = nBytes;
	treeInsert<false>( nNew );
	m_SizeIndex.insert( extentSizeKey( nNew ), nNew );
	return true;
}

uint64_t SIRHandleHeap::extentSizeKey( uint32_t nIndex ) const
{
	const SIRHandleExtentNode& entry = extentNode( nIndex );
	return ( uint64_t( entry.nBytes ) << 32 ) | entry.nOffset;
}

uint32_t SIRHandleHeap::findTreeExtent( uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const
{
	const uint64_t nMinimum = ( uint64_t( nBytes ) + 15 ) & ~15ull;
	if ( nMinimum > m_nCapacity ) {
		return SIR_EXTENT_NONE;
	}
	SIRPagedExtentIndex::Cursor cursor;
	uint32_t nCandidate = m_SizeIndex.lowerBound( nMinimum << 32, cursor );
	if ( nCandidate == SIRPagedExtentIndex::INVALID ) {
		return SIR_EXTENT_NONE;
	}
	if ( nAlignment <= 16 && nCandidate != SIRPagedExtentIndex::INVALID ) {
		*pUserOffset = extentNode( nCandidate ).nOffset;
		*pBlockBytes = static_cast<uint32_t>( nMinimum );
		return nCandidate;
	}
	while ( nCandidate != SIRPagedExtentIndex::INVALID ) {
		const SIRHandleExtentNode& entry = extentNode( nCandidate );
		const uint32_t nOffset = entry.nOffset;
		const uint32_t nSize = entry.nBytes;
		const uint32_t nPadding = ( 0u - nOffset ) & ( nAlignment - 1 );
		const uint32_t nSlack = nSize - static_cast<uint32_t>( nMinimum );
		if ( nPadding <= nSlack ) {
			*pUserOffset = nOffset + nPadding;
			*pBlockBytes = static_cast<uint32_t>( nMinimum ) + nPadding;
			return nCandidate;
		}
		// Equal-size extents are ordered by offset. Until the next alignment
		// boundary minus the spare bytes, no extent of this size can fit.
		// Short skips stay on the leaf cursor; large skips seek directly.
		const uint32_t nSkip = nPadding - nSlack;
		if ( nSkip >= 128 ) {
			const uint64_t nTarget = uint64_t( nOffset ) + nSkip;
			const uint64_t nKey = nTarget <= UINT32_MAX ? ( uint64_t( nSize ) << 32 ) | nTarget : uint64_t( nSize + 1 ) << 32;
			nCandidate = m_SizeIndex.lowerBound( nKey, cursor );
		} else {
			nCandidate = m_SizeIndex.next( cursor );
		}
	}
	return SIR_EXTENT_NONE;
}

void SIRHandleHeap::removeExtent( uint32_t nIndex )
{
	if ( m_bTreeExtents ) {
		unlinkTreeExtent( nIndex );
		recycleExtent( nIndex );
		if ( m_nExtentCount == 0 ) {
			resetExtentIndex();
		}
		return;
	}
	const uint32_t iSlot = nIndex;
	unlinkFlatBin( iSlot );
	unlinkFlatBoundary<false>( iSlot );
	unlinkFlatBoundary<true>( iSlot );
	--m_nExtentCount;
	if ( m_nExtentCount == 0 ) {
		m_nFlatHighWater = 0;
		m_iFlatFree = SIR_HANDLE_NONE;
		m_nCompactionSearchOffset = 0;
		return;
	}
	m_pExtentSizes[iSlot] = 0;
	m_pExtentOffsets[iSlot] = m_iFlatFree;
	m_iFlatFree = iSlot;
}

bool SIRHandleHeap::insertExtent( uint32_t nOffset, uint32_t nBytes )
{
	if ( m_bTreeExtents ) {
		return insertTreeExtent( nOffset, nBytes );
	}
	if ( nBytes == 0 ) {
		return true;
	}
	const uint32_t iPrevious = findFlatBoundary<true>( nOffset );
	const uint32_t iNext = findFlatBoundary<false>( nOffset + nBytes );
	if ( iPrevious != SIR_EXTENT_NONE ) {
		uint32_t nMerged = m_pExtentSizes[iPrevious] + nBytes;
		unlinkFlatBoundary<true>( iPrevious );
		if ( iNext != SIR_EXTENT_NONE ) {
			nMerged += m_pExtentSizes[iNext];
			removeExtent( iNext );
		}
		resizeFlatSlot( iPrevious, nMerged );
		linkFlatBoundary<true>( iPrevious );
		return true;
	}
	if ( iNext != SIR_EXTENT_NONE ) {
		unlinkFlatBoundary<false>( iNext );
		m_pExtentOffsets[iNext] = nOffset;
		resizeFlatSlot( iNext, m_pExtentSizes[iNext] + nBytes );
		linkFlatBoundary<false>( iNext );
		return true;
	}
	if ( m_nExtentCount == m_nExtentCapacity ) {
		return false;
	}
	if ( m_nExtentCount == SIR_FLAT_EXTENTS ) {
		if ( m_nExtentProvisioned <= SIR_FLAT_EXTENTS ) {
			return false;
		}
		promoteExtents();
		return insertTreeExtent( nOffset, nBytes );
	}
	uint32_t iSlot = m_iFlatFree;
	if ( iSlot != SIR_HANDLE_NONE ) {
		m_iFlatFree = m_pExtentOffsets[iSlot];
	} else {
		iSlot = m_nFlatHighWater++;
	}

	m_pExtentOffsets[iSlot] = nOffset;
	m_pExtentSizes[iSlot] = nBytes;
	linkFlatBin( iSlot );
	linkFlatBoundary<false>( iSlot );
	linkFlatBoundary<true>( iSlot );
	++m_nExtentCount;
	return true;
}

bool SIRHandleHeap::flushPendingExtent( void )
{
	if ( m_nPendingBytes == 0 ) {
		return true;
	}
	if ( !insertExtent( m_nPendingOffset, m_nPendingBytes ) ) {
		return false;
	}
	m_nPendingBytes = 0;
	return true;
}

inline uint32_t SIRHandleHeap::flatBin( uint32_t nBytes ) noexcept
{
	if ( nBytes <= 2048 ) {
		return ( nBytes >> 4 ) - 1;
	}
	const uint32_t nLog = SIRBitOps::lastBit32( nBytes );
	return 128 + ( nLog - 11 ) * 8 + ( ( nBytes - ( 1u << nLog ) ) >> ( nLog - 3 ) );
}

void SIRHandleHeap::linkFlatBin( uint32_t iSlot ) noexcept
{
	const uint32_t iBin = flatBin( m_pExtentSizes[iSlot] );
	const uint16_t iHead = m_szFlatBinHeads[iBin];
	m_pFlatPrevious[iSlot] = SIR_FLAT_NONE;
	m_pFlatNext[iSlot] = iHead;
	if ( iHead != SIR_FLAT_NONE ) {
		m_pFlatPrevious[iHead] = static_cast<uint16_t>( iSlot );
	}
	m_szFlatBinHeads[iBin] = static_cast<uint16_t>( iSlot );
	m_szFlatBinBits[iBin >> 6] |= 1ull << ( iBin & 63 );
}

void SIRHandleHeap::unlinkFlatBin( uint32_t iSlot ) noexcept
{
	const uint32_t iBin = flatBin( m_pExtentSizes[iSlot] );
	const uint16_t iPrevious = m_pFlatPrevious[iSlot];
	const uint16_t iNext = m_pFlatNext[iSlot];
	if ( iPrevious == SIR_FLAT_NONE ) {
		m_szFlatBinHeads[iBin] = iNext;
		if ( iNext == SIR_FLAT_NONE ) {
			m_szFlatBinBits[iBin >> 6] &= ~( 1ull << ( iBin & 63 ) );
		}
	} else {
		m_pFlatNext[iPrevious] = iNext;
	}
	if ( iNext != SIR_FLAT_NONE ) {
		m_pFlatPrevious[iNext] = iPrevious;
	}
}

void SIRHandleHeap::resizeFlatSlot( uint32_t iSlot, uint32_t nBytes ) noexcept
{
	if ( flatBin( m_pExtentSizes[iSlot] ) == flatBin( nBytes ) ) {
		m_pExtentSizes[iSlot] = nBytes;
		return;
	}
	unlinkFlatBin( iSlot );
	m_pExtentSizes[iSlot] = nBytes;
	linkFlatBin( iSlot );
}

uint32_t SIRHandleHeap::findFlatFit( uint32_t nMinimum, uint32_t nAlignment ) const noexcept
{
	const uint32_t iFirst = flatBin( nMinimum );
	for ( uint32_t iWord = iFirst >> 6; iWord < SIR_FLAT_BIN_WORDS; ++iWord ) {
		uint64_t nBits = m_szFlatBinBits[iWord];
		if ( iWord == ( iFirst >> 6 ) ) {
			nBits &= UINT64_MAX << ( iFirst & 63 );
		}
		while ( nBits != 0 ) {
			const uint32_t iBin = iWord * 64 + SIRBitOps::firstBit( nBits );
			uint32_t iBest = SIR_HANDLE_NONE;
			uint32_t nBestBytes = UINT32_MAX;
			for ( uint16_t i = m_szFlatBinHeads[iBin]; i != SIR_FLAT_NONE; i = m_pFlatNext[i] ) {
				const uint32_t nSize = m_pExtentSizes[i];
				const uint32_t nPadding = ( 0u - m_pExtentOffsets[i] ) & ( nAlignment - 1 );
				if ( nSize < nMinimum || nPadding > nSize - nMinimum || nSize >= nBestBytes ) {
					continue;
				}
				if ( nSize == nMinimum || iBin < 128 ) {
					return i;
				}
				iBest = i;
				nBestBytes = nSize;
			}
			if ( iBest != SIR_HANDLE_NONE ) {
				return iBest;
			}
			nBits &= nBits - 1;
		}
	}
	return SIR_HANDLE_NONE;
}

uint32_t SIRHandleHeap::findFittingExtent( uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const
{
	if ( m_bTreeExtents ) {
		const uint32_t nFound = findTreeExtent( nBytes, nAlignment, pUserOffset, pBlockBytes );
		return nFound == SIR_EXTENT_NONE ? SIR_HANDLE_NONE : nFound;
	}
	const uint64_t nMinimum = ( static_cast<uint64_t>( nBytes ) + 15 ) & ~15ull;
	if ( nMinimum > m_nCapacity || m_nExtentCount == 0 ) {
		return SIR_HANDLE_NONE;
	}
	const uint32_t nBest = findFlatFit( static_cast<uint32_t>( nMinimum ), nAlignment );
	if ( nBest != SIR_HANDLE_NONE ) {
		const uint32_t nOffset = m_pExtentOffsets[nBest];
		const uint32_t nPadding = ( 0u - nOffset ) & ( nAlignment - 1 );
		*pUserOffset = nOffset + nPadding;
		*pBlockBytes = static_cast<uint32_t>( nMinimum ) + nPadding;
		return nBest;
	}
	return nBest;
}

void SIRHandleHeap::trimLogicalTail( void )
{
	while ( m_nExtentCount != 0 ) {
		const uint32_t nLast = m_bTreeExtents ? treeLast<false>( m_nAddressRoot ) : findFlatBoundary<true>( m_nHighWater );
		if ( nLast == SIR_EXTENT_NONE || extentOffset( nLast ) + extentBytes( nLast ) != m_nHighWater ) {
			break;
		}
		m_nHighWater = extentOffset( nLast );
		removeExtent( nLast );
	}
}

bool SIRHandleHeap::prepareBlock( uint32_t nOffset, uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const
{
	// Every extent starts on a 16-byte boundary, and the segment is page aligned.
	if ( nAlignment != 0 && nAlignment <= 16 && SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		const uint64_t nEnd = ( uint64_t( nOffset ) + nBytes + 15 ) & ~15ull;
		if ( nEnd > m_nCapacity ) {
			return false;
		}
		*pUserOffset = nOffset;
		*pBlockBytes = uint32_t( nEnd - nOffset );
		return true;
	}
	uint64_t nAligned = 0;
	if ( !SIRArithmeticOps::alignAddress( reinterpret_cast<uintptr_t>( m_pBase ) + nOffset, nAlignment, &nAligned ) ) {
		return false;
	}
	const uint64_t nUserOffset = nAligned - reinterpret_cast<uintptr_t>( m_pBase );
	uint64_t nEnd = 0;
	if ( !SIRArithmeticOps::alignAddress( nUserOffset + nBytes, 16, &nEnd ) ) {
		return false;
	}
	if ( nEnd > m_nCapacity ) {
		return false;
	}
	*pUserOffset = static_cast<uint32_t>( nUserOffset );
	*pBlockBytes = static_cast<uint32_t>( nEnd - nOffset );
	return true;
}

void *SIRHandleHeap::alloc( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle )
{
	return allocImpl<true>( nBytes, nAlignment, pHandle, SIRHandleLifetime::Ordinary );
}

void *SIRHandleHeap::allocWithLifetime( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle, SIRHandleLifetime eLifetime )
{
	if ( eLifetime > SIRHandleLifetime::Transient ) {
		return nullptr;
	}
	if ( eLifetime == SIRHandleLifetime::Ordinary ) {
		return alloc( nBytes, nAlignment, pHandle );
	}
	return allocImpl<false>( nBytes, nAlignment, pHandle, eLifetime );
}

template <bool bOrdinary>
void *SIRHandleHeap::allocImpl( uint32_t nBytes, uint32_t nAlignment, SIRMemoryHandle *pHandle, SIRHandleLifetime eLifetime )
{
	if ( m_pSegment == nullptr || nBytes == 0 || pHandle == nullptr || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > m_nPageBytes ||
		 ( m_nFreeHandleHead == SIR_HANDLE_NONE && m_nNextHandle == m_nMaxHandles ) ) {
		return nullptr;
	}
	BlockPlacement placement{ m_nHighWater, 0, 0 };
	uint32_t& nBlockOffset = placement.nBlockOffset;
	uint32_t& nUserOffset = placement.nUserOffset;
	uint32_t& nBlockBytes = placement.nBlockBytes;
	void *pSmall = bOrdinary ? m_SmallHeap.alloc( nBytes, nAlignment, &nBlockBytes ) : nullptr;
	if ( pSmall != nullptr ) {
		nBlockOffset = uint32_t( static_cast<uint8_t *>( pSmall ) - m_pBase );
		nUserOffset = nBlockOffset;
	} else {
		if ( !provisionExtents( m_nMovableLive + 2 ) || !allocateExtent<bOrdinary>( nBytes, nAlignment, placement, eLifetime ) ) {
			return nullptr;
		}
		++m_nMovableLive;
	}
	uint32_t nHandleIndex = SIR_HANDLE_NONE;
	if ( !acquireHandle( &nHandleIndex ) ) {
		return nullptr;
	}
	SIRHandleDesc& desc = m_pHandles[nHandleIndex];
	desc.nBlockOffset = nBlockOffset;
	desc.nUserOffset = nUserOffset;
	SIRHandleCold& cold = m_pCold[nHandleIndex];
	cold.nBlockBytes = nBlockBytes;
	cold.nPayloadBytes = nBytes;
	desc.nStatePin = 1 | alignmentState( nAlignment );
	m_bSortedValid = false;
	++m_nLiveCount;
	pHandle->nIndex = nHandleIndex;
	pHandle->nGeneration = desc.nGeneration;
	return m_pBase + nUserOffset;
}

bool SIRHandleHeap::ensureBacked( uint32_t nOffset, uint32_t nBytes )
{
	const uint64_t nEnd = uint64_t( nOffset ) + nBytes;
	if ( nEnd <= m_nCommitted && m_nMissingPages == 0 ) {
		return true;
	}
	const uint64_t nTarget = ( nEnd + m_nPageBytes - 1 ) & ~( m_nPageBytes - 1 );
	if ( nTarget > m_nCapacity ) {
		return false;
	}
	const uint64_t nOffsetPage = uint64_t( nOffset ) & ~( m_nPageBytes - 1 );
	const uint64_t nBegin = m_nMissingPages == 0 || nOffsetPage > m_nCommitted ? m_nCommitted : nOffsetPage;
	const uint64_t nOldEnd = nTarget < m_nCommitted ? nTarget : m_nCommitted;
	const uint64_t nOldPages = nOldEnd > nBegin ? ( nOldEnd - nBegin ) / m_nPageBytes : 0;
	const uint64_t nMissing = nOldPages - m_pSegment->countCommittedPages( nBegin / m_nPageBytes, nOldPages );
	if ( nMissing == 0 && nTarget <= m_nCommitted ) {
		return true;
	}
	if ( !m_pSegment->commit( nBegin, nTarget - nBegin ) ) {
		return false;
	}
	m_nMissingPages -= static_cast<uint32_t>( nMissing );
	if ( nTarget > m_nCommitted ) {
		m_nCommitted = static_cast<uint32_t>( nTarget );
	}
	return true;
}

uint32_t SIRHandleHeap::findLifetimeExtent( uint32_t nBytes, uint32_t nAlignment, BlockPlacement& rPlacement, SIRHandleLifetime eLifetime ) const
{
	const bool bLow = eLifetime == SIRHandleLifetime::Persistent;
	uint32_t iWinner = SIR_HANDLE_NONE;
	uint32_t nWinnerOffset = bLow ? UINT32_MAX : 0;
	for ( uint32_t i = m_bTreeExtents ? treeFirst<false>( m_nAddressRoot ) : 0;
		m_bTreeExtents ? i != SIR_EXTENT_NONE : i < m_nFlatHighWater;
		i = m_bTreeExtents ? treeNext<false>( i ) : i + 1 ) {
		const uint32_t nAvailable = extentBytes( i );
		if ( nAvailable < nBytes ) {
			continue;
		}
		const uint32_t nOffset = extentOffset( i );
		if ( iWinner != SIR_HANDLE_NONE && ( bLow ? nOffset >= nWinnerOffset : nOffset <= nWinnerOffset ) ) {
			continue;
		}
		uint32_t nUser = 0;
		uint32_t nBlock = 0;
		if ( !prepareBlock( nOffset, nBytes, nAlignment, &nUser, &nBlock ) || nBlock > nAvailable ) {
			continue;
		}
		iWinner = i;
		nWinnerOffset = nOffset;
		rPlacement.nUserOffset = nUser;
		rPlacement.nBlockBytes = nBlock;
		if ( m_bTreeExtents && bLow ) {
			break;
		}
	}
	return iWinner;
}

template <bool bOrdinary>
bool SIRHandleHeap::allocateExtent( uint32_t nBytes, uint32_t nAlignment, BlockPlacement& placement, SIRHandleLifetime eLifetime )
{
	uint32_t& nBlockOffset = placement.nBlockOffset;
	uint32_t& nUserOffset = placement.nUserOffset;
	uint32_t& nBlockBytes = placement.nBlockBytes;
	const bool bReusePending =
		bOrdinary && m_nPendingBytes != 0 &&
		prepareBlock( m_nPendingOffset, nBytes, nAlignment, &nUserOffset, &nBlockBytes ) && nBlockBytes == m_nPendingBytes;
	if ( !bReusePending && !flushPendingExtent() ) {
		return false;
	}
	uint32_t nChosenExtent = SIR_HANDLE_NONE;
	if ( !bReusePending ) {
		nChosenExtent = bOrdinary ? findFittingExtent( nBytes, nAlignment, &nUserOffset, &nBlockBytes )
			: findLifetimeExtent( nBytes, nAlignment, placement, eLifetime );
	}
	if ( nChosenExtent != SIR_HANDLE_NONE ) {
		nBlockOffset = m_bTreeExtents ? extentNode( nChosenExtent ).nOffset : m_pExtentOffsets[nChosenExtent];
	}
	if ( bReusePending ) {
		nBlockOffset = m_nPendingOffset;
		m_nPendingBytes = 0;
	} else if ( nChosenExtent == SIR_HANDLE_NONE ) {
		if ( !prepareBlock( nBlockOffset, nBytes, nAlignment, &nUserOffset, &nBlockBytes ) ) {
			if ( !m_bAutoSmallReserve ) {
				return false;
			}
			const uint64_t nAligned = ( uint64_t( nBlockOffset ) + nAlignment - 1 ) & ~( uint64_t( nAlignment ) - 1 );
			const uint64_t nRequiredEnd = ( nAligned + nBytes + 15 ) & ~15ull;
			m_nCapacity = m_SmallHeap.yieldCapacity( nRequiredEnd, static_cast<uint32_t>( m_nPageBytes ) );
			if ( !prepareBlock( nBlockOffset, nBytes, nAlignment, &nUserOffset, &nBlockBytes ) ) {
				return false;
			}
		}
		const uint64_t nEnd = static_cast<uint64_t>( nBlockOffset ) + nBlockBytes;
		if ( !ensureBacked( nBlockOffset, nBlockBytes ) ) {
			return false;
		}
		m_nHighWater = static_cast<uint32_t>( nEnd );
	} else {
		if ( m_nMissingPages != 0 && !ensureBacked( nBlockOffset, nBlockBytes ) ) {
			return false;
		}
		if ( m_bTreeExtents ) {
			consumeExtent( nChosenExtent, nBlockBytes );
		} else {
			consumeFlatSlot( nChosenExtent, nBlockBytes );
		}
	}
	if ( m_bTreeExtents && m_nExtentCount <= SIR_FLAT_EXTENTS / 2 ) {
		demoteExtents();
	}
	return true;
}

void *SIRHandleHeap::resolve( SIRMemoryHandle handle ) const
{
	const SIRHandleDesc *pDesc = validate( handle );
	if ( pDesc == nullptr ) {
		return nullptr;
	}
	return ( pDesc->nBlockOffset == SIR_HANDLE_NONE ? m_pPinnedBase : m_pBase ) + pDesc->nUserOffset;
}

uint32_t SIRHandleHeap::getAllocationBlockBytes( SIRMemoryHandle handle ) const noexcept
{
	return validate( handle ) != nullptr ? m_pCold[handle.nIndex].nBlockBytes : 0;
}

uint32_t SIRHandleHeap::resolveMany( const SIRMemoryHandle *pHandles, void **ppMemory, uint32_t nCount ) const noexcept
{
	if ( pHandles == nullptr || ppMemory == nullptr ) {
		return 0;
	}
	uint32_t nResolved = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const SIRHandleDesc *pDesc = validate( pHandles[i] );
		ppMemory[i] = pDesc == nullptr ? nullptr : ( pDesc->nBlockOffset == SIR_HANDLE_NONE ? m_pPinnedBase : m_pBase ) + pDesc->nUserOffset;
		nResolved += pDesc != nullptr;
	}
	return nResolved;
}

uint32_t SIRHandleHeap::pinMany( const SIRMemoryHandle *pHandles, void **ppMemory, uint32_t nCount )
{
	if ( pHandles == nullptr || ppMemory == nullptr ) {
		return 0;
	}
	uint32_t nPinned = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		ppMemory[i] = pin( pHandles[i] );
		nPinned += ppMemory[i] != nullptr;
	}
	return nPinned;
}

uint32_t SIRHandleHeap::unpinMany( const SIRMemoryHandle *pHandles, uint32_t nCount )
{
	if ( pHandles == nullptr ) {
		return 0;
	}
	uint32_t nUnpinned = 0;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		nUnpinned += unpin( pHandles[i] );
	}
	return nUnpinned;
}

void *SIRHandleHeap::pin( SIRMemoryHandle handle )
{
	SIRHandleDesc *pDesc = validate( handle );
	if ( pDesc == nullptr || pinCount( *pDesc ) == UINT16_MAX ) {
		return nullptr;
	}
	pDesc->nStatePin += 2;
	return ( pDesc->nBlockOffset == SIR_HANDLE_NONE ? m_pPinnedBase : m_pBase ) + pDesc->nUserOffset;
}

bool SIRHandleHeap::unpin( SIRMemoryHandle handle )
{
	SIRHandleDesc *pDesc = validate( handle );
	if ( pDesc == nullptr || pinCount( *pDesc ) == 0 ) {
		return false;
	}
	pDesc->nStatePin -= 2;
	return true;
}

bool SIRHandleHeap::free( SIRMemoryHandle handle )
{
	SIRHandleDesc *pDesc = validate( handle );
	if ( pDesc == nullptr || pinCount( *pDesc ) != 0 ) {
		return false;
	}
	const uint32_t nOffset = pDesc->nBlockOffset;
	if ( nOffset >= m_nCapacity ) {
		if ( nOffset == SIR_HANDLE_NONE ) {
			if ( !m_pPinnedHeap->free( m_pPinnedBase + pDesc->nUserOffset ) ) {
				return false;
			}
			recycleHandle( handle.nIndex );
			--m_nLiveCount;
			return true;
		}
		if ( m_SmallHeap.free( m_pBase + nOffset ) == 0 ) {
			return false;
		}
		recycleHandle( handle.nIndex );
		m_bSortedValid = false;
		--m_nLiveCount;
		return true;
	}
	const uint32_t nBytes = m_pCold[handle.nIndex].nBlockBytes;
	if ( !flushPendingExtent() ) {
		return false;
	}
	if ( static_cast<uint64_t>( nOffset ) + nBytes == m_nHighWater ) {
		// Tail blocks require no extent insertion: shrink high water directly,
		// then consume preceding free extents in address order.
		m_nHighWater = nOffset;
		trimLogicalTail();
	} else {
		m_nPendingOffset = nOffset;
		m_nPendingBytes = nBytes;
	}
	recycleHandle( handle.nIndex );
	--m_nMovableLive;
	--m_nLiveCount;
	m_bSortedValid = false;
	return true;
}

bool SIRHandleHeap::less( uint32_t nLeft, uint32_t nRight ) const
{
	return m_pHandles[nLeft].nBlockOffset < m_pHandles[nRight].nBlockOffset;
}

uint32_t SIRHandleHeap::mergeSortedRuns( uint32_t nLeft, uint32_t nRight )
{
	uint32_t nHead = SIR_HANDLE_NONE;
	uint32_t *pTail = &nHead;
	while ( nLeft != SIR_HANDLE_NONE && nRight != SIR_HANDLE_NONE ) {
		const bool bTakeLeft = !less( nRight, nLeft );
		const uint32_t nPicked = bTakeLeft ? nLeft : nRight;
		if ( bTakeLeft ) {
			nLeft = m_pCold[nLeft].nNextFree;
		} else {
			nRight = m_pCold[nRight].nNextFree;
		}
		*pTail = nPicked;
		pTail = &m_pCold[nPicked].nNextFree;
	}
	*pTail = nLeft != SIR_HANDLE_NONE ? nLeft : nRight;
	return nHead;
}

// Offsets are 16-byte aligned. Three stable 10-bit radix passes cover all
// 28 significant bits using only stack buckets and existing cold links.
uint32_t SIRHandleHeap::radixSortActive( uint32_t nHead )
{
	constexpr uint32_t RADIX = 1024;
	uint32_t heads[RADIX];
	uint32_t tails[RADIX];
	for ( uint32_t nShift = 4; nShift < 32; nShift += 10 ) {
		std::memset( heads, 0xff, sizeof( heads ) );
		for ( uint32_t i = nHead; i != SIR_HANDLE_NONE; ) {
			const uint32_t nNext = m_pCold[i].nNextFree;
			const uint32_t nBin = ( m_pHandles[i].nBlockOffset >> nShift ) & ( RADIX - 1 );
			if ( heads[nBin] == SIR_HANDLE_NONE ) {
				heads[nBin] = i;
			} else {
				m_pCold[tails[nBin]].nNextFree = i;
			}
			tails[nBin] = i;
			i = nNext;
		}
		uint32_t *pTail = &nHead;
		for ( uint32_t i = 0; i < RADIX; ++i ) {
			if ( heads[i] != SIR_HANDLE_NONE ) {
				*pTail = heads[i];
				pTail = &m_pCold[tails[i]].nNextFree;
			}
		}
		*pTail = SIR_HANDLE_NONE;
	}
	return nHead;
}

uint32_t SIRHandleHeap::sortActive( void )
{
	if ( m_nLiveCount >= 256 ) {
		uint32_t nHead = SIR_HANDLE_NONE;
		uint32_t *pTail = &nHead;
		uint32_t nPrevious = 0;
		bool bOrdered = true;
		uint32_t i = 0;
		static_assert( sizeof( SIRHandleDesc ) == 16 && offsetof( SIRHandleDesc, nStatePin ) == 12, "SIMD descriptor geometry" );
		if ( m_nLiveCount <= m_nNextHandle / 4 ) {
			SIRSIMDKernelTable& rKernels = SIRSIMD::getKernels();
			for ( ; m_nNextHandle - i >= 8; i += 8 ) {
				if ( !rKernels.anyMasked32( { m_pHandles + i, 8, sizeof( SIRHandleDesc ), false }, offsetof( SIRHandleDesc, nStatePin ), 1 ) ) {
					continue;
				}
				for ( uint32_t j = i; j < i + 8; ++j ) {
					const SIRHandleDesc& desc = m_pHandles[j];
					if ( ( desc.nStatePin & 1 ) == 0 || desc.nBlockOffset == SIR_HANDLE_NONE ) {
						continue;
					}
					bOrdered &= desc.nBlockOffset >= nPrevious;
					nPrevious = desc.nBlockOffset;
					*pTail = j;
					pTail = &m_pCold[j].nNextFree;
				}
			}
		}
		for ( ; i < m_nNextHandle; ++i ) {
			const SIRHandleDesc& desc = m_pHandles[i];
			if ( ( desc.nStatePin & 1 ) == 0 || desc.nBlockOffset == SIR_HANDLE_NONE ) {
				continue;
			}
			bOrdered &= desc.nBlockOffset >= nPrevious;
			nPrevious = desc.nBlockOffset;
			*pTail = i;
			pTail = &m_pCold[i].nNextFree;
		}
		*pTail = SIR_HANDLE_NONE;
		return bOrdered ? nHead : radixSortActive( nHead );
	}
	// Bottom-up intrusive mergesort: the cold next-free field is unused for
	// live handles. This removes all permanent sort-index buffers while
	// preserving stable public handle indices and pin constraints.
	uint32_t nRuns[33];
	for ( uint32_t i = 0; i < 33; ++i ) {
		nRuns[i] = SIR_HANDLE_NONE;
	}
	for ( uint32_t i = 0; i < m_nNextHandle; ++i ) {
		if ( ( m_pHandles[i].nStatePin & 1 ) == 0 || m_pHandles[i].nBlockOffset == SIR_HANDLE_NONE ) {
			continue;
		}
		m_pCold[i].nNextFree = SIR_HANDLE_NONE;
		uint32_t nHead = i;
		uint32_t nLevel = 0;
		while ( nLevel < 32 && nRuns[nLevel] != SIR_HANDLE_NONE ) {
			nHead = mergeSortedRuns( nRuns[nLevel], nHead );
			nRuns[nLevel++] = SIR_HANDLE_NONE;
		}
		nRuns[nLevel] = nHead;
	}
	uint32_t nHead = SIR_HANDLE_NONE;
	for ( uint32_t i = 0; i < 33; ++i ) {
		if ( nRuns[i] != SIR_HANDLE_NONE ) {
			nHead = mergeSortedRuns( nRuns[i], nHead );
		}
	}
	return nHead;
}

uint64_t SIRHandleHeap::getCompactionPayloadUpperBound( void ) const
{
	if ( m_pSegment == nullptr ) {
		return 0;
	}
	uint64_t nBytes = 0;
	for ( uint32_t i = 0; i < m_nNextHandle; ++i ) {
		if ( ( m_pHandles[i].nStatePin & 1 ) != 0 && pinCount( m_pHandles[i] ) == 0 && m_pHandles[i].nBlockOffset != SIR_HANDLE_NONE ) {
			nBytes += m_pCold[i].nPayloadBytes;
		}
	}
	return nBytes;
}

bool SIRHandleHeap::compactWithinBudget( uint64_t nMaximumPayloadBytes )
{
	return m_pSegment != nullptr && getCompactionPayloadUpperBound() <= nMaximumPayloadBytes && compact();
}

bool SIRHandleHeap::compact( void )
{
	uint64_t nMoved = 0;
	return compactStep( UINT64_MAX, &nMoved );
}

bool SIRHandleHeap::compactStep( uint64_t nMaximumPayloadBytes, uint64_t *pMovedBytes )
{
	if ( pMovedBytes == nullptr ) {
		return false;
	}
	*pMovedBytes = 0;
	if ( m_pSegment == nullptr ) {
		return false;
	}
	if ( nMaximumPayloadBytes != UINT64_MAX ) {
		SIRCompactionProgress progress{};
		const bool bSuccess = compactBounded( { 256, 512, 64, nMaximumPayloadBytes }, &progress );
		*pMovedBytes = progress.nMovedBytes;
		return bSuccess;
	}
	if ( !flushPendingExtent() ) {
		return false;
	}
	if ( !m_bSortedValid ) {
		m_nSortedHead = sortActive();
		m_bSortedValid = true;
	}
	const uint32_t nSortHead = m_nSortedHead;
	// Simulate the exact placement algorithm before altering any payload or
	// live descriptor. The rebuild cannot partially consume extent metadata.
	uint32_t nPreflightCursor = 0;
	uint32_t nPreflightGaps = 0;
	uint32_t nPreviousEnd = 0;
	uint64_t nRemaining = nMaximumPayloadBytes;
	for ( uint32_t i = nSortHead; i != SIR_HANDLE_NONE && m_pHandles[i].nBlockOffset < m_nCapacity; i = m_pCold[i].nNextFree ) {
		const SIRHandleDesc& desc = m_pHandles[i];
		const SIRHandleCold& cold = m_pCold[i];
		const uint64_t nOldEnd = static_cast<uint64_t>( desc.nBlockOffset ) + cold.nBlockBytes;
		if ( desc.nBlockOffset < nPreviousEnd || nOldEnd > m_nHighWater || desc.nUserOffset < desc.nBlockOffset ||
			 static_cast<uint64_t>( desc.nUserOffset ) + cold.nPayloadBytes > nOldEnd ) {
			return false;
		}
		nPreviousEnd = static_cast<uint32_t>( nOldEnd );
		if ( pinCount( desc ) == 0 ) {
			uint32_t nUser = 0;
			uint32_t nBlock = 0;
			if ( prepareBlock( nPreflightCursor, cold.nPayloadBytes, handleAlignment( desc ), &nUser, &nBlock ) &&
				 static_cast<uint64_t>( nPreflightCursor ) + nBlock <= nOldEnd && ( nUser == desc.nUserOffset || cold.nPayloadBytes <= nRemaining ) ) {
				if ( nUser != desc.nUserOffset ) {
					if ( m_nMissingPages != 0 && !ensureBacked( nPreflightCursor, nBlock ) ) {
						return false;
					}
					nRemaining -= cold.nPayloadBytes;
				}
				nPreflightCursor += nBlock;
				continue;
			}
		}
		if ( desc.nBlockOffset > nPreflightCursor ) {
			++nPreflightGaps;
		}
		nPreflightCursor = static_cast<uint32_t>( nOldEnd );
	}
	if ( nPreflightGaps > m_nExtentCapacity ) {
		return false;
	}

	const bool bIncremental = m_bTreeExtents && nMaximumPayloadBytes != UINT64_MAX;
	uint32_t nCursor = 0;
	nRemaining = nMaximumPayloadBytes;
	for ( uint32_t i = nSortHead; i != SIR_HANDLE_NONE && m_pHandles[i].nBlockOffset < m_nCapacity; i = m_pCold[i].nNextFree ) {
		SIRHandleDesc& desc = m_pHandles[i];
		SIRHandleCold& cold = m_pCold[i];
		const uint32_t nOldEnd = desc.nBlockOffset + cold.nBlockBytes;
		if ( pinCount( desc ) != 0 ) {
			nCursor = nOldEnd;
			continue;
		}
		uint32_t nNewUser = 0;
		uint32_t nNewBytes = 0;
		if ( !prepareBlock( nCursor, cold.nPayloadBytes, handleAlignment( desc ), &nNewUser, &nNewBytes ) ||
			 static_cast<uint64_t>( nCursor ) + nNewBytes > nOldEnd || ( nNewUser != desc.nUserOffset && cold.nPayloadBytes > nRemaining ) ) {
			nCursor = nOldEnd;
			continue;
		}
		if ( bIncremental ) {
			const uint32_t nNewEnd = nCursor + nNewBytes;
			const uint32_t nConsumeEnd = nNewEnd < desc.nBlockOffset ? nNewEnd : desc.nBlockOffset;
			if ( nCursor < nConsumeEnd ) {
				uint32_t nExtent = SIR_EXTENT_NONE;
				if ( m_bTreeExtents ) {
					uint32_t nPrevious = SIR_EXTENT_NONE;
					treeNeighbors( nCursor, &nPrevious, &nExtent );
				} else {
					nExtent = findFlatBoundary<false>( nCursor );
				}
				if ( nExtent == SIR_EXTENT_NONE || extentOffset( nExtent ) != nCursor || extentBytes( nExtent ) < nConsumeEnd - nCursor ) {
					return false;
				}
				consumeExtent( nExtent, nConsumeEnd - nCursor );
			}
			const uint32_t nFreeStart = nNewEnd > desc.nBlockOffset ? nNewEnd : desc.nBlockOffset;
			if ( nFreeStart < nOldEnd && !insertExtent( nFreeStart, nOldEnd - nFreeStart ) ) {
				return false;
			}
		}
		if ( nNewUser != desc.nUserOffset ) {
			SIRMemoryOps::moveBytes( m_pBase + nNewUser, m_pBase + desc.nUserOffset, cold.nPayloadBytes );
			nRemaining -= cold.nPayloadBytes;
			*pMovedBytes += cold.nPayloadBytes;
		}
		desc.nBlockOffset = nCursor;
		cold.nBlockBytes = nNewBytes;
		desc.nUserOffset = nNewUser;
		nCursor += nNewBytes;
	}
	if ( bIncremental ) {
		trimLogicalTail();
	} else {
		// Cold rebuild of the extent index after moving payloads.
		m_nPendingBytes = 0;
		resetExtentIndex();
		uint32_t nEnd = 0;
		for ( uint32_t i = nSortHead; i != SIR_HANDLE_NONE && m_pHandles[i].nBlockOffset < m_nCapacity; i = m_pCold[i].nNextFree ) {
			const SIRHandleDesc& desc = m_pHandles[i];
			const SIRHandleCold& cold = m_pCold[i];
			if ( desc.nBlockOffset > nEnd && !insertExtent( nEnd, desc.nBlockOffset - nEnd ) ) {
				return false;
			}
			nEnd = desc.nBlockOffset + cold.nBlockBytes;
		}
		m_nHighWater = nEnd;
	}
	uint32_t nCursors[SIRSmallBlockHeap::CLASS_COUNT]{};
	for ( uint32_t i = nSortHead; i != SIR_HANDLE_NONE; i = m_pCold[i].nNextFree ) {
		SIRHandleDesc& desc = m_pHandles[i];
		if ( desc.nBlockOffset < m_nCapacity || pinCount( desc ) != 0 || m_pCold[i].nPayloadBytes > nRemaining ) {
			continue;
		}
		void *pNew = m_SmallHeap.moveLower( m_pBase + desc.nUserOffset, m_pCold[i].nPayloadBytes, nCursors );
		if ( pNew != m_pBase + desc.nUserOffset ) {
			m_bSortedValid = false;
			nRemaining -= m_pCold[i].nPayloadBytes;
			*pMovedBytes += m_pCold[i].nPayloadBytes;
		}
		desc.nBlockOffset = uint32_t( static_cast<uint8_t *>( pNew ) - m_pBase );
		desc.nUserOffset = desc.nBlockOffset;
	}
	m_SmallHeap.rebuildFreeLists();
	return true;
}

bool SIRHandleHeap::trimUnusedPages( void )
{
	if ( m_pSegment == nullptr || !m_SmallHeap.trimUnusedPages() ) {
		return false;
	}
	if ( m_pPinnedHeap != nullptr && !m_pPinnedHeap->trimUnusedPages() ) {
		return false;
	}
	if ( !flushPendingExtent() ) {
		return false;
	}
	for ( uint32_t i = m_bTreeExtents ? treeFirst<false>( m_nAddressRoot ) : 0; m_bTreeExtents ? i != SIR_EXTENT_NONE : i < m_nFlatHighWater;
		i = m_bTreeExtents ? treeNext<false>( i ) : i + 1 ) {
		if ( extentBytes( i ) == 0 ) {
			continue;
		}
		const uint64_t nBegin = ( uint64_t( extentOffset( i ) ) + m_nPageBytes - 1 ) & ~( m_nPageBytes - 1 );
		const uint64_t nEnd = ( uint64_t( extentOffset( i ) ) + extentBytes( i ) ) & ~( m_nPageBytes - 1 );
		if ( nBegin < nEnd ) {
			const uint64_t nPresent = m_pSegment->countCommittedPages( nBegin / m_nPageBytes, ( nEnd - nBegin ) / m_nPageBytes );
			if ( !m_pSegment->decommit( nBegin, nEnd - nBegin ) ) {
				return false;
			}
			m_nMissingPages += static_cast<uint32_t>( nPresent );
		}
	}
	uint64_t nTarget = 0;
	if ( !SIRArithmeticOps::alignAddress( m_nHighWater, m_nPageBytes, &nTarget ) ) {
		return false;
	}
	if ( nTarget == m_nCommitted ) {
		if ( m_bAutoSmallReserve ) {
			m_nCapacity = m_SmallHeap.reclaimCapacity( m_nCommitted, static_cast<uint32_t>( m_nPageBytes ) );
		}
		return true;
	}
	const uint64_t nTailPages = ( m_nCommitted - nTarget ) / m_nPageBytes;
	const uint64_t nTailMissing = nTailPages - m_pSegment->countCommittedPages( nTarget / m_nPageBytes, nTailPages );
	if ( !m_pSegment->decommit( nTarget, m_nCommitted - nTarget ) ) {
		return false;
	}
	m_nCommitted = static_cast<uint32_t>( nTarget );
	m_nMissingPages -= static_cast<uint32_t>( nTailMissing );
	if ( m_nCommitted == 0 ) {
		m_nMissingPages = 0;
	}
	if ( m_bAutoSmallReserve ) {
		m_nCapacity = m_SmallHeap.reclaimCapacity( m_nCommitted, static_cast<uint32_t>( m_nPageBytes ) );
	}
	return true;
}

bool SIRHandleHeap::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nLiveCount != 0 || m_nLifetimeGeneration == UINT64_MAX || !trimUnusedPages() ) {
		return false;
	}
	SIRMemoryManager *pManager = m_pSegment->getManager();
	const SIRMemoryDomain eDomain = m_pSegment->getDomain();
	if ( m_pPinnedHeap != nullptr ) {
		if ( !m_pPinnedHeap->shutdown() ) {
			return false;
		}
		m_pPinnedHeap->~SIRFreeListAllocator();
		if ( !pManager->releaseRecyclableMetadata( m_pPinnedHeap, sizeof( SIRFreeListAllocator ), eDomain ) ) {
			return false;
		}
		m_pPinnedHeap = nullptr;
		m_pPinnedBase = nullptr;
	}
	for ( uint32_t i = 0; i < m_nNextHandle; ++i ) {
		const uint32_t nGeneration = m_pHandles[i].nGeneration;
		if ( nGeneration == 0 ) {
			m_nGenerationSeed = 0;
			break;
		}
		if ( nGeneration > m_nGenerationSeed ) {
			m_nGenerationSeed = nGeneration;
		}
	}
	resetExtentIndex();
	if ( !m_SizeIndex.shutdown() ) {
		return false;
	}
	while ( m_nExtentProvisioned != 0 ) {
		const uint32_t nPage = m_nExtentProvisioned / SIR_EXTENTS_PER_PAGE - 1;
		if ( !pManager->releaseRecyclableMetadata( m_pExtentPages[nPage], SIR_EXTENTS_PER_PAGE * sizeof( SIRHandleExtentNode ), eDomain ) ) {
			return false;
		}
		m_nExtentProvisioned -= SIR_EXTENTS_PER_PAGE;
	}
	if ( !pManager->releaseRecyclableMetadata( m_pHandles, m_nControllerBytes, eDomain ) ) {
		return false;
	}
	m_nControllerBytes = 0;
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	++m_nLifetimeGeneration;
	m_pSegment = nullptr;
	m_pBase = nullptr;
	m_pHandles = nullptr;
	m_pCold = nullptr;
	m_pExtentPages = nullptr;
	m_bSortedValid = false;
	return true;
}

uint64_t SIRHandleHeap::getLifetimeGeneration( void ) const
{
	return m_nLifetimeGeneration;
}

uint32_t SIRHandleHeap::getLiveCount( void ) const
{
	return m_nLiveCount;
}

uint32_t SIRHandleHeap::getCommittedBytes( void ) const
{
	return m_pSegment == nullptr
			   ? 0
			   : static_cast<uint32_t>( m_pSegment->getCommittedBytes() ) + ( m_pPinnedHeap != nullptr ? m_pPinnedHeap->getCommittedBytes() : 0 );
}

uint32_t SIRHandleHeap::getLargestFreeRange( void ) const
{
	uint32_t nLargest = m_nCapacity - m_nHighWater;
	if ( m_bTreeExtents ) {
		const uint32_t nLast = m_SizeIndex.last();
		if ( nLast != SIRPagedExtentIndex::INVALID && extentBytes( nLast ) > nLargest ) {
			nLargest = extentBytes( nLast );
		}
	} else {
		for ( uint32_t i = 0; i < m_nFlatHighWater; ++i ) {
			const uint32_t nSize = m_pExtentSizes[i];
			if ( nSize > nLargest ) {
				nLargest = nSize;
			}
		}
	}
	if ( m_nPendingBytes != 0 ) {
		uint32_t nPrevious = SIR_EXTENT_NONE;
		uint32_t nNext = SIR_EXTENT_NONE;
		if ( m_bTreeExtents ) {
			treeNeighbors( m_nPendingOffset, &nPrevious, &nNext );
		} else {
			nPrevious = findFlatBoundary<true>( m_nPendingOffset );
			nNext = findFlatBoundary<false>( m_nPendingOffset + m_nPendingBytes );
		}
		uint32_t nPending = m_nPendingBytes;
		if ( nPrevious != SIR_EXTENT_NONE && extentOffset( nPrevious ) + extentBytes( nPrevious ) == m_nPendingOffset ) {
			nPending += extentBytes( nPrevious );
		}
		if ( nNext != SIR_EXTENT_NONE && m_nPendingOffset + m_nPendingBytes == extentOffset( nNext ) ) {
			nPending += extentBytes( nNext );
		}
		nLargest = nLargest > nPending ? nLargest : nPending;
	}
	const uint32_t nSmallLargest = m_SmallHeap.getLargestFreeSlot();
	return nLargest > nSmallLargest ? nLargest : nSmallLargest;
}

// Independent work budgets. Unlike compactStep(), this never sorts the full
// live table or reconstructs the full free index. Handles may be allocated or
// freed between calls; a reused descriptor restarts its candidate search.
bool SIRHandleHeap::compactBounded( const SIRCompactionBudget& budget, SIRCompactionProgress *pProgress )
{
	if ( pProgress == nullptr || m_pSegment == nullptr ) {
		return false;
	}
	*pProgress = {};
	if ( budget.nMaximumDescriptors == 0 || budget.nMaximumCandidates == 0 || budget.nMaximumRelocations == 0 ) {
		return true;
	}
	// Avoid a representation promotion inside a bounded maintenance call.
	if ( !m_bTreeExtents && m_nExtentCount == SIR_FLAT_EXTENTS && m_nPendingBytes != 0 ) {
		return false;
	}
	if ( !flushPendingExtent() ) {
		return false;
	}
	while ( m_nCompactionCursor < m_nNextHandle && pProgress->nDescriptors < budget.nMaximumDescriptors ) {
		if ( pProgress->nRelocations >= budget.nMaximumRelocations || pProgress->nCandidates >= budget.nMaximumCandidates ) {
			break;
		}
		const uint32_t nIndex = m_nCompactionCursor;
		SIRHandleDesc& desc = m_pHandles[nIndex];
		SIRHandleCold& cold = m_pCold[nIndex];
		++pProgress->nDescriptors;
		if ( m_nCompactionGeneration != desc.nGeneration ) {
			m_nCompactionSearchOffset = 0;
			m_nCompactionGeneration = desc.nGeneration;
		}
		if ( ( desc.nStatePin & 1 ) == 0 || desc.nBlockOffset == SIR_HANDLE_NONE || pinCount( desc ) != 0 ) {
			++m_nCompactionCursor;
			m_nCompactionSearchOffset = 0;
			continue;
		}
		if ( cold.nPayloadBytes > budget.nMaximumPayloadBytes - pProgress->nMovedBytes ) {
			++m_nCompactionCursor;
			m_nCompactionSearchOffset = 0;
			continue;
		}
		if ( desc.nBlockOffset >= m_nCapacity ) {
			// The ordinary slab fast path updates its own free lists. No full
			// small-block bitmap reconstruction is needed after relocation.
			++pProgress->nCandidates;
			uint32_t nSlotBytes = 0;
			void *pNew = m_SmallHeap.alloc( cold.nPayloadBytes, handleAlignment( desc ), &nSlotBytes );
			if ( pNew != nullptr ) {
				const uint32_t nNewOffset = static_cast<uint32_t>( static_cast<uint8_t *>( pNew ) - m_pBase );
				if ( nNewOffset < desc.nBlockOffset ) {
					std::memcpy( pNew, m_pBase + desc.nUserOffset, cold.nPayloadBytes );
					m_SmallHeap.free( m_pBase + desc.nBlockOffset );
					desc.nBlockOffset = nNewOffset;
					desc.nUserOffset = nNewOffset;
					cold.nBlockBytes = nSlotBytes;
					pProgress->nMovedBytes += cold.nPayloadBytes;
					++pProgress->nRelocations;
					m_bSortedValid = false;
				} else {
					m_SmallHeap.free( pNew );
				}
			}
			++m_nCompactionCursor;
			m_nCompactionSearchOffset = 0;
			continue;
		}
		uint32_t nCandidate = SIR_EXTENT_NONE;
		if ( m_bTreeExtents ) {
			uint32_t nPrevious = SIR_EXTENT_NONE;
			treeNeighbors( m_nCompactionSearchOffset, &nPrevious, &nCandidate );
		} else {
			if ( m_nCompactionSearchOffset < m_nFlatHighWater ) {
				nCandidate = m_nCompactionSearchOffset;
			}
		}
		bool bAdvance = true;
		while ( nCandidate != SIR_EXTENT_NONE ) {
			if ( m_bTreeExtents && extentOffset( nCandidate ) >= desc.nBlockOffset ) {
				break;
			}
			if ( pProgress->nCandidates == budget.nMaximumCandidates ) {
				bAdvance = false;
				break;
			}
			++pProgress->nCandidates;
			if ( !m_bTreeExtents ) {
				m_nCompactionSearchOffset = nCandidate + 1;
				if ( extentBytes( nCandidate ) == 0 || extentOffset( nCandidate ) >= desc.nBlockOffset ) {
					nCandidate = m_nCompactionSearchOffset < m_nFlatHighWater ? m_nCompactionSearchOffset : SIR_EXTENT_NONE;
					continue;
				}
			}
			const uint32_t nOffset = extentOffset( nCandidate );
			const uint32_t nCapacity = extentBytes( nCandidate );
			uint32_t nUser = 0;
			uint32_t nBytes = 0;
			if ( m_bTreeExtents ) {
				m_nCompactionSearchOffset = nOffset + nCapacity;
			}
			if ( prepareBlock( nOffset, cold.nPayloadBytes, handleAlignment( desc ), &nUser, &nBytes ) && nBytes <= nCapacity ) {
				// At most one extra extent may result from moving one block.
				// Refuse a move that would force a whole-index promotion.
				if ( !m_bTreeExtents && m_nExtentCount == SIR_FLAT_EXTENTS && nBytes != nCapacity ) {
					break;
				}
				if ( m_nExtentCount == m_nExtentCapacity && nBytes != nCapacity ) {
					break;
				}
				if ( m_nMissingPages != 0 && !ensureBacked( nOffset, nBytes ) ) {
					return false;
				}
				const uint32_t nOldOffset = desc.nBlockOffset;
				const uint32_t nOldBytes = cold.nBlockBytes;
				consumeExtent( nCandidate, nBytes );
				if ( !insertExtent( nOldOffset, nOldBytes ) ) {
					// Restore the consumed prefix before reporting failure.
					insertExtent( nOffset, nBytes );
					return false;
				}
				SIRMemoryOps::moveBytes( m_pBase + nUser, m_pBase + desc.nUserOffset, cold.nPayloadBytes );
				desc.nBlockOffset = nOffset;
				desc.nUserOffset = nUser;
				cold.nBlockBytes = nBytes;
				pProgress->nMovedBytes += cold.nPayloadBytes;
				++pProgress->nRelocations;
				m_bSortedValid = false;
				trimLogicalTail();
				break;
			}
			if ( m_bTreeExtents ) {
				nCandidate = treeNext<false>( nCandidate );
			} else {
				nCandidate = nCandidate + 1 < m_nFlatHighWater ? nCandidate + 1 : SIR_EXTENT_NONE;
			}
		}
		if ( !bAdvance ) {
			break;
		}
		++m_nCompactionCursor;
		m_nCompactionSearchOffset = 0;
	}
	if ( m_nCompactionCursor >= m_nNextHandle ) {
		m_nCompactionCursor = 0;
		m_nCompactionSearchOffset = 0;
		m_nCompactionGeneration = 0;
		pProgress->bCompletedPass = true;
	}
	return true;
}
