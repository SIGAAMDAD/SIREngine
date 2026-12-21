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

#include <Core/Strings/Editing/SIRRopeString.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRStringOps.h>

SIRRopeEditor::SIRRopeEditor( SIRRopeNode *pNodes, uint32_t nCapacity ) noexcept
	: m_pNodes( pNodes ),
	  m_nCapacity( pNodes == nullptr || nCapacity > UINT32_MAX / sizeof( SIRRopeNode ) ? 0 : nCapacity )
{
	clear();
}

uint32_t SIRRopeEditor::getByteLength( void ) const noexcept
{
	return bytes( m_iRoot );
}

uint32_t SIRRopeEditor::getFreeNodeCount( void ) const noexcept
{
	return m_nFree;
}

uint32_t SIRRopeEditor::getHeight( void ) const noexcept
{
	return height( m_iRoot );
}

SIRRopeNode& SIRRopeEditor::node( uint32_t iNode ) noexcept
{
	return m_pNodes[iNode - 1];
}

const SIRRopeNode& SIRRopeEditor::node( uint32_t iNode ) const noexcept
{
	return m_pNodes[iNode - 1];
}

uint32_t SIRRopeEditor::bytes( uint32_t iNode ) const noexcept
{
	return iNode == 0 ? 0 : node( iNode ).nSubtreeBytes;
}

uint32_t SIRRopeEditor::height( uint32_t iNode ) const noexcept
{
	return iNode == 0 ? 0 : node( iNode ).nHeight;
}

uint32_t SIRRopeEditor::allocate( SIRStringView view ) noexcept
{
	// Public edit operations preflight all nodes before entering the mutation phase.
	SIR_ASSERT( m_nFree != 0 );
	const uint32_t iNode = m_iFree == 0 ? ++m_nVirgin : m_iFree;
	if ( m_iFree != 0 ) {
		m_iFree = node( iNode ).iLeft;
	}
	--m_nFree;
	node( iNode ) = { view, 0, 0, view.getSize(), 1 };
	return iNode;
}

void SIRRopeEditor::update( uint32_t iRoot ) noexcept
{
	SIRRopeNode& root = node( iRoot );
	root.nSubtreeBytes = bytes( root.iLeft ) + root.view.getSize() + bytes( root.iRight );
	const uint32_t nLeftHeight = height( root.iLeft );
	const uint32_t nRightHeight = height( root.iRight );
	root.nHeight = 1 + ( nLeftHeight > nRightHeight ? nLeftHeight : nRightHeight );
}

uint32_t SIRRopeEditor::rotateLeft( uint32_t iRoot ) noexcept
{
	const uint32_t iRight = node( iRoot ).iRight;
	node( iRoot ).iRight = node( iRight ).iLeft;
	node( iRight ).iLeft = iRoot;
	update( iRoot );
	update( iRight );
	return iRight;
}

uint32_t SIRRopeEditor::rotateRight( uint32_t iRoot ) noexcept
{
	const uint32_t iLeft = node( iRoot ).iLeft;
	node( iRoot ).iLeft = node( iLeft ).iRight;
	node( iLeft ).iRight = iRoot;
	update( iRoot );
	update( iLeft );
	return iLeft;
}

uint32_t SIRRopeEditor::rebalance( uint32_t iRoot ) noexcept
{
	update( iRoot );
	const uint32_t iLeft = node( iRoot ).iLeft;
	const uint32_t iRight = node( iRoot ).iRight;
	if ( height( iLeft ) > height( iRight ) + 1 ) {
		if ( height( node( iLeft ).iRight ) > height( node( iLeft ).iLeft ) ) {
			node( iRoot ).iLeft = rotateLeft( iLeft );
		}
		return rotateRight( iRoot );
	}
	if ( height( iRight ) > height( iLeft ) + 1 ) {
		if ( height( node( iRight ).iLeft ) > height( node( iRight ).iRight ) ) {
			node( iRoot ).iRight = rotateRight( iRight );
		}
		return rotateLeft( iRoot );
	}
	return iRoot;
}

