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

#include <Core/Memory/Heaps/SIRPagedExtentIndex.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>
#include <cstring>

uint64_t SIRPagedExtentIndex::getRequiredMetadataBytes( uint32_t nEntries )
{
	const uint64_t nNodes = uint64_t( nEntries ) / 7 + 16;
	const uint64_t nPages = ( nNodes + PAGE_NODES - 1 ) / PAGE_NODES;
	const uint64_t nPageBytes = SIRVirtualMemory::getPageSize();
	return SIR_ALIGN_UP( nPages * sizeof( Node * ), nPageBytes ) + nPages * SIR_ALIGN_UP( PAGE_NODES * sizeof( Node ), nPageBytes );
}

bool SIRPagedExtentIndex::init( SIRMemorySegment *pSegment, uint32_t nEntries )
{
	if ( m_pSegment != nullptr || pSegment == nullptr ) {
		return false;
	}
	m_pSegment = pSegment;
	m_nCapacity = nEntries / 7 + 16;
	m_nProvisioned = 0;
	const uint32_t nPages = ( m_nCapacity + PAGE_NODES - 1 ) / PAGE_NODES;
	m_pPages = static_cast<Node **>( pSegment->getManager()->allocateRecyclableMetadata( uint64_t( nPages ) * sizeof( Node * ), pSegment->getDomain() ) );
	reset();
	if ( m_pPages == nullptr ) {
		m_pSegment = nullptr;
		return false;
	}
	return true;
}

bool SIRPagedExtentIndex::reserve( uint32_t nEntries )
{
	uint32_t nRequired = nEntries / 7 + 16;
	nRequired = nRequired < m_nCapacity ? nRequired : m_nCapacity;
	while ( m_nProvisioned < nRequired ) {
		Node *pPage = static_cast<Node *>( m_pSegment->getManager()->allocateRecyclableMetadata( PAGE_NODES * sizeof( Node ), m_pSegment->getDomain() ) );
		if ( pPage == nullptr ) {
			return false;
		}
		m_pPages[m_nProvisioned / PAGE_NODES] = pPage;
		m_nProvisioned += PAGE_NODES;
	}
	return true;
}

bool SIRPagedExtentIndex::shutdown( void )
{
	if ( m_pSegment == nullptr ) {
		return true;
	}
	SIRMemoryManager *pManager = m_pSegment->getManager();
	const SIRMemoryDomain eDomain = m_pSegment->getDomain();
	while ( m_nProvisioned != 0 ) {
		const uint32_t nPage = m_nProvisioned / PAGE_NODES - 1;
		if ( !pManager->releaseRecyclableMetadata( m_pPages[nPage], PAGE_NODES * sizeof( Node ), eDomain ) ) {
			return false;
		}
		m_nProvisioned -= PAGE_NODES;
	}
	const uint32_t nPages = ( m_nCapacity + PAGE_NODES - 1 ) / PAGE_NODES;
	if ( !pManager->releaseRecyclableMetadata( m_pPages, uint64_t( nPages ) * sizeof( Node * ), eDomain ) ) {
		return false;
	}
	m_pPages = nullptr;
	m_pSegment = nullptr;
	m_nCapacity = 0;
	reset();
	return true;
}

void SIRPagedExtentIndex::reset( void )
{
	m_nNext = 0;
	m_nFree = INVALID;
	m_nRoot = INVALID;
}

SIRPagedExtentIndex::Node& SIRPagedExtentIndex::node( uint32_t nIndex ) const
{
	return m_pPages[nIndex / PAGE_NODES][nIndex % PAGE_NODES];
}

uint32_t SIRPagedExtentIndex::acquire( bool bLeaf, uint32_t nParent )
{
	// reserve() bounds all split allocations by the minimum occupancy of
	// every non-root node, with additional capacity for split propagation.
	uint32_t nIndex = m_nFree;
	if ( nIndex == INVALID ) {
		nIndex = m_nNext++;
	} else {
		m_nFree = node( nIndex ).nParent;
	}
	Node& entry = node( nIndex );
	entry.nCount = 0;
	entry.nParent = nParent;
	entry.bLeaf = bLeaf;
	return nIndex;
}

void SIRPagedExtentIndex::recycle( uint32_t nIndex )
{
	node( nIndex ).nParent = m_nFree;
	m_nFree = nIndex;
}

uint32_t SIRPagedExtentIndex::position( const Node& entry, uint64_t nKey ) const
{
	uint32_t nFirst = 0;
	uint32_t nCount = entry.nCount;
	while ( nCount != 0 ) {
		const uint32_t nHalf = nCount / 2;
		const uint32_t nMiddle = nFirst + nHalf;
		if ( entry.nKeys[nMiddle] < nKey ) {
			nFirst = nMiddle + 1;
			nCount -= nHalf + 1;
		} else {
			nCount = nHalf;
		}
	}
	return nFirst;
}

