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
#include <Core/Algorithms/SIRArithmeticOps.h>
#include <Core/Memory/Allocators/SIRFreeListAllocator.h>
#include <new>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Math/SIRMath.h>
#include <Core/Memory/SIRMemorySegment.h>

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

uint64_t SIRHandleHeap::getRequiredMetadataBytes( uint32_t nMaxHandles )
{
	const uint64_t nNodes = uint64_t( nMaxHandles ) + 1;
	const uint64_t nPages = ( nNodes + SIR_EXTENTS_PER_PAGE - 1 ) / SIR_EXTENTS_PER_PAGE;
	return nMaxHandles == 0 || nMaxHandles == UINT32_MAX
			   ? 0
			   : uint64_t( nMaxHandles ) * ( sizeof( SIRHandleDesc ) + sizeof( SIRHandleCold ) ) +
					 nPages * ( SIR_EXTENTS_PER_PAGE * sizeof( SIRHandleExtentNode ) + sizeof( SIRHandleExtentNode * ) + 64 ) +
					 ( nNodes < SIR_FLAT_EXTENTS ? nNodes : SIR_FLAT_EXTENTS ) * 2 * sizeof( uint32_t ) + 64 +
					 SIRPagedExtentIndex::getRequiredMetadataBytes( nMaxHandles + 1 );
}

bool SIRHandleHeap::init( SIRMemorySegment *pSegment, uint32_t nMaxHandles, uint32_t nSmallReserveBytes, const SIRSmallBlockHeapConfig& config )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || nMaxHandles == 0 || nMaxHandles == UINT32_MAX || pSegment->getReservedBytes() > UINT32_MAX - 15 ) {
		return false;
	}
	const uint32_t nUsable = m_SmallHeap.init( pSegment, nSmallReserveBytes, config );
	if ( nUsable == 0 ) {
		return false;
	}
	SIRMemoryManager *pManager = pSegment->getManager();
	const uint64_t nCapacity = static_cast<uint64_t>( nMaxHandles );
	SIRHandleDesc *pHandles =
		( static_cast<SIRHandleDesc *>( pManager->allocateMetadata( nCapacity * sizeof( SIRHandleDesc ), alignof( SIRHandleDesc ), pSegment->getDomain() ) ) );
	SIRHandleCold *pCold =
		( static_cast<SIRHandleCold *>( pManager->allocateMetadata( nCapacity * sizeof( SIRHandleCold ), alignof( SIRHandleCold ), pSegment->getDomain() ) ) );
	const uint64_t nExtentBound = pSegment->getReservedBytes() / 32 + 2;
	const uint32_t nExtentCapacity = static_cast<uint32_t>( nExtentBound < nCapacity + 1 ? nExtentBound : nCapacity + 1 );
	const uint64_t nPages = ( uint64_t( nExtentCapacity ) + SIR_EXTENTS_PER_PAGE - 1 ) / SIR_EXTENTS_PER_PAGE;
	SIRHandleExtentNode **pPages = static_cast<SIRHandleExtentNode **>(
		pManager->allocateMetadata( nPages * sizeof( SIRHandleExtentNode * ), alignof( SIRHandleExtentNode * ), pSegment->getDomain() )
	);
	const uint32_t nFlatCount = nExtentCapacity < SIR_FLAT_EXTENTS ? nExtentCapacity : SIR_FLAT_EXTENTS;
	uint32_t *pFlat = static_cast<uint32_t *>( pManager->allocateMetadata( uint64_t( nFlatCount ) * 2 * sizeof( uint32_t ), 64, pSegment->getDomain() ) );
	if ( pHandles == nullptr || pCold == nullptr || pPages == nullptr || pFlat == nullptr ) {
		return false;
	}
	if ( !m_SizeIndex.init( pSegment, nExtentCapacity ) ) {
		return false;
	}
	for ( uint32_t i = 0; i < nMaxHandles; ++i ) {
		pHandles[i].nGeneration = 1;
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
	resetExtentIndex();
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
	m_nMaxHandles = nMaxHandles;
	m_nExtentCapacity = nExtentCapacity;
	m_nCapacity = nUsable;
	return true;
}

