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

#include <Core/Strings/Storage/SIRCordString.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRStringOps.h>

SIRCordEditor::SIRCordEditor() noexcept
	: m_pSlots( m_Inline ),
	  m_nCapacity( 2 )
{
}

SIRCordEditor::SIRCordEditor( SIRSharedString *pSlots, uint32_t nCapacity ) noexcept
	: m_pSlots( pSlots ),
	  m_nCapacity( pSlots == nullptr || nCapacity > UINT32_MAX / sizeof( SIRSharedString ) ? 0 : nCapacity )
{
}

SIRCordEditor::~SIRCordEditor() noexcept
{
	clear();
}

uint32_t SIRCordEditor::getByteLength( void ) const noexcept
{
	return m_nLength;
}

uint32_t SIRCordEditor::getChunkCount( void ) const noexcept
{
	return m_nCount;
}

uint32_t SIRCordEditor::indexOf( uint32_t iChunk ) const noexcept
{
	// At most one wrap, without unsigned overflow or integer division.
	const uint32_t nUntilWrap = m_nCapacity - m_iHead;
	return iChunk < nUntilWrap ? m_iHead + iChunk : iChunk - nUntilWrap;
}

bool SIRCordEditor::tryGetChunk( uint32_t iChunk, SIRStringView& view ) const noexcept
{
	if ( iChunk >= m_nCount ) {
		return false;
	}
	view = m_pSlots[indexOf( iChunk )].getView();
	return true;
}

bool SIRCordEditor::tryAppend( const SIRSharedString& chunk ) noexcept
{
	return tryInsert( chunk, false );
}

bool SIRCordEditor::tryPrepend( const SIRSharedString& chunk ) noexcept
{
	return tryInsert( chunk, true );
}