uint32_t SIRRopeEditor::join( uint32_t iLeft, uint32_t iMiddle, uint32_t iRight ) noexcept
{
	if ( height( iLeft ) > height( iRight ) + 1 ) {
		node( iLeft ).iRight = join( node( iLeft ).iRight, iMiddle, iRight );
		return rebalance( iLeft );
	}
	if ( height( iRight ) > height( iLeft ) + 1 ) {
		node( iRight ).iLeft = join( iLeft, iMiddle, node( iRight ).iLeft );
		return rebalance( iRight );
	}
	node( iMiddle ).iLeft = iLeft;
	node( iMiddle ).iRight = iRight;
	update( iMiddle );
	return iMiddle;
}

uint32_t SIRRopeEditor::detachFirst( uint32_t iRoot, uint32_t& iFirst ) noexcept
{
	if ( node( iRoot ).iLeft == 0 ) {
		iFirst = iRoot;
		return node( iRoot ).iRight;
	}
	node( iRoot ).iLeft = detachFirst( node( iRoot ).iLeft, iFirst );
	return rebalance( iRoot );
}

uint32_t SIRRopeEditor::merge( uint32_t iLeft, uint32_t iRight ) noexcept
{
	if ( iLeft == 0 ) {
		return iRight;
	}
	if ( iRight == 0 ) {
		return iLeft;
	}
	uint32_t iMiddle = 0;
	const uint32_t iRemainder = detachFirst( iRight, iMiddle );
	return join( iLeft, iMiddle, iRemainder );
}

void SIRRopeEditor::split( uint32_t iRoot, uint32_t iPosition, uint32_t& iLeft, uint32_t& iRight ) noexcept
{
	if ( iRoot == 0 ) {
		iLeft = 0;
		iRight = 0;
		return;
	}
	const uint32_t iOldLeft = node( iRoot ).iLeft;
	const uint32_t iOldRight = node( iRoot ).iRight;
	const SIRStringView view = node( iRoot ).view;
	const uint32_t nLeft = bytes( iOldLeft );
	const uint32_t nEnd = nLeft + view.getSize();
	if ( iPosition < nLeft ) {
		uint32_t iRemainder = 0;
		split( iOldLeft, iPosition, iLeft, iRemainder );
		iRight = join( iRemainder, iRoot, iOldRight );
	} else if ( iPosition > nEnd ) {
		uint32_t iRemainder = 0;
		split( iOldRight, iPosition - nEnd, iRemainder, iRight );
		iLeft = join( iOldLeft, iRoot, iRemainder );
	} else if ( iPosition == nLeft ) {
		iLeft = iOldLeft;
		iRight = join( 0, iRoot, iOldRight );
	} else if ( iPosition == nEnd ) {
		iLeft = join( iOldLeft, iRoot, 0 );
		iRight = iOldRight;
	} else {
		const uint32_t nPrefix = iPosition - nLeft;
		const uint32_t iSuffix = allocate( { view.getData() + nPrefix, view.getSize() - nPrefix } );
		node( iRoot ).view = view.substr( 0, nPrefix );
		iLeft = join( iOldLeft, iRoot, 0 );
		iRight = join( 0, iSuffix, iOldRight );
	}
}

bool SIRRopeEditor::isBoundary( uint32_t iPosition ) const noexcept
{
	uint32_t iNode = m_iRoot;
	while ( iNode != 0 ) {
		const SIRRopeNode& current = node( iNode );
		const uint32_t nLeft = bytes( current.iLeft );
		const uint32_t nEnd = nLeft + current.view.getSize();
		if ( iPosition == nLeft || iPosition == nEnd ) {
			return true;
		}
		if ( iPosition < nLeft ) {
			iNode = current.iLeft;
		} else if ( iPosition > nEnd ) {
			iPosition -= nEnd;
			iNode = current.iRight;
		} else {
			return false;
		}
	}
	return iPosition == 0;
}

