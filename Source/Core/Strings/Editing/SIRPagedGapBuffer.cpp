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

#include <Core/Strings/Editing/SIRPagedGapBuffer.h>
#include <Core/Algorithms/SIRStringOps.h>

SIRPagedGapBuffer::SIRPagedGapBuffer( const SIRPagedGapStorage& storage ) noexcept
	: m_Storage( storage )
{
	if ( storage.pBytes == nullptr || storage.pPages == nullptr || storage.nPageBytes == 0 ) {
		m_Storage.nPages = 0;
	}
	if ( static_cast<uint64_t>( storage.nPages ) * storage.nPageBytes > UINT32_MAX || storage.nPages > SIZE_MAX / sizeof( SIRPagedGapPage ) ) {
		m_Storage.nPages = 0;
	}
	clear();
}

uint32_t SIRPagedGapBuffer::getByteLength( void ) const noexcept
{
	return m_nLength;
}

uint32_t SIRPagedGapBuffer::getFreePages( void ) const noexcept
{
	return m_nFree;
}

char *SIRPagedGapBuffer::data( uint32_t iPage ) const noexcept
{
	return m_Storage.pBytes + static_cast<size_t>( iPage ) * m_Storage.nPageBytes;
}

uint32_t SIRPagedGapBuffer::length( uint32_t iPage ) const noexcept
{
	const SIRPagedGapPage& page = m_Storage.pPages[iPage];
	return m_Storage.nPageBytes - ( page.iGapEnd - page.iGapBegin );
}

void SIRPagedGapBuffer::clear( void ) noexcept
{
	m_iHead = INVALID;
	m_iFree = INVALID;
	m_nVirgin = 0;
	m_nFree = m_Storage.nPages;
	m_nLength = 0;
	m_nIndexed = 0;
}

uint32_t SIRPagedGapBuffer::locate( uint32_t& iPosition, uint32_t& iPrevious, uint32_t *pRank ) const noexcept
{
	iPrevious = INVALID;
	if ( m_nIndexed != 0 ) {
		const uint32_t iRank = rankAt( iPosition );
		if ( pRank != nullptr ) {
			*pRank = iRank;
		}
		iPrevious = iRank == 0 ? INVALID : m_Storage.pOrder[iRank - 1];
		return m_Storage.pOrder[iRank];
	}
	uint32_t iPage = m_iHead;
	while ( iPage != INVALID ) {
		const uint32_t nBytes = length( iPage );
		if ( iPosition <= nBytes ) {
			break;
		}
		iPosition -= nBytes;
		iPrevious = iPage;
		iPage = m_Storage.pPages[iPage].iNext;
	}
	return iPage;
}

uint32_t SIRPagedGapBuffer::allocateAfter( uint32_t iPrevious ) noexcept
{
	const uint32_t iPage = m_iFree == INVALID ? m_nVirgin++ : m_iFree;
	SIRPagedGapPage& page = m_Storage.pPages[iPage];
	if ( m_iFree != INVALID ) {
		m_iFree = page.iNext;
	}
	--m_nFree;
	page.iGapBegin = 0;
	page.iGapEnd = m_Storage.nPageBytes;
	if ( iPrevious == INVALID ) {
		page.iNext = m_iHead;
		m_iHead = iPage;
	} else {
		page.iNext = m_Storage.pPages[iPrevious].iNext;
		m_Storage.pPages[iPrevious].iNext = iPage;
	}
	return iPage;
}

void SIRPagedGapBuffer::release( uint32_t iPage, uint32_t iPrevious ) noexcept
{
	SIRPagedGapPage& page = m_Storage.pPages[iPage];
	if ( iPrevious == INVALID ) {
		m_iHead = page.iNext;
	} else {
		m_Storage.pPages[iPrevious].iNext = page.iNext;
	}
	page.iNext = m_iFree;
	m_iFree = iPage;
	++m_nFree;
}

void SIRPagedGapBuffer::moveGap( uint32_t iPage, uint32_t iPosition ) noexcept
{
	SIRPagedGapPage& page = m_Storage.pPages[iPage];
	SIRStringOps::moveGap( data( iPage ), page.iGapBegin, page.iGapEnd, iPosition );
}