bool SIRCordEditor::tryInsert( const SIRSharedString& chunk, bool bPrepend ) noexcept
{
	const SIRStringView chunkView = chunk.getView();
	const uint32_t nBytes = chunkView.getSize();
	if ( m_pIndex != nullptr &&
		 SIRStringOps::overlaps( chunkView, { reinterpret_cast<const char *>( m_pIndex ), m_nCapacity * static_cast<uint32_t>( sizeof( uint32_t ) ) } ) ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	if ( m_nCount == m_nCapacity ) {
		return false;
	}
	if ( nBytes > UINT32_MAX - m_nLength ) {
		return false;
	}
	const uint32_t iSlot = bPrepend ? ( m_iHead == 0 ? m_nCapacity - 1 : m_iHead - 1 ) : indexOf( m_nCount );
	const bool eResult = m_pSlots[iSlot].tryShare( chunk );
	if ( !eResult ) {
		return eResult;
	}
	if ( bPrepend ) {
		m_iHead = iSlot;
	}
	updateIndex( iSlot, nBytes, false );
	++m_nCount;
	m_nLength += nBytes;
	return true;
}

bool SIRCordEditor::tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept
{
	if ( pszOutput == nullptr ) {
		return false;
	}
	if ( nCapacity <= m_nLength ) {
		return false;
	}
	const SIRStringView output{ pszOutput, m_nLength + 1 };
	if ( SIRStringOps::overlaps( output, { reinterpret_cast<const char *>( m_pSlots ), static_cast<uint32_t>( m_nCapacity * sizeof( SIRSharedString ) ) } ) ) {
		return false;
	}
	if ( m_pIndex != nullptr &&
		 SIRStringOps::overlaps( output, { reinterpret_cast<const char *>( m_pIndex ), m_nCapacity * static_cast<uint32_t>( sizeof( uint32_t ) ) } ) ) {
		return false;
	}
	for ( uint32_t iChunk = 0; iChunk < m_nCount; ++iChunk ) {
		if ( SIRStringOps::overlaps( output, m_pSlots[indexOf( iChunk )].getView() ) ) {
			return false;
		}
	}
	uint32_t iOutput = 0;
	for ( uint32_t iChunk = 0; iChunk < m_nCount; ++iChunk ) {
		const SIRStringView view = m_pSlots[indexOf( iChunk )].getView();
		memcpy( pszOutput + iOutput, view.getData(), view.getSize() );
		iOutput += view.getSize();
	}
	pszOutput[iOutput] = '\0';
	return true;
}

bool SIRCordEditor::tryPopFront( void ) noexcept
{
	if ( m_nCount == 0 ) {
		return false;
	}
	const uint32_t nBytes = m_pSlots[m_iHead].getView().getSize();
	updateIndex( m_iHead, nBytes, true );
	m_nLength -= nBytes;
	m_pSlots[m_iHead].reset();
	m_iHead = indexOf( 1 );
	--m_nCount;
	return true;
}

bool SIRCordEditor::tryPopBack( void ) noexcept
{
	if ( m_nCount == 0 ) {
		return false;
	}
	const uint32_t iSlot = indexOf( --m_nCount );
	const uint32_t nBytes = m_pSlots[iSlot].getView().getSize();
	updateIndex( iSlot, nBytes, true );
	m_nLength -= nBytes;
	m_pSlots[iSlot].reset();
	return true;
}

void SIRCordEditor::clear( void ) noexcept
{
	while ( m_nCount != 0 ) {
		m_pSlots[indexOf( --m_nCount )].reset();
	}
	m_iHead = 0;
	m_nLength = 0;
	if ( m_pIndex != nullptr ) {
		memset( m_pIndex, 0, static_cast<size_t>( m_nCapacity ) * sizeof( uint32_t ) );
	}
}

bool SIRCordEditor::tryAppendOwned( SIRSharedString& chunk ) noexcept
{
	const SIRStringView chunkView = chunk.getView();
	const uint32_t nBytes = chunkView.getSize();
	if ( m_pIndex != nullptr &&
		 SIRStringOps::overlaps( chunkView, { reinterpret_cast<const char *>( m_pIndex ), m_nCapacity * static_cast<uint32_t>( sizeof( uint32_t ) ) } ) ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	if ( m_nCount == m_nCapacity ) {
		return false;
	}
	if ( nBytes > UINT32_MAX - m_nLength ) {
		return false;
	}
	const SIRStringView slots{ reinterpret_cast<const char *>( m_pSlots ), static_cast<uint32_t>( m_nCapacity * sizeof( SIRSharedString ) ) };
	const SIRStringView source{ reinterpret_cast<const char *>( &chunk ), static_cast<uint32_t>( sizeof( SIRSharedString ) ) };
	if ( SIRStringOps::overlaps( slots, source ) ) {
		return false;
	}
	const uint32_t iSlot = indexOf( m_nCount );
	m_pSlots[iSlot] = static_cast<SIRSharedString&&>( chunk );
	updateIndex( iSlot, nBytes, false );
	++m_nCount;
	m_nLength += nBytes;
	return true;
}

bool SIRCordEditor::tryGetByte( uint32_t iByte, char& nByte ) const noexcept
{
	if ( iByte >= m_nLength ) {
		return false;
	}
	if ( m_pIndex != nullptr ) {
		const uint32_t iSlot = indexedSlot( iByte );
		nByte = m_pSlots[iSlot].getView().getData()[iByte];
		return true;
	}
	for ( uint32_t iChunk = 0; iChunk < m_nCount; ++iChunk ) {
		const SIRStringView view = m_pSlots[indexOf( iChunk )].getView();
		if ( iByte < view.getSize() ) {
			nByte = view.getData()[iByte];
			return true;
		}
		iByte -= view.getSize();
	}
	return false;
}

bool SIRCordEditor::tryEnableIndex( uint32_t *pIndex, uint32_t nEntries ) noexcept
{
	if ( pIndex == nullptr || m_nCapacity == 0 || nEntries < m_nCapacity ) {
		return false;
	}
	const SIRStringView index{ reinterpret_cast<const char *>( pIndex ), m_nCapacity * static_cast<uint32_t>( sizeof( uint32_t ) ) };
	const SIRStringView slots{ reinterpret_cast<const char *>( m_pSlots ), static_cast<uint32_t>( m_nCapacity * sizeof( SIRSharedString ) ) };
	if ( SIRStringOps::overlaps( index, slots ) ||
		 SIRStringOps::overlaps( index, { reinterpret_cast<const char *>( this ), static_cast<uint32_t>( sizeof( *this ) ) } ) ) {
		return false;
	}
	for ( uint32_t iChunk = 0; iChunk < m_nCount; ++iChunk ) {
		if ( SIRStringOps::overlaps( index, m_pSlots[indexOf( iChunk )].getView() ) ) {
			return false;
		}
	}
	m_pIndex = pIndex;
	memset( m_pIndex, 0, static_cast<size_t>( m_nCapacity ) * sizeof( uint32_t ) );
	for ( uint32_t iChunk = 0; iChunk < m_nCount; ++iChunk ) {
		const uint32_t iSlot = indexOf( iChunk );
		updateIndex( iSlot, m_pSlots[iSlot].getView().getSize(), false );
	}
	return true;
}

void SIRCordEditor::updateIndex( uint32_t iSlot, uint32_t nBytes, bool bRemove ) noexcept
{
	if ( m_pIndex == nullptr ) {
		return;
	}
	for ( uint32_t i = iSlot; i < m_nCapacity; i |= i + 1 ) {
		if ( bRemove ) {
			m_pIndex[i] -= nBytes;
		} else {
			m_pIndex[i] += nBytes;
		}
	}
}

uint32_t SIRCordEditor::prefixBytes( uint32_t nSlots ) const noexcept
{
	uint32_t nSum = 0;
	while ( nSlots != 0 ) {
		nSum += m_pIndex[nSlots - 1];
		nSlots &= nSlots - 1;
	}
	return nSum;
}

uint32_t SIRCordEditor::indexedSlot( uint32_t& iByte ) const noexcept
{
	const uint32_t nPrefix = prefixBytes( m_iHead );
	const uint32_t nTail = m_nLength - nPrefix;
	iByte = iByte < nTail ? nPrefix + iByte : iByte - nTail;
	uint32_t nStep = 1;
	while ( nStep <= m_nCapacity / 2 ) {
		nStep <<= 1;
	}
	uint32_t iSlot = 0;
	for ( ; nStep != 0; nStep >>= 1 ) {
		if ( nStep <= m_nCapacity - iSlot ) {
			const uint32_t iNext = iSlot + nStep;
			const uint32_t nBytes = m_pIndex[iNext - 1];
			if ( nBytes <= iByte ) {
				iByte -= nBytes;
				iSlot = iNext;
			}
		}
	}
	SIR_ASSERT( iSlot < m_nCapacity );
	return iSlot;
}

SIRCordString::SIRCordString( void ) noexcept
	: SIRString( max_size(), getDefaultAllocator(), SIRStringEncoding::Raw, 64, true, 4096 )
{
}

SIRCordString::SIRCordString( SIRStringPool& rPool, uint32_t nChunks ) noexcept
	: SIRString( max_size(), getDefaultAllocator(), SIRStringEncoding::Raw, 64, true, nChunks )
{
	SIR_CHECK( nChunks != 0 && tryBindPool( rPool ) );
}

uint32_t SIRCordString::getChunkCount( void ) const noexcept
{
	return SIRSegmentedText::count( getEncodedExternal(), size() );
}

bool SIRCordString::tryGetChunk( uint32_t iChunk, SIRStringView& rView ) const noexcept
{
	return SIRSegmentedText::tryChunk( *this, iChunk, rView );
}

bool SIRCordString::tryAppendOwned( SIRSharedString& rChunk ) noexcept
{
	if ( !tryAppend( rChunk ) ) {
		return false;
	}
	rChunk.clear();
	return true;
}

bool SIRCordString::tryPrepend( const SIRSharedString& rChunk ) noexcept
{
	return tryInsert( 0, rChunk );
}

bool SIRCordString::tryPopFront( void ) noexcept
{
	SIRStringView view;
	return tryGetChunk( 0, view ) && tryErase( 0, view.size() );
}

bool SIRCordString::tryPopBack( void ) noexcept
{
	const uint32_t nChunks = getChunkCount();
	SIRStringView view;
	return nChunks && tryGetChunk( nChunks - 1, view ) && tryErase( size() - view.size(), view.size() );
}

#include <Core/Strings/Editing/SIRStringEditPublication.h>

bool SIRCordEditor::tryPublish( SIRStringPool& rPool, SIRString& rOutput ) const noexcept
{
	return SIRPublishScopedText( *this, rPool, rOutput );
}
