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

#include <Core/Memory/Allocators/SIRRingAllocator.h>
#include <Core/Algorithms/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Math/SIRMath.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <limits>

SIRRingAllocator::SIRRingAllocator( void )
	: m_pSegment( nullptr ),
	  m_pEntries( nullptr ),
	  m_pBase( nullptr ),
	  m_nCapacity( 0 ),
	  m_nHead( 0 ),
	  m_nTail( 0 ),
	  m_nNextSequence( 1 ),
	  m_nRetiredSequence( 0 ),
	  m_nCapacityMask( 0 ),
	  m_nCommittedPrefixBytes( 0 ),
	  m_nEntryCapacity( 0 ),
	  m_nEntryHead( 0 ),
	  m_nEntryTail( 0 ),
	  m_nCount( 0 )
{
}

uint64_t SIRRingAllocator::getRequiredMetadataBytes( uint32_t nMaxAllocations )
{
	return static_cast<uint64_t>( nMaxAllocations ) * sizeof( SIRRingEntry );
}

bool SIRRingAllocator::init( SIRMemorySegment *pSegment, uint32_t nMaxAllocations )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || nMaxAllocations == 0 || pSegment->getReservedBytes() == 0 ) {
		return false;
	}
	SIRRingEntry *pEntries =
		( ( SIRRingEntry * )( pSegment->getManager()->allocateMetadata( getRequiredMetadataBytes( nMaxAllocations ), alignof( SIRRingEntry ) ) ) );
	if ( pEntries == nullptr ) {
		return false;
	}
	m_pSegment = pSegment;
	m_pEntries = pEntries;
	m_pBase = static_cast<uint8_t *>( pSegment->getBase() );
	m_nCapacity = pSegment->getReservedBytes();
	m_nPageBytes = pSegment->getPageSize();
	m_nCapacityMask = SIR_IS_POWER_OF_TWO( m_nCapacity ) ? m_nCapacity - 1 : 0;
	m_nEntryCapacity = nMaxAllocations;
	return true;
}

bool SIRRingAllocator::commitThrough( uint64_t nEnd )
{
	if ( nEnd <= m_nCommittedPrefixBytes ) {
		return true;
	}
	uint64_t nTarget = 0;
	if ( !SIRArithmeticOps::alignAddress( nEnd, m_nPageBytes, &nTarget ) ) {
		return false;
	}
	if ( nTarget > m_nCapacity || !m_pSegment->commit( m_nCommittedPrefixBytes, nTarget - m_nCommittedPrefixBytes ) ) {
		return false;
	}
	m_nCommittedPrefixBytes = nTarget;
	return true;
}

bool SIRRingAllocator::precommit( void )
{
	return m_pSegment != nullptr && commitThrough( m_nCapacity );
}

bool SIRRingAllocator::trimIfEmpty( void )
{
	if ( m_pSegment == nullptr || m_nCount != 0 ) {
		return false;
	}
	if ( m_nCommittedPrefixBytes != 0 && !m_pSegment->decommit( 0, m_nCommittedPrefixBytes ) ) {
		return false;
	}
	m_nCommittedPrefixBytes = 0;
	return true;
}

bool SIRRingAllocator::shutdown( void )
{
	if ( !trimIfEmpty() ) {
		return false;
	}
	m_pSegment = nullptr;
	m_pEntries = nullptr;
	m_pBase = nullptr;
	m_nCapacity = 0;
	m_nCapacityMask = 0;
	m_nCommittedPrefixBytes = 0;
	m_nHead = 0;
	m_nTail = 0;
	m_nNextSequence = 1;
	m_nRetiredSequence = 0;
	m_nEntryCapacity = 0;
	m_nEntryHead = 0;
	m_nEntryTail = 0;
	m_nCount = 0;
	return true;
}

uint64_t SIRRingAllocator::getFreeBytes( void ) const
{
	return m_pSegment == nullptr ? 0 : m_nCapacity - ( m_nHead - m_nTail );
}

uint64_t SIRRingAllocator::getLastSequence( void ) const
{
	return m_nNextSequence - 1;
}

uint32_t SIRRingAllocator::getOutstandingCount( void ) const
{
	return m_nCount;
}