bool SIRHandleHeap::configurePinnedSegment( SIRMemorySegment *pSegment )
{
	if ( m_pSegment == nullptr || pSegment == nullptr || m_pPinnedHeap != nullptr ) {
		return false;
	}
	if ( pSegment == m_pSegment || pSegment->getManager() != m_pSegment->getManager() ||
		 pSegment->getReservedBytes() > UINT32_MAX - m_pSegment->getReservedBytes() ) {
		return false;
	}
	void *pStorage = m_pSegment->getManager()->allocateMetadata( sizeof( SIRFreeListAllocator ), alignof( SIRFreeListAllocator ), m_pSegment->getDomain() );
	if ( pStorage == nullptr ) {
		return false;
	}
	SIRFreeListAllocator *pHeap = new ( pStorage ) SIRFreeListAllocator();
	if ( !pHeap->init( pSegment ) ) {
		pHeap->~SIRFreeListAllocator();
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
			m_pSegment->getManager()->allocateMetadata( SIR_EXTENTS_PER_PAGE * sizeof( SIRHandleExtentNode ), 64, m_pSegment->getDomain() )
		);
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
	m_nExtentMaximum = 0;
	m_nNextExtent = 0;
	m_nFreeExtentHead = SIR_EXTENT_NONE;
	m_nAddressRoot = SIR_EXTENT_NONE;
	m_SizeIndex.reset();
	m_bTreeExtents = false;
}

void SIRHandleHeap::promoteExtents( void )
{
	const uint32_t nCount = m_nExtentCount;
	m_nExtentCount = 0;
	m_bTreeExtents = true;
	for ( uint32_t i = 0; i < nCount; ++i ) {
		const uint32_t nIndex = acquireExtent();
		SIRHandleExtentNode& node = extentNode( nIndex );
		node.nOffset = m_pExtentOffsets[i];
		node.nBytes = m_pExtentSizes[i];
		m_SizeIndex.insert( extentSizeKey( nIndex ), nIndex );
	}
	// Flat extents are already address sorted and node IDs are consecutive
	// after resetExtentIndex. Construct the address tree directly in O(N).
	m_nAddressRoot = buildAddressTree( 0, nCount, SIR_EXTENT_NONE );
}

uint32_t SIRHandleHeap::buildAddressTree( uint32_t nFirst, uint32_t nCount, uint32_t nParent )
{
	if ( nCount == 0 ) {
		return SIR_EXTENT_NONE;
	}
	const uint32_t nLeftCount = nCount >> 1;
	const uint32_t nRoot = nFirst + nLeftCount;
	SIRHandleExtentLinks& links = extentNode( nRoot ).address;
	links.nParent = nParent;
	links.nLeft = buildAddressTree( nFirst, nLeftCount, nRoot );
	links.nRight = buildAddressTree( nRoot + 1, nCount - nLeftCount - 1, nRoot );
	updateHeight<false>( nRoot );
	return nRoot;
}

void SIRHandleHeap::demoteExtents( void )
{
	uint32_t nCount = 0;
	uint32_t nMaximum = 0;
	for ( uint32_t i = treeFirst<false>( m_nAddressRoot ); i != SIR_EXTENT_NONE; i = treeNext<false>( i ) ) {
		const SIRHandleExtentNode& node = extentNode( i );
		m_pExtentOffsets[nCount] = node.nOffset;
		m_pExtentSizes[nCount++] = node.nBytes;
		if ( node.nBytes > nMaximum ) {
			nMaximum = node.nBytes;
		}
	}
	resetExtentIndex();
	m_nExtentCount = nCount;
	m_nExtentMaximum = nMaximum;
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
		m_pExtentOffsets[nIndex] += nBytes;
		m_pExtentSizes[nIndex] -= nBytes;
	}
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

uint32_t SIRHandleHeap::lowerBoundOffset( uint32_t nOffset ) const
{
	uint32_t nFirst = 0;
	uint32_t nCount = m_nExtentCount;
	while ( nCount != 0 ) {
		const uint32_t nHalf = nCount >> 1;
		const uint32_t nMiddle = nFirst + nHalf;
		if ( m_pExtentOffsets[nMiddle] < nOffset ) {
			nFirst = nMiddle + 1;
			nCount -= nHalf + 1;
		} else {
			nCount = nHalf;
		}
	}
	return nFirst;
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
	const uint32_t nMove = --m_nExtentCount - nIndex;
	if ( nMove != 0 ) {
		SIRMemoryOps::moveBytes( m_pExtentOffsets + nIndex, m_pExtentOffsets + nIndex + 1, nMove * sizeof( uint32_t ) );
		SIRMemoryOps::moveBytes( m_pExtentSizes + nIndex, m_pExtentSizes + nIndex + 1, nMove * sizeof( uint32_t ) );
	}
}