uint32_t SIRPagedExtentIndex::leafFor( uint64_t nKey ) const
{
	uint32_t nIndex = m_nRoot;
	while ( nIndex != INVALID && !node( nIndex ).bLeaf ) {
		const Node& entry = node( nIndex );
		uint32_t nPosition = position( entry, nKey );
		if ( nPosition == entry.nCount ) {
			--nPosition;
		}
		nIndex = entry.nValues[nPosition];
	}
	return nIndex;
}

uint32_t SIRPagedExtentIndex::childPosition( const Node& parent, uint32_t nChild ) const
{
	uint32_t i = 0;
	while ( i < parent.nCount && parent.nValues[i] != nChild ) {
		++i;
	}
	return i;
}

void SIRPagedExtentIndex::insertEntry( Node& entry, uint32_t nPosition, uint64_t nKey, uint32_t nValue )
{
	const uint32_t nMove = entry.nCount - nPosition;
	SIRMemoryOps::moveBytes( entry.nKeys + nPosition + 1, entry.nKeys + nPosition, nMove * sizeof( uint64_t ) );
	SIRMemoryOps::moveBytes( entry.nValues + nPosition + 1, entry.nValues + nPosition, nMove * sizeof( uint32_t ) );
	entry.nKeys[nPosition] = nKey;
	entry.nValues[nPosition] = nValue;
	++entry.nCount;
}

void SIRPagedExtentIndex::eraseEntry( Node& entry, uint32_t nPosition )
{
	const uint32_t nMove = --entry.nCount - nPosition;
	SIRMemoryOps::moveBytes( entry.nKeys + nPosition, entry.nKeys + nPosition + 1, nMove * sizeof( uint64_t ) );
	SIRMemoryOps::moveBytes( entry.nValues + nPosition, entry.nValues + nPosition + 1, nMove * sizeof( uint32_t ) );
}

void SIRPagedExtentIndex::updateParents( uint32_t nIndex )
{
	while ( node( nIndex ).nParent != INVALID ) {
		const Node& entry = node( nIndex );
		Node& parent = node( entry.nParent );
		const uint32_t nPosition = childPosition( parent, nIndex );
		const uint64_t nKey = entry.nKeys[entry.nCount - 1];
		if ( parent.nKeys[nPosition] == nKey ) {
			return;
		}
		parent.nKeys[nPosition] = nKey;
		nIndex = entry.nParent;
	}
}

void SIRPagedExtentIndex::split( uint32_t nIndex )
{
	while ( node( nIndex ).nCount > FANOUT ) {
		Node& entry = node( nIndex );
		const uint32_t nParent = entry.nParent;
		const uint32_t nRight = acquire( entry.bLeaf, nParent );
		Node& right = node( nRight );
		right.nCount = entry.nCount - MINIMUM;
		std::memcpy( right.nKeys, entry.nKeys + MINIMUM, right.nCount * sizeof( uint64_t ) );
		std::memcpy( right.nValues, entry.nValues + MINIMUM, right.nCount * sizeof( uint32_t ) );
		entry.nCount = MINIMUM;
		if ( !right.bLeaf ) {
			for ( uint32_t i = 0; i < right.nCount; ++i ) {
				node( right.nValues[i] ).nParent = nRight;
			}
		}
		const uint64_t nLeftKey = entry.nKeys[entry.nCount - 1];
		const uint64_t nRightKey = right.nKeys[right.nCount - 1];
		if ( nParent == INVALID ) {
			m_nRoot = acquire( false, INVALID );
			entry.nParent = m_nRoot;
			right.nParent = m_nRoot;
			insertEntry( node( m_nRoot ), 0, nLeftKey, nIndex );
			insertEntry( node( m_nRoot ), 1, nRightKey, nRight );
			return;
		}
		Node& parent = node( nParent );
		const uint32_t nPosition = childPosition( parent, nIndex );
		parent.nKeys[nPosition] = nLeftKey;
		insertEntry( parent, nPosition + 1, nRightKey, nRight );
		nIndex = nParent;
	}
	updateParents( nIndex );
}

void SIRPagedExtentIndex::insert( uint64_t nKey, uint32_t nValue )
{
	if ( m_nRoot == INVALID ) {
		m_nRoot = acquire( true, INVALID );
	}
	const uint32_t nLeaf = leafFor( nKey );
	Node& entry = node( nLeaf );
	insertEntry( entry, position( entry, nKey ), nKey, nValue );
	split( nLeaf );
}

