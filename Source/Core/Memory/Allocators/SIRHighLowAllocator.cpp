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

#include <Core/Memory/Allocators/SIRHighLowAllocator.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>

#include <cstdint>
#include <limits>

SIRHighLowAllocator::SIRHighLowAllocator( void )
	: m_pSegment( nullptr ),
	  m_nLowUsed( 0 ),
	  m_nHighUsed( 0 ),
	  m_nLowCommittedEnd( 0 ),
	  m_nHighCommittedBegin( 0 )
{
}

bool SIRHighLowAllocator::init( SIRMemorySegment *pSegment )
{
	if ( pSegment == nullptr || m_pSegment != nullptr ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}
	if ( pSegment->getBase() == nullptr || pSegment->getPageSize() == 0 || pSegment->getReservedBytes() == 0 ) {
		return false;
	}
	const uintptr_t nBase = reinterpret_cast<uintptr_t>( pSegment->getBase() );
	const uint64_t nCapacity = pSegment->getReservedBytes();
	if ( nCapacity > UINTPTR_MAX - nBase || pSegment->getPageSize() > UINTPTR_MAX ) {
		return false;
	}
	m_pSegment = pSegment;
	m_nBase = nBase;
	m_nCapacity = static_cast<uintptr_t>( nCapacity );
	m_nPageBytes = static_cast<uintptr_t>( pSegment->getPageSize() );
	m_nHighCommittedBegin = m_nCapacity;
	claim.retain();
	return true;
}

void *SIRHighLowAllocator::allocLow( uint64_t nBytes, uint64_t nAlignment )
{
	if ( m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}

	if ( nAlignment > UINTPTR_MAX ) {
		return nullptr;
	}
	const uintptr_t nAddress = m_nBase + static_cast<uintptr_t>( m_nLowUsed );
	const uintptr_t nPadding = ( uintptr_t( 0 ) - nAddress ) & static_cast<uintptr_t>( nAlignment - 1 );
	const uintptr_t nAvailable = m_nCapacity - m_nHighUsed - m_nLowUsed;
	if ( nPadding > nAvailable || nBytes > nAvailable - nPadding ) {
		return nullptr;
	}
	const uintptr_t nStart = nAddress + nPadding;
	const uintptr_t nEnd = m_nLowUsed + nPadding + static_cast<uintptr_t>( nBytes );
	if ( nEnd <= m_nLowCommittedEnd ) {
		m_nLowUsed = nEnd;
		return reinterpret_cast<void *>( nStart );
	}
	const uint64_t nPageSize = m_nPageBytes;
	uint64_t nCommitEnd = 0;
	if ( !SIRArithmeticOps::alignAddress( nEnd, nPageSize, &nCommitEnd ) ) {
		return nullptr;
	}

	// Previously committed low-prefix and high-suffix pages are reusable.
	const uint64_t nColdBegin = m_nLowCommittedEnd;
	const uint64_t nColdEnd = nCommitEnd < m_nHighCommittedBegin ? nCommitEnd : m_nHighCommittedBegin;
	if ( nColdEnd > nColdBegin && !m_pSegment->commit( nColdBegin, nColdEnd - nColdBegin ) ) {
		return nullptr;
	}

	if ( nCommitEnd > m_nLowCommittedEnd ) {
		m_nLowCommittedEnd = nCommitEnd;
	}
	m_nLowUsed = nEnd;
	return ( ( void * )static_cast<uintptr_t>( nStart ) );
}

