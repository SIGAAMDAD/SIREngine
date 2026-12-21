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

#include <Core/Memory/Shared/SIRSharedMemoryPool.h>
#include <Core/Memory/SIRMemorySegment.h>
#include <Core/Base/SIRArithmeticOps.h>

SIRSharedMemoryPool::SIRSharedMemoryPool( void )
	: m_pSegment( nullptr ),
	  m_nCursor( 0 )
{
}

bool SIRSharedMemoryPool::init( SIRMemorySegment *pSegment )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || pSegment->getBase() == nullptr || pSegment->getCommittedBytes() != 0 ||
		 !SIR_IS_POWER_OF_TWO( pSegment->getPageSize() ) ) {
		return false;
	}
	if ( pSegment->getReservedBytes() > UINTPTR_MAX || pSegment->getPageSize() > UINTPTR_MAX ) {
		return false;
	}
	if ( !pSegment->tryClaimAllocator( this ) ) {
		return false;
	}
	m_pSegment = pSegment;
	m_nPageBytes = static_cast<uintptr_t>( pSegment->getPageSize() );
	m_nCapacity = static_cast<uintptr_t>( pSegment->getReservedBytes() );
	return true;
}

bool SIRSharedMemoryPool::shutdown( void )
{
	if ( m_pSegment == nullptr || m_nCursor != 0 || m_pSegment->getCommittedBytes() != 0 ) {
		return false;
	}
	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_nPageBytes = 0;
	m_nCapacity = 0;
	return true;
}

bool SIRSharedMemoryPool::allocateRegion( uint64_t nBytes, SIRSharedMemoryRegion& region )
{
	if ( m_pSegment == nullptr || nBytes == 0 ) {
		return false;
	}
	const uint64_t nPage = m_nPageBytes;
	if ( nBytes > UINT64_MAX - ( nPage - 1 ) ) {
		return false;
	}
	const uint64_t nAligned = SIR_ALIGN_UP( nBytes, nPage );
	if ( nAligned > m_nCapacity - m_nCursor ) {
		return false;
	}
	region = { m_pSegment, m_nCursor, nAligned };
	m_nCursor += nAligned;
	return true;
}

bool SIRSharedMemoryPool::releaseLastRegion( const SIRSharedMemoryRegion& region )
{
	if ( region.pSegment != m_pSegment || region.nReservedBytes == 0 || region.nReservedBytes > m_nCursor ||
		 region.nOffsetBytes != m_nCursor - region.nReservedBytes ) {
		return false;
	}
	// Decommit only the carved pages. No live client may retain pointers.
	if ( region.pSegment->getCommittedBytes() != 0 && !region.pSegment->decommit( region.nOffsetBytes, region.nReservedBytes ) ) {
		return false;
	}
	m_nCursor = region.nOffsetBytes;
	return true;
}

uint64_t SIRSharedMemoryPool::getAvailableBytes( void ) const
{
	return m_pSegment == nullptr ? 0 : m_nCapacity - m_nCursor;
}

SIRMemorySegment *SIRSharedMemoryPool::getSegment( void ) const
{
	return m_pSegment;
}

void *SIRSharedMemoryPool::getBase( const SIRSharedMemoryRegion& region )
{
	if ( region.pSegment == nullptr || region.nOffsetBytes > region.pSegment->getReservedBytes() ||
		 region.nReservedBytes > region.pSegment->getReservedBytes() - region.nOffsetBytes ) {
		return nullptr;
	}
	return static_cast<uint8_t *>( region.pSegment->getBase() ) + region.nOffsetBytes;
}

bool SIRSharedMemoryPool::commit( const SIRSharedMemoryRegion& region, uint64_t nOffset, uint64_t nBytes )
{
	if ( getBase( region ) == nullptr || nOffset > region.nReservedBytes || nBytes > region.nReservedBytes - nOffset ) {
		return false;
	}
	return nBytes == 0 || region.pSegment->commit( region.nOffsetBytes + nOffset, nBytes );
}

bool SIRSharedMemoryPool::decommit( const SIRSharedMemoryRegion& region, uint64_t nOffset, uint64_t nBytes )
{
	if ( getBase( region ) == nullptr || nOffset > region.nReservedBytes || nBytes > region.nReservedBytes - nOffset ) {
		return false;
	}
	return nBytes == 0 || region.pSegment->decommit( region.nOffsetBytes + nOffset, nBytes );
}