bool SIRPagedGapBuffer::overlapsStorage( SIRStringView view ) const noexcept
{
	const uint32_t nPages = m_Storage.nPages;
	if ( SIRStringOps::overlaps( view, { m_Storage.pBytes, nPages * m_Storage.nPageBytes } ) ) {
		return true;
	}
	if ( SIRByteOps::rangesOverlap( view.data(), view.size(), m_Storage.pPages, static_cast<size_t>( nPages ) * sizeof( SIRPagedGapPage ) ) ) {
		return true;
	}
	const size_t nIndexBytes = static_cast<size_t>( nPages ) * sizeof( uint32_t );
	return ( m_Storage.pOrder != nullptr && SIRByteOps::rangesOverlap( view.data(), view.size(), m_Storage.pOrder, nIndexBytes ) ) ||
		   ( m_Storage.pWeights != nullptr && SIRByteOps::rangesOverlap( view.data(), view.size(), m_Storage.pWeights, nIndexBytes ) );
}

bool SIRPagedGapBuffer::tryInsert( uint32_t iPosition, SIRStringView input ) noexcept
{
	if ( iPosition > m_nLength || !SIRStringOps::isValid( input ) ) {
		return false;
	}
	if ( input.getSize() == 0 ) {
		return true;
	}
	if ( m_Storage.nPages == 0 ) {
		return false;
	}
	if ( overlapsStorage( input ) ) {
		return false;
	}
	uint32_t iPrevious = INVALID;
	uint32_t iRank = 0;
	uint32_t iPage = locate( iPosition, iPrevious, &iRank );
	const uint32_t nPageBytes = m_Storage.nPageBytes;
	const uint32_t nExisting = iPage == INVALID ? 0 : length( iPage );
	const uint64_t nCombined = static_cast<uint64_t>( nExisting ) + input.getSize();
	const uint64_t nRequired = ( nCombined + nPageBytes - 1 ) / nPageBytes;
	const uint64_t nExtra = nRequired - ( iPage == INVALID ? 0 : 1 );
	if ( nExtra > m_nFree ) {
		return false;
	}
	if ( iPage == INVALID ) {
		iPage = allocateAfter( iPrevious );
	}
	moveGap( iPage, iPosition );
	// Fast path leaves the gap at the active cursor.
	SIRPagedGapPage& first = m_Storage.pPages[iPage];
	if ( input.getSize() <= first.iGapEnd - first.iGapBegin ) {
		memcpy( data( iPage ) + first.iGapBegin, input.getData(), input.getSize() );
		first.iGapBegin += input.getSize();
	} else {
		// Split into fresh pages. Preserve the old suffix in the last page first.
		// No existing page other than the edited page moves.
		const uint32_t nSuffix = nPageBytes - first.iGapEnd;
		uint32_t iLast = iPage;
		for ( uint64_t i = 0; i < nExtra; ++i ) {
			iLast = allocateAfter( iLast );
		}
		SIRPagedGapPage& last = m_Storage.pPages[iLast];
		last.iGapEnd = nPageBytes - nSuffix;
		memcpy( data( iLast ) + last.iGapEnd, data( iPage ) + first.iGapEnd, nSuffix );
		first.iGapEnd = nPageBytes;
		uint32_t iInput = 0;
		while ( iInput < input.getSize() ) {
			SIRPagedGapPage& page = m_Storage.pPages[iPage];
			const uint32_t nGap = page.iGapEnd - page.iGapBegin;
			const uint32_t nWrite = nGap < input.getSize() - iInput ? nGap : input.getSize() - iInput;
			memcpy( data( iPage ) + page.iGapBegin, input.getData() + iInput, nWrite );
			page.iGapBegin += nWrite;
			iInput += nWrite;
			iPage = page.iNext;
		}
	}
	m_nLength += input.getSize();
	if ( nExtra != 0 || m_nIndexed == 0 ) {
		rebuildIndex();
	} else {
		updateIndex( iRank, input.getSize(), 0 );
	}
	return true;
}

bool SIRPagedGapBuffer::tryErase( uint32_t iPosition, uint32_t nBytes ) noexcept
{
	if ( iPosition > m_nLength || nBytes > m_nLength - iPosition ) {
		return false;
	}
	if ( nBytes == 0 ) {
		return true;
	}
	uint32_t iPrevious = INVALID;
	uint32_t iRank = 0;
	uint32_t iPage = locate( iPosition, iPrevious, &iRank );
	bool bTopologyChanged = false;
	m_nLength -= nBytes;
	while ( nBytes != 0 ) {
		SIRPagedGapPage& page = m_Storage.pPages[iPage];
		const uint32_t nAvailable = length( iPage ) - iPosition;
		const uint32_t nErase = nBytes < nAvailable ? nBytes : nAvailable;
		moveGap( iPage, iPosition );
		page.iGapEnd += nErase;
		nBytes -= nErase;
		const uint32_t iNext = page.iNext;
		if ( length( iPage ) == 0 ) {
			release( iPage, iPrevious );
			bTopologyChanged = true;
		} else {
			iPrevious = iPage;
		}
		if ( m_nIndexed != 0 && !bTopologyChanged ) {
			updateIndex( iRank, 0, nErase );
		}
		++iRank;
		iPage = iNext;
		iPosition = 0;
	}
	if ( bTopologyChanged ) {
		rebuildIndex();
	}
	return true;
}

