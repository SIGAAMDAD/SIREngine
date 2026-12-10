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

#include <Core/Strings/Editing/SIRGapBuffer.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/Platform/Shared/Memory/SIRVirtualMemory.h>

SIRGapBuffer::SIRGapBuffer() noexcept
	: SIRGapBuffer( nullptr, 0 )
{
}

SIRGapBuffer::SIRGapBuffer( char *pStorage, uint32_t nCapacity ) noexcept
	: m_pStorage( pStorage ),
	  m_nCapacity( pStorage == nullptr ? 0 : nCapacity ),
	  m_iGapEnd( m_nCapacity )
{
}

uint32_t SIRGapBuffer::getGapSize( void ) const noexcept
{
	return m_iGapEnd - m_iGapBegin;
}

uint32_t SIRGapBuffer::getByteLength( void ) const noexcept
{
	return m_nCapacity - getGapSize();
}

bool SIRGapBuffer::tryGetByte( uint32_t iByte, char& nByte ) const noexcept
{
	if ( iByte >= getByteLength() ) {
		return false;
	}
	nByte = m_pStorage[iByte < m_iGapBegin ? iByte : iByte + getGapSize()];
	return true;
}

void SIRGapBuffer::moveGap( uint32_t iPosition ) noexcept
{
	SIRStringOps::moveGap( m_pStorage, m_iGapBegin, m_iGapEnd, iPosition );
}

bool SIRGapBuffer::tryInsert( uint32_t iPosition, SIRStringView view ) noexcept
{
	if ( iPosition > getByteLength() || !SIRStringOps::isValid( view ) ) {
		return false;
	}
	if ( view.getSize() > getGapSize() ) {
		return false;
	}
	if ( view.getSize() == 0 ) {
		return true;
	}
	if ( SIRStringOps::overlaps( view, { m_pStorage, m_nCapacity } ) ) {
		return false;
	}
	moveGap( iPosition );
	memcpy( m_pStorage + m_iGapBegin, view.getData(), view.getSize() );
	m_iGapBegin += view.getSize();
	return true;
}

bool SIRGapBuffer::tryErase( uint32_t iPosition, uint32_t nBytes ) noexcept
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
	const uint32_t iEnd = iPosition + nBytes;
	if ( iPosition <= m_iGapBegin && iEnd >= m_iGapBegin ) {
		m_iGapEnd += iEnd - m_iGapBegin;
		m_iGapBegin = iPosition;
	} else if ( iEnd < m_iGapBegin ) {
		moveGap( iEnd );
		m_iGapBegin -= nBytes;
	} else {
		moveGap( iPosition );
		m_iGapEnd += nBytes;
	}
	return true;
}

bool SIRGapBuffer::tryCopyTo( char *pszOutput, uint32_t nCapacity ) const noexcept
{
	const uint32_t nLength = getByteLength();
	const bool eResult = SIRStringOps::validateCopyOutput( pszOutput, nCapacity, nLength, { m_pStorage, m_nCapacity } );
	if ( !eResult ) {
		return eResult;
	}
	pszOutput[SIRStringOps::copyGapFragments( pszOutput, m_pStorage, m_iGapBegin, m_iGapEnd, m_nCapacity )] = '\0';
	return true;
}

void SIRGapBuffer::clear( void ) noexcept
{
	m_iGapBegin = 0;
	m_iGapEnd = m_nCapacity;
}

SIRStringView SIRGapBuffer::getPrefix( void ) const noexcept
{
	return { m_pStorage, m_iGapBegin };
}

SIRStringView SIRGapBuffer::getSuffix( void ) const noexcept
{
	return { m_pStorage == nullptr ? nullptr : m_pStorage + m_iGapEnd, m_nCapacity - m_iGapEnd };
}

SIRGapBuffer::~SIRGapBuffer() noexcept
{
	if ( m_nMappedBytes != 0 ) {
		const bool bReleased = SIRVirtualMemory::release( m_pStorage, m_nMappedBytes );
		SIR_ASSERT( bReleased );
		static_cast<void>( bReleased );
	}
}

bool SIRGapBuffer::tryInitializeVirtual( uint32_t nCapacity ) noexcept
{
	if ( m_pStorage != nullptr ) {
		return false;
	}
	const size_t nPage = SIRVirtualMemory::getPageSize();
	if ( nCapacity == 0 || nPage == 0 || nCapacity > SIZE_MAX - ( nPage - 1 ) ) {
		return false;
	}
	const size_t nMapped = ( ( static_cast<size_t>( nCapacity ) + nPage - 1 ) / nPage ) * nPage;
	char *pMemory = static_cast<char *>( SIRVirtualMemory::allocatePages( nMapped ) );
	if ( pMemory == nullptr ) {
		return false;
	}
	m_pStorage = pMemory;
	m_nMappedBytes = nMapped;
	m_nCapacity = nCapacity;
	clear();
	return true;
}
