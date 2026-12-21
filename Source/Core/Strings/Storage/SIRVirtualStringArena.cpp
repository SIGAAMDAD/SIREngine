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

#include <Core/Strings/Storage/SIRVirtualStringArena.h>
#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRStringOps.h>

#include <Core/Memory/SIRMemorySegment.h>

SIRVirtualStringArena::~SIRVirtualStringArena() noexcept
{
	if ( tryRelease() != true ) {
		SIR_CHECK( false );
	}
}

uint32_t SIRVirtualStringArena::getUsedBytes( void ) const noexcept
{
	return m_nUsed;
}

size_t SIRVirtualStringArena::getCommittedBytes( void ) const noexcept
{
	return m_nCommitted;
}

size_t SIRVirtualStringArena::getReservedBytes( void ) const noexcept
{
	return m_nReserved;
}

bool SIRVirtualStringArena::tryInitialize( uint32_t nCapacity ) noexcept
{
	return try_initialize( getDefaultAllocator(), nCapacity );
}

bool SIRVirtualStringArena::try_initialize( const SIRContainerAllocator *pAllocator, uint32_t nCapacity ) noexcept
{
	if ( m_nCapacity != 0 || nCapacity == 0 ) {
		return false;
	}
	void *pMemory = nullptr;
	if ( !SIRRawStorage::tryAllocate( pAllocator, nCapacity, alignof( char ), &pMemory ) ) {
		return false;
	}

	m_pAllocator = pAllocator;
	m_pBytes = static_cast<char *>( pMemory );
	m_nCapacity = nCapacity;
	m_nReserved = nCapacity;
	m_nCommitted = nCapacity;
	return true;
}

bool SIRVirtualStringArena::try_initialize( SIRMemorySegment *pSegment, uint32_t nCapacity ) noexcept
{
	if ( m_nCapacity != 0 || pSegment == nullptr || nCapacity == 0 ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim || pSegment->getCommittedBytes() != 0 ) {
		return false;
	}
	const uint64_t nPage = pSegment->getPageSize();
	uint64_t nReserve = 0;
	if ( nPage == 0 || !SIRArithmeticOps::roundUpMultiple( uint64_t( nCapacity ), nPage, &nReserve ) ) {
		return false;
	}
	if ( nReserve > SIZE_MAX || nReserve > pSegment->getReservedBytes() ) {
		return false;
	}

	m_pSegment = pSegment;
	m_pBytes = static_cast<char *>( pSegment->getBase() );
	m_nReserved = static_cast<size_t>( nReserve );
	m_nCapacity = nCapacity;
	m_nPage = static_cast<size_t>( nPage );
	claim.retain();
	return true;
}

bool SIRVirtualStringArena::ensureBacking( uint32_t nEnd ) noexcept
{
	if ( nEnd <= m_nCommitted ) {
		return true;
	}
	if ( m_pSegment != nullptr ) {
		const size_t nRequired = ( static_cast<size_t>( nEnd ) - 1 ) / m_nPage * m_nPage + m_nPage;
		if ( !m_pSegment->commit( m_nCommitted, nRequired - m_nCommitted ) ) {
			return false;
		}
		m_nCommitted = nRequired;
		return true;
	}

	void *pMemory = nullptr;
	if ( !SIRRawStorage::tryAllocate( m_pAllocator, m_nCapacity, alignof( char ), &pMemory ) ) {
		return false;
	}
	m_pBytes = static_cast<char *>( pMemory );
	m_nCommitted = m_nCapacity;
	return true;
}

bool SIRVirtualStringArena::trySave( SIRStringView input, SIRStringView& output ) noexcept
{
	if ( m_nCapacity == 0 || !SIRStringOps::isValid( input ) ) {
		return false;
	}
	if ( input.getSize() >= m_nCapacity - m_nUsed ) {
		return false;
	}
	const uint32_t nEnd = m_nUsed + input.getSize() + 1;
	if ( !ensureBacking( nEnd ) ) {
		return false;
	}
	char *pDestination = m_pBytes + m_nUsed;
	if ( input.getSize() != 0 ) {
		SIRMemoryOps::moveBytes( pDestination, input.getData(), input.getSize() );
	}
	pDestination[input.getSize()] = '\0';
	output = { pDestination, input.getSize() };
	m_nUsed = nEnd;
	return true;
}

bool SIRVirtualStringArena::tryReset( bool bDecommit ) noexcept
{
	if ( bDecommit && m_nCommitted != 0 ) {
		if ( m_pSegment != nullptr ) {
			if ( !m_pSegment->decommit( 0, m_nCommitted ) ) {
				return false;
			}
		} else {
			SIRRawStorage::deallocate( m_pAllocator, m_pBytes, m_nCapacity, alignof( char ) );
			m_pBytes = nullptr;
		}
		m_nCommitted = 0;
	}
	m_nUsed = 0;
	return true;
}

bool SIRVirtualStringArena::tryRelease( void ) noexcept
{
	if ( !tryReset( true ) ) {
		return false;
	}
	if ( m_pSegment != nullptr && !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}

	m_pSegment = nullptr;
	m_pAllocator = nullptr;
	m_pBytes = nullptr;
	m_nUsed = 0;
	m_nCapacity = 0;
	m_nReserved = 0;
	m_nCommitted = 0;
	m_nPage = 0;
	return true;
}