void SIRPagedExtentIndex::repair( uint32_t nIndex )
{
	while ( nIndex != m_nRoot && node( nIndex ).nCount < MINIMUM ) {
		Node& entry = node( nIndex );
		const uint32_t nParent = entry.nParent;
		Node& parent = node( nParent );
		const uint32_t nPosition = childPosition( parent, nIndex );
		const uint32_t nLeftPosition = nPosition != 0 ? nPosition - 1 : nPosition;
		const uint32_t nLeft = parent.nValues[nLeftPosition];
		const uint32_t nRight = parent.nValues[nLeftPosition + 1];
		Node& left = node( nLeft );
		Node& right = node( nRight );
		if ( left.nCount + right.nCount <= FANOUT ) {
			std::memcpy( left.nKeys + left.nCount, right.nKeys, right.nCount * sizeof( uint64_t ) );
			std::memcpy( left.nValues + left.nCount, right.nValues, right.nCount * sizeof( uint32_t ) );
			if ( !left.bLeaf ) {
				for ( uint32_t i = 0; i < right.nCount; ++i ) {
					node( right.nValues[i] ).nParent = nLeft;
				}
			}
			left.nCount += right.nCount;
			parent.nKeys[nLeftPosition] = left.nKeys[left.nCount - 1];
			eraseEntry( parent, nLeftPosition + 1 );
			recycle( nRight );
			nIndex = nParent;
			continue;
		}
		// A deletion reduces occupancy by one; one adjacent entry suffices.
		if ( left.nCount < MINIMUM ) {
			insertEntry( left, left.nCount, right.nKeys[0], right.nValues[0] );
			if ( !left.bLeaf ) {
				node( right.nValues[0] ).nParent = nLeft;
			}
			eraseEntry( right, 0 );
		} else {
			const uint32_t nLast = left.nCount - 1;
			insertEntry( right, 0, left.nKeys[nLast], left.nValues[nLast] );
			if ( !right.bLeaf ) {
				node( left.nValues[nLast] ).nParent = nRight;
			}
			--left.nCount;
		}
		parent.nKeys[nLeftPosition] = left.nKeys[left.nCount - 1];
		parent.nKeys[nLeftPosition + 1] = right.nKeys[right.nCount - 1];
		updateParents( nParent );
		return;
	}
	Node& root = node( m_nRoot );
	if ( !root.bLeaf && root.nCount == 1 ) {
		const uint32_t nOld = m_nRoot;
		m_nRoot = root.nValues[0];
		node( m_nRoot ).nParent = INVALID;
		recycle( nOld );
	} else if ( root.nCount == 0 ) {
		recycle( m_nRoot );
		m_nRoot = INVALID;
	} else {
		updateParents( nIndex );
	}
}

void SIRPagedExtentIndex::remove( uint64_t nKey )
{
	const uint32_t nLeaf = leafFor( nKey );
	if ( nLeaf == INVALID ) {
		return;
	}
	Node& entry = node( nLeaf );
	const uint32_t nPosition = position( entry, nKey );
	if ( nPosition == entry.nCount || entry.nKeys[nPosition] != nKey ) {
		return;
	}
	eraseEntry( entry, nPosition );
	repair( nLeaf );
}

uint32_t SIRPagedExtentIndex::lowerBound( uint64_t nKey ) const
{
	Cursor cursor;
	return lowerBound( nKey, cursor );
}

uint32_t SIRPagedExtentIndex::lowerBound( uint64_t nKey, Cursor& cursor ) const
{
	cursor.nNode = INVALID;
	uint32_t nIndex = m_nRoot;
	while ( nIndex != INVALID ) {
		const Node& entry = node( nIndex );
		const uint32_t nPosition = position( entry, nKey );
		if ( nPosition == entry.nCount ) {
			return INVALID;
		}
		if ( entry.bLeaf ) {
			cursor = { nIndex, nPosition };
			return entry.nValues[nPosition];
		}
		nIndex = entry.nValues[nPosition];
	}
	return INVALID;
}

uint32_t SIRPagedExtentIndex::next( Cursor& cursor ) const
{
	if ( cursor.nNode == INVALID ) {
		return INVALID;
	}
	uint32_t nIndex = cursor.nNode;
	const Node& leaf = node( nIndex );
	if ( ++cursor.nPosition < leaf.nCount ) {
		return leaf.nValues[cursor.nPosition];
	}
	uint32_t nParent = leaf.nParent;
	while ( nParent != INVALID ) {
		const Node& parent = node( nParent );
		const uint32_t nPosition = childPosition( parent, nIndex ) + 1;
		if ( nPosition < parent.nCount ) {
			nIndex = parent.nValues[nPosition];
			while ( !node( nIndex ).bLeaf ) {
				nIndex = node( nIndex ).nValues[0];
			}
			cursor = { nIndex, 0 };
			return node( nIndex ).nValues[0];
		}
		nIndex = nParent;
		nParent = parent.nParent;
	}
	cursor.nNode = INVALID;
	return INVALID;
}

uint32_t SIRPagedExtentIndex::last( void ) const
{
	if ( m_nRoot == INVALID ) {
		return INVALID;
	}
	uint32_t nIndex = m_nRoot;
	while ( !node( nIndex ).bLeaf ) {
		const Node& entry = node( nIndex );
		nIndex = entry.nValues[entry.nCount - 1];
	}
	const Node& entry = node( nIndex );
	return entry.nValues[entry.nCount - 1];
}