bool SIRRopeEditor::tryGetByte( uint32_t iByte, char& nByte ) const noexcept
{
	if ( iByte >= getByteLength() ) {
		return false;
	}
	uint32_t iNode = m_iRoot;
	while ( iNode != 0 ) {
		const SIRRopeNode& current = node( iNode );
		const uint32_t nLeft = bytes( current.iLeft );
		if ( iByte < nLeft ) {
			iNode = current.iLeft;
			continue;
		}
		iByte -= nLeft;
		if ( iByte < current.view.getSize() ) {
			nByte = current.view.getData()[iByte];
			return true;
		}
		iByte -= current.view.getSize();
		iNode = current.iRight;
	}
	return false;
}

bool SIRRopeEditor::tryInsert( uint32_t iPosition, SIRStringView view ) noexcept
{
	if ( !SIRStringOps::isValid( view ) || iPosition > getByteLength() ) {
		return false;
	}
	if ( view.getSize() == 0 ) {
		return true;
	}
	if ( SIRStringOps::overlaps( view, { reinterpret_cast<const char *>( m_pNodes ), static_cast<uint32_t>( m_nCapacity * sizeof( SIRRopeNode ) ) } ) ) {
		return false;
	}
	if ( view.getSize() > UINT32_MAX - getByteLength() ) {
		return false;
	}
	if ( m_iRoot == 0 ) {
		if ( m_nFree == 0 ) {
			return false;
		}
		m_iRoot = allocate( view );
		return true;
	}
	const uint32_t nRequired = isBoundary( iPosition ) ? 1 : 2;
	if ( m_nFree < nRequired ) {
		return false;
	}
	uint32_t iLeft = 0;
	uint32_t iRight = 0;
	split( m_iRoot, iPosition, iLeft, iRight );
	m_iRoot = join( iLeft, allocate( view ), iRight );
	return true;
}