bool SIRHandleHeap::insertExtent( uint32_t nOffset, uint32_t nBytes )
{
	if ( m_bTreeExtents ) {
		return insertTreeExtent( nOffset, nBytes );
	}
	if ( nBytes == 0 ) {
		return true;
	}
	const uint32_t nNext = lowerBoundOffset( nOffset );
	const bool bPrevious = nNext != 0 && m_pExtentOffsets[nNext - 1] + m_pExtentSizes[nNext - 1] == nOffset;
	const bool bNext = nNext < m_nExtentCount && nOffset + nBytes == m_pExtentOffsets[nNext];
	if ( bPrevious ) {
		m_pExtentSizes[nNext - 1] += nBytes;
		if ( bNext ) {
			m_pExtentSizes[nNext - 1] += m_pExtentSizes[nNext];
			removeExtent( nNext );
		}
		if ( m_pExtentSizes[nNext - 1] > m_nExtentMaximum ) {
			m_nExtentMaximum = m_pExtentSizes[nNext - 1];
		}
		return true;
	}
	if ( bNext ) {
		m_pExtentOffsets[nNext] = nOffset;
		m_pExtentSizes[nNext] += nBytes;
		if ( m_pExtentSizes[nNext] > m_nExtentMaximum ) {
			m_nExtentMaximum = m_pExtentSizes[nNext];
		}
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
	const uint32_t nMove = m_nExtentCount - nNext;
	if ( nMove != 0 ) {
		SIRMemoryOps::moveBytes( m_pExtentOffsets + nNext + 1, m_pExtentOffsets + nNext, nMove * sizeof( uint32_t ) );
		SIRMemoryOps::moveBytes( m_pExtentSizes + nNext + 1, m_pExtentSizes + nNext, nMove * sizeof( uint32_t ) );
	}
	m_pExtentOffsets[nNext] = nOffset;
	m_pExtentSizes[nNext] = nBytes;
	++m_nExtentCount;
	if ( nBytes > m_nExtentMaximum ) {
		m_nExtentMaximum = nBytes;
	}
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

uint32_t SIRHandleHeap::findFittingExtent( uint32_t nBytes, uint32_t nAlignment, uint32_t *pUserOffset, uint32_t *pBlockBytes ) const
{
	if ( m_bTreeExtents ) {
		const uint32_t nFound = findTreeExtent( nBytes, nAlignment, pUserOffset, pBlockBytes );
		return nFound == SIR_EXTENT_NONE ? SIR_HANDLE_NONE : nFound;
	}
	const uint64_t nMinimum = ( static_cast<uint64_t>( nBytes ) + 15 ) & ~15ull;
	if ( nMinimum > m_nExtentMaximum || m_nExtentCount == 0 ) {
		return SIR_HANDLE_NONE;
	}
	const uint32_t nBest =
		SIRSIMD::getKernels().findBestFit32( { m_pExtentOffsets, m_pExtentSizes, m_nExtentCount }, static_cast<uint32_t>( nMinimum ), nAlignment );
	if ( nBest != SIR_HANDLE_NONE ) {
		const uint32_t nOffset = m_pExtentOffsets[nBest];
		const uint32_t nPadding = ( 0u - nOffset ) & ( nAlignment - 1 );
		*pUserOffset = nOffset + nPadding;
		*pBlockBytes = static_cast<uint32_t>( nMinimum ) + nPadding;
		return nBest;
	}
	if ( nBest == SIR_HANDLE_NONE ) {
		m_nExtentMaximum = 0;
		for ( uint32_t i = 0; i < m_nExtentCount; ++i ) {
			if ( m_pExtentSizes[i] > m_nExtentMaximum ) {
				m_nExtentMaximum = m_pExtentSizes[i];
			}
		}
	}
	return nBest;
}

void SIRHandleHeap::trimLogicalTail( void )
{
	while ( m_nExtentCount != 0 ) {
		const uint32_t nLast = m_bTreeExtents ? treeLast<false>( m_nAddressRoot ) : m_nExtentCount - 1;
		if ( extentOffset( nLast ) + extentBytes( nLast ) != m_nHighWater ) {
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
	if ( m_pSegment == nullptr || nBytes == 0 || pHandle == nullptr || !SIR_IS_POWER_OF_TWO( nAlignment ) || nAlignment > m_nPageBytes ||
		 ( m_nFreeHandleHead == SIR_HANDLE_NONE && m_nNextHandle == m_nMaxHandles ) ) {
		return nullptr;
	}
	BlockPlacement placement{ m_nHighWater, 0, 0 };
	uint32_t& nBlockOffset = placement.nBlockOffset;
	uint32_t& nUserOffset = placement.nUserOffset;
	uint32_t& nBlockBytes = placement.nBlockBytes;
	void *pSmall = m_SmallHeap.alloc( nBytes, nAlignment, &nBlockBytes );
	if ( pSmall != nullptr ) {
		nBlockOffset = uint32_t( static_cast<uint8_t *>( pSmall ) - m_pBase );
		nUserOffset = nBlockOffset;
	} else {
		if ( !provisionExtents( m_nMovableLive + 2 ) || !allocateExtent( nBytes, nAlignment, placement ) ) {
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

bool SIRHandleHeap::allocateExtent( uint32_t nBytes, uint32_t nAlignment, BlockPlacement& placement )
{
	uint32_t& nBlockOffset = placement.nBlockOffset;
	uint32_t& nUserOffset = placement.nUserOffset;
	uint32_t& nBlockBytes = placement.nBlockBytes;
	const bool bReusePending =
		m_nPendingBytes != 0 && prepareBlock( m_nPendingOffset, nBytes, nAlignment, &nUserOffset, &nBlockBytes ) && nBlockBytes == m_nPendingBytes;
	if ( !bReusePending && !flushPendingExtent() ) {
		return false;
	}
	const uint32_t nChosenExtent = bReusePending ? SIR_HANDLE_NONE : findFittingExtent( nBytes, nAlignment, &nUserOffset, &nBlockBytes );
	if ( nChosenExtent != SIR_HANDLE_NONE ) {
		nBlockOffset = extentOffset( nChosenExtent );
	}
	if ( bReusePending ) {
		nBlockOffset = m_nPendingOffset;
		m_nPendingBytes = 0;
	} else if ( nChosenExtent == SIR_HANDLE_NONE ) {
		if ( !prepareBlock( nBlockOffset, nBytes, nAlignment, &nUserOffset, &nBlockBytes ) ) {
			return false;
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
		consumeExtent( nChosenExtent, nBlockBytes );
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
					nExtent = lowerBoundOffset( nCursor );
					if ( nExtent == m_nExtentCount ) {
						nExtent = SIR_EXTENT_NONE;
					}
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
	for ( uint32_t i = m_bTreeExtents ? treeFirst<false>( m_nAddressRoot ) : 0; m_bTreeExtents ? i != SIR_EXTENT_NONE : i < m_nExtentCount;
		i = m_bTreeExtents ? treeNext<false>( i ) : i + 1 ) {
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
	return true;
}

bool SIRHandleHeap::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nLiveCount != 0 || m_nLifetimeGeneration == UINT64_MAX || !trimUnusedPages() ) {
		return false;
	}
	if ( m_pPinnedHeap != nullptr ) {
		if ( !m_pPinnedHeap->shutdown() ) {
			return false;
		}
		m_pPinnedHeap->~SIRFreeListAllocator();
		m_pPinnedHeap = nullptr;
		m_pPinnedBase = nullptr;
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
		for ( uint32_t i = 0; i < m_nExtentCount; ++i ) {
			if ( m_pExtentSizes[i] > nLargest ) {
				nLargest = m_pExtentSizes[i];
			}
		}
	}
	if ( m_nPendingBytes != 0 ) {
		uint32_t nPrevious = SIR_EXTENT_NONE;
		uint32_t nNext = SIR_EXTENT_NONE;
		if ( m_bTreeExtents ) {
			treeNeighbors( m_nPendingOffset, &nPrevious, &nNext );
		} else {
			const uint32_t nPosition = lowerBoundOffset( m_nPendingOffset );
			nPrevious = nPosition == 0 ? SIR_EXTENT_NONE : nPosition - 1;
			nNext = nPosition == m_nExtentCount ? SIR_EXTENT_NONE : nPosition;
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
			const uint32_t nPosition = lowerBoundOffset( m_nCompactionSearchOffset );
			if ( nPosition < m_nExtentCount ) {
				nCandidate = nPosition;
			}
		}
		bool bAdvance = true;
		while ( nCandidate != SIR_EXTENT_NONE && extentOffset( nCandidate ) < desc.nBlockOffset ) {
			if ( pProgress->nCandidates == budget.nMaximumCandidates ) {
				bAdvance = false;
				break;
			}
			++pProgress->nCandidates;
			const uint32_t nOffset = extentOffset( nCandidate );
			const uint32_t nCapacity = extentBytes( nCandidate );
			uint32_t nUser = 0;
			uint32_t nBytes = 0;
			m_nCompactionSearchOffset = nOffset + nCapacity;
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
				nCandidate = nCandidate + 1 < m_nExtentCount ? nCandidate + 1 : SIR_EXTENT_NONE;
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
