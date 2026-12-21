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

#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/Allocators/SIRLinearAllocator.h>
#include <Core/Memory/SIRMemoryLayoutPlanner.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>

#include <cstdint>
#include <limits>

SIRLinearAllocator::SIRLinearAllocator( void )
	: m_pSegment( nullptr ),
	  m_nUsedBytes( 0 ),
	  m_nLifetimeGeneration( 1 ),
	  m_nCommittedPrefixBytes( 0 ),
	  m_nCapacity( 0 ),
	  m_nCommitIncrementBytes( 0 )
{
}

bool SIRLinearAllocator::init( SIRMemorySegment *pSegment, uint64_t nCommitIncrementBytes, uint64_t nUsableBytes )
{
	if ( pSegment == nullptr || m_pSegment != nullptr ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}

	const uint64_t nPageSize = pSegment->getPageSize();
	const uint64_t nCapacity = nUsableBytes != 0 ? nUsableBytes : pSegment->getReservedBytes();
	if ( nPageSize == 0 || nCapacity == 0 || nCapacity > pSegment->getReservedBytes() || nCapacity % nPageSize != 0 ) {
		return false;
	}

	uint64_t nIncrement = 0;
	if ( !SIRArithmeticOps::alignAddress( nCommitIncrementBytes != 0 ? nCommitIncrementBytes : nPageSize, nPageSize, &nIncrement ) ) {
		return false;
	}

	const uintptr_t nBase = reinterpret_cast<uintptr_t>( pSegment->getBase() );
	if ( nCapacity > UINTPTR_MAX - nBase ) {
		return false;
	}
	m_nBase = nBase;
	m_pSegment = pSegment;
	m_nCapacity = nCapacity;
	m_nCommitIncrementBytes = nIncrement;
	claim.retain();
	return true;
}

bool SIRLinearAllocator::precommit( uint64_t nBytes )
{
	if ( m_pSegment == nullptr || nBytes > m_nCapacity ) {
		return false;
	}
	if ( nBytes <= m_nCommittedPrefixBytes ) {
		return true;
	}

	uint64_t nTarget = 0;
	if ( !SIRArithmeticOps::roundUpMultiple( nBytes, m_nCommitIncrementBytes, &nTarget ) ) {
		return false;
	}
	if ( nTarget > m_nCapacity ) {
		if ( !SIRArithmeticOps::alignAddress( nBytes, m_pSegment->getPageSize(), &nTarget ) ) {
			return false;
		}
		if ( nTarget > m_nCapacity ) {
			return false;
		}
	}

	if ( !m_pSegment->commit( m_nCommittedPrefixBytes, nTarget - m_nCommittedPrefixBytes ) ) {
		return false;
	}
	m_nCommittedPrefixBytes = nTarget;
	return true;
}

bool SIRLinearAllocator::finishRange( SIRLinearRange& rRange ) noexcept
{
	if ( rRange.m_pOwner != this || rRange.m_nGeneration != m_nLifetimeGeneration || m_nLiveRanges == 0 ) {
		return false;
	}
	rRange.m_nCursor = 0;
	rRange.m_nEnd = 0;
	rRange.m_nStart = 0;
	rRange.m_pOwner = nullptr;
	rRange.m_nGeneration = 0;
	--m_nLiveRanges;
	return true;
}

uint64_t SIRLinearAllocator::getMark( void ) const
{
	return m_nUsedBytes;
}

bool SIRLinearAllocator::rewind( uint64_t nMark )
{
	if ( m_pSegment == nullptr || m_nLiveRanges != 0 || nMark > m_nUsedBytes ) {
		return false;
	}
	if ( nMark != m_nUsedBytes ) {
		if ( m_nLifetimeGeneration == UINT64_MAX ) {
			return false;
		}
		++m_nLifetimeGeneration;
	}

	m_nUsedBytes = nMark;
	return true;
}

bool SIRLinearAllocator::reset( bool bDecommit )
{
	if ( m_pSegment == nullptr || m_nLiveRanges != 0 || ( m_nUsedBytes != 0 && m_nLifetimeGeneration == UINT64_MAX ) ) {
		return false;
	}

	if ( bDecommit && m_nCommittedPrefixBytes != 0 ) {
		// Do not invalidate the logical allocations if the OS refuses
		// to release the backing pages.
		if ( !m_pSegment->decommit( 0, m_nCommittedPrefixBytes ) ) {
			return false;
		}
		m_nCommittedPrefixBytes = 0;
	}

	if ( m_nUsedBytes != 0 ) {
		++m_nLifetimeGeneration;
	}
	m_nUsedBytes = 0;
	return true;
}

bool SIRLinearAllocator::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nUsedBytes != 0 || m_nLifetimeGeneration == UINT64_MAX || !trimTo( 0 ) ) {
		return false;
	}

	++m_nLifetimeGeneration;
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_nUsedBytes = 0;
	m_nCommittedPrefixBytes = 0;
	m_nCapacity = 0;
	m_nCommitIncrementBytes = 0;
	return true;
}

bool SIRLinearAllocator::trimTo( uint64_t nKeepBytes )
{
	if ( m_pSegment == nullptr || m_nLiveRanges != 0 || nKeepBytes < m_nUsedBytes || nKeepBytes > m_nCapacity ) {
		return false;
	}

	uint64_t nKeepAligned = 0;
	if ( !SIRArithmeticOps::alignAddress( nKeepBytes, m_pSegment->getPageSize(), &nKeepAligned ) ) {
		return false;
	}

	if ( nKeepAligned >= m_nCommittedPrefixBytes ) {
		return true;
	}

	const uint64_t nTrimBytes = m_nCommittedPrefixBytes - nKeepAligned;
	if ( !m_pSegment->decommit( nKeepAligned, nTrimBytes ) ) {
		return false;
	}

	m_nCommittedPrefixBytes = nKeepAligned;
	return true;
}

uint64_t SIRLinearAllocator::getLifetimeGeneration( void ) const
{
	return m_nLifetimeGeneration;
}

uint64_t SIRLinearAllocator::getCommittedPrefixBytes( void ) const
{
	return m_nCommittedPrefixBytes;
}

uint64_t SIRLinearAllocator::getCapacity( void ) const
{
	return m_nCapacity;
}

SIRMemorySegment *SIRLinearAllocator::getSegment( void ) const
{
	return m_pSegment;
}

void *SIRLinearAllocator::allocPlannedCommitted( const SIRLifetimeLayout& layout ) noexcept
{
	if ( layout.nBytes > SIZE_MAX || layout.nAlignment > SIZE_MAX ) {
		return nullptr;
	}
	return allocCommitted( static_cast<size_t>( layout.nBytes ), static_cast<size_t>( layout.nAlignment ) );
}

void *SIRLinearAllocator::allocPlanned( const SIRLifetimeLayout& layout )
{
	return alloc( layout.nBytes, layout.nAlignment );
}