bool SIRRopeEditor::tryErase( uint32_t iPosition, uint32_t nBytes ) noexcept
{
	if ( iPosition > getByteLength() ) {
		return false;
	}
	if ( nBytes > getByteLength() - iPosition ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	const uint32_t nRequired = static_cast<uint32_t>( !isBoundary( iPosition ) ) + static_cast<uint32_t>( !isBoundary( iPosition + nBytes ) );
	if ( m_nFree < nRequired ) {
		return false;
	}
	uint32_t iLeft = 0;
	uint32_t iRest = 0;
	uint32_t iRemoved = 0;
	uint32_t iRight = 0;
	split( m_iRoot, iPosition, iLeft, iRest );
	split( iRest, nBytes, iRemoved, iRight );
	releaseTree( iRemoved );
	m_iRoot = merge( iLeft, iRight );
	return true;
}

void SIRRopeEditor::releaseTree( uint32_t iRoot ) noexcept
{
	if ( iRoot == 0 ) {
		return;
	}
	releaseTree( node( iRoot ).iLeft );
	releaseTree( node( iRoot ).iRight );
	node( iRoot ) = {};
	node( iRoot ).iLeft = m_iFree;
	m_iFree = iRoot;
	++m_nFree;
}

bool SIRRopeEditor::overlapsTree( uint32_t iRoot, SIRStringView output ) const noexcept
{
	if ( iRoot == 0 ) {
		return false;
	}
	const SIRRopeNode& current = node( iRoot );
	return SIRStringOps::overlaps( output, current.view ) || overlapsTree( current.iLeft, output ) || overlapsTree( current.iRight, output );
}

void SIRRopeEditor::copyTree( uint32_t iRoot, char *pOutput, uint32_t& iOutput ) const noexcept
{
	if ( iRoot == 0 ) {
		return;
	}
	const SIRRopeNode& current = node( iRoot );
	copyTree( current.iLeft, pOutput, iOutput );
	memcpy( pOutput + iOutput, current.view.getData(), current.view.getSize() );
	iOutput += current.view.getSize();
	copyTree( current.iRight, pOutput, iOutput );
}

bool SIRRopeEditor::tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept
{
	const uint32_t nLength = getByteLength();
	const bool eResult = SIRStringOps::validateCopyOutput(
		pszOutput, nCapacity, nLength, { reinterpret_cast<const char *>( m_pNodes ), static_cast<uint32_t>( m_nCapacity * sizeof( SIRRopeNode ) ) } );
	if ( !eResult ) {
		return eResult;
	}
	if ( overlapsTree( m_iRoot, { pszOutput, nLength + 1 } ) ) {
		return false;
	}
	uint32_t iOutput = 0;
	copyTree( m_iRoot, pszOutput, iOutput );
	pszOutput[nLength] = '\0';
	return true;
}

void SIRRopeEditor::clear( void ) noexcept
{
	m_iRoot = 0;
	m_iFree = 0;
	m_nVirgin = 0;
	m_nFree = m_nCapacity;
}

bool SIRRopeEditor::extendLast( uint32_t iRoot, SIRStringView backing, uint32_t iOffset, uint32_t nBytes ) noexcept
{
	SIRRopeNode& current = node( iRoot );
	if ( current.iRight != 0 ) {
		if ( !extendLast( current.iRight, backing, iOffset, nBytes ) ) {
			return false;
		}
	} else {
		if ( current.view.getSize() > iOffset || current.view.getData() != backing.getData() + iOffset - current.view.getSize() ) {
			return false;
		}
		current.view = { current.view.getData(), current.view.getSize() + nBytes };
	}
	update( iRoot );
	return true;
}

bool SIRRopeEditor::tryAppendContiguous( SIRStringView backing, uint32_t iOffset, uint32_t nBytes ) noexcept
{
	if ( !SIRStringOps::isValid( backing ) || iOffset > backing.getSize() || nBytes > backing.getSize() - iOffset ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	if ( nBytes > UINT32_MAX - getByteLength() ) {
		return false;
	}
	const SIRStringView view{ backing.getData() + iOffset, nBytes };
	if ( SIRStringOps::overlaps( view, { reinterpret_cast<const char *>( m_pNodes ), static_cast<uint32_t>( m_nCapacity * sizeof( SIRRopeNode ) ) } ) ) {
		return false;
	}
	if ( m_iRoot != 0 && extendLast( m_iRoot, backing, iOffset, nBytes ) ) {
		return true;
	}
	return tryInsert( getByteLength(), view );
}

SIRRopeString::SIRRopeString( void ) noexcept
	: SIRString( max_size(), getDefaultAllocator(), SIRStringEncoding::Raw, 64, true, 4096 )
{
}

SIRRopeString::SIRRopeString( SIRStringPool& rPool, uint32_t nNodes ) noexcept
	: SIRString( max_size(), getDefaultAllocator(), SIRStringEncoding::Raw, 64, true, nNodes )
{
	SIR_CHECK( nNodes && tryBindPool( rPool ) );
}

uint32_t SIRRopeString::getHeight( void ) const noexcept
{
	uint32_t nCount = SIRSegmentedText::count( getEncodedExternal(), size() );
	uint32_t nHeight = 0;
	while ( nCount ) {
		++nHeight;
		nCount >>= 1;
	}
	return nHeight;
}

uint32_t SIRRopeString::getFreeNodeCount( void ) const noexcept
{
	return getSegmentLimit() - SIRSegmentedText::count( getEncodedExternal(), size() );
}

bool SIRRopeString::tryAppendContiguous( SIRStringView backing, uint32_t iOffset, uint32_t nBytes ) noexcept
{
	SIRStringView view;
	return backing.try_substr( iOffset, nBytes, view ) && view.size() == nBytes && tryAppend( view );
}

#include <Core/Strings/Editing/SIRStringEditPublication.h>

bool SIRRopeEditor::tryPublish( SIRStringPool& rPool, SIRString& rOutput ) const noexcept
{
	return SIRPublishScopedText( *this, rPool, rOutput );
}