bool SIRPagedGapBuffer::tryGetByte( uint32_t iPosition, char& nByte ) const noexcept
{
	if ( iPosition >= m_nLength ) {
		return false;
	}
	uint32_t iPrevious = INVALID;
	uint32_t iPage = locate( iPosition, iPrevious );
	if ( iPosition == length( iPage ) ) {
		iPage = m_Storage.pPages[iPage].iNext;
		iPosition = 0;
	}
	const SIRPagedGapPage& page = m_Storage.pPages[iPage];
	nByte = data( iPage )[iPosition < page.iGapBegin ? iPosition : iPosition + page.iGapEnd - page.iGapBegin];
	return true;
}

bool SIRPagedGapBuffer::tryCopyTo( char *pOutput, uint32_t nCapacity ) const noexcept
{
	if ( pOutput == nullptr || nCapacity <= m_nLength ) {
		return false;
	}
	if ( overlapsStorage( { pOutput, m_nLength + 1 } ) ) {
		return false;
	}
	uint32_t iOutput = 0;
	for ( uint32_t iPage = m_iHead; iPage != INVALID; iPage = m_Storage.pPages[iPage].iNext ) {
		const SIRPagedGapPage& page = m_Storage.pPages[iPage];
		iOutput += SIRStringOps::copyGapFragments( pOutput + iOutput, data( iPage ), page.iGapBegin, page.iGapEnd, m_Storage.nPageBytes );
	}
	pOutput[iOutput] = '\0';
	return true;
}

void SIRPagedGapBuffer::rebuildIndex( void ) noexcept
{
	m_nIndexed = 0;
	if ( m_Storage.pOrder == nullptr || m_Storage.pWeights == nullptr ) {
		return;
	}
	for ( uint32_t iPage = m_iHead; iPage != INVALID; iPage = m_Storage.pPages[iPage].iNext ) {
		m_Storage.pOrder[m_nIndexed] = iPage;
		m_Storage.pWeights[m_nIndexed++] = length( iPage );
	}
	for ( uint64_t i = 1; i <= m_nIndexed; ++i ) {
		const uint64_t iParent = i + ( i & ( 0ULL - i ) );
		if ( iParent <= m_nIndexed ) {
			m_Storage.pWeights[iParent - 1] += m_Storage.pWeights[i - 1];
		}
	}
}

void SIRPagedGapBuffer::updateIndex( uint32_t iRank, uint32_t nAdded, uint32_t nRemoved ) noexcept
{
	for ( uint64_t i = static_cast<uint64_t>( iRank ) + 1; i <= m_nIndexed; i += i & ( 0ULL - i ) ) {
		m_Storage.pWeights[i - 1] -= nRemoved;
		m_Storage.pWeights[i - 1] += nAdded;
	}
}

uint32_t SIRPagedGapBuffer::rankAt( uint32_t& iPosition ) const noexcept
{
	// Lower bound on cumulative ends; an exact boundary belongs to the preceding page.
	uint32_t nStep = 1;
	while ( nStep <= m_nIndexed / 2 ) {
		nStep <<= 1;
	}
	uint32_t iRank = 0;
	for ( ; nStep != 0; nStep >>= 1 ) {
		if ( nStep <= m_nIndexed - iRank ) {
			const uint32_t iCandidate = iRank + nStep;
			const uint32_t nBytes = m_Storage.pWeights[iCandidate - 1];
			if ( nBytes < iPosition ) {
				iRank = iCandidate;
				iPosition -= nBytes;
			}
		}
	}
	return iRank;
}

#include <Core/Strings/Editing/SIRStringEditPublication.h>

bool SIRPagedGapBuffer::tryPublish( SIRStringPool& rPool, SIRString& rOutput ) const noexcept
{
	return SIRPublishScopedText( *this, rPool, rOutput );
}