void *SIRHighLowAllocator::allocHigh( uint64_t nBytes, uint64_t nAlignment )
{
	if ( m_pSegment == nullptr || nBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return nullptr;
	}

	const uintptr_t nBase = m_nBase;
	const uintptr_t nCapacity = m_nCapacity;
	const uintptr_t nHighEnd = nCapacity - m_nHighUsed;
	if ( nBytes > nHighEnd || nAlignment > UINTPTR_MAX ) {
		return nullptr;
	}

	const uintptr_t nStartAddress = ( nBase + nHighEnd - static_cast<uintptr_t>( nBytes ) ) & ~static_cast<uintptr_t>( nAlignment - 1 );
	if ( nStartAddress < nBase ) {
		return nullptr;
	}
	const uintptr_t nStart = nStartAddress - nBase;
	if ( nStart < m_nLowUsed ) {
		return nullptr;
	}

	if ( nStart >= m_nHighCommittedBegin ) {
		m_nHighUsed = nCapacity - nStart;
		return reinterpret_cast<void *>( nStartAddress );
	}
	const uint64_t nPageSize = m_nPageBytes;
	const uint64_t nCommitBegin = SIR_ALIGN_DOWN( nStart, nPageSize );
	const uint64_t nColdBegin = nCommitBegin > m_nLowCommittedEnd ? nCommitBegin : m_nLowCommittedEnd;
	const uint64_t nColdEnd = m_nHighCommittedBegin;
	if ( nColdEnd > nColdBegin && !m_pSegment->commit( nColdBegin, nColdEnd - nColdBegin ) ) {
		return nullptr;
	}

	if ( nCommitBegin < m_nHighCommittedBegin ) {
		m_nHighCommittedBegin = nCommitBegin;
	}
	m_nHighUsed = nCapacity - nStart;
	return ( ( void * )static_cast<uintptr_t>( nStartAddress ) );
}

uint64_t SIRHighLowAllocator::getLowMark( void ) const
{
	return m_nLowUsed;
}

uint64_t SIRHighLowAllocator::getHighMark( void ) const
{
	return m_nHighUsed;
}

bool SIRHighLowAllocator::rewindLow( uint64_t nMark )
{
	if ( m_pSegment == nullptr || nMark > m_nLowUsed ) {
		return false;
	}
	m_nLowUsed = nMark;
	return true;
}

bool SIRHighLowAllocator::rewindHigh( uint64_t nMark )
{
	if ( m_pSegment == nullptr || nMark > m_nHighUsed ) {
		return false;
	}
	m_nHighUsed = nMark;
	return true;
}

bool SIRHighLowAllocator::reset( void )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}
	m_nLowUsed = 0;
	m_nHighUsed = 0;
	return true;
}

bool SIRHighLowAllocator::trimUnusedPages( void )
{
	if ( m_pSegment == nullptr ) {
		return false;
	}

	const uint64_t nPageSize = m_nPageBytes;
	const uint64_t nCapacity = m_nCapacity;
	uint64_t nLowerEnd = 0;
	if ( !SIRArithmeticOps::alignAddress( m_nLowUsed, nPageSize, &nLowerEnd ) ) {
		return false;
	}
	const uint64_t nUpperBegin = SIR_ALIGN_DOWN( nCapacity - m_nHighUsed, nPageSize );
	if ( nUpperBegin > nLowerEnd && !m_pSegment->decommit( nLowerEnd, nUpperBegin - nLowerEnd ) ) {
		return false;
	}

	// Everything outside the live low and high ranges was just reclaimed.
	m_nLowCommittedEnd = nLowerEnd;
	m_nHighCommittedBegin = nUpperBegin;
	return true;
}

bool SIRHighLowAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nLowUsed != 0 || m_nHighUsed != 0 || !trimUnusedPages() ) {
		return false;
	}

	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_nLowCommittedEnd = 0;
	m_nHighCommittedBegin = 0;
	return true;
}

uint64_t SIRHighLowAllocator::getLowUsedBytes( void ) const
{
	return m_nLowUsed;
}

uint64_t SIRHighLowAllocator::getHighUsedBytes( void ) const
{
	return m_nHighUsed;
}

uint64_t SIRHighLowAllocator::getAvailableBytes( void ) const
{
	if ( m_pSegment == nullptr ) {
		return 0;
	}
	return m_nCapacity - m_nLowUsed - m_nHighUsed;
}
