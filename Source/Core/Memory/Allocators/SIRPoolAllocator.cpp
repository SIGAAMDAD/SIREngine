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

#include <Core/Memory/Allocators/SIRPoolAllocator.h>
#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Base/SIRArithmeticOps.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <cstring>
#include <limits>

SIRPoolAllocator::SIRPoolAllocator( void )
	: m_pSegment( nullptr ),
	  m_pBase( nullptr ),
	  m_nStrideReciprocal( 0 ),
	  m_nStrideShift( 0 ),
	  m_nCommittedPrefixBytes( 0 ),
	  m_nCommitIncrementBytes( 0 ),
	  m_nObjectBytes( 0 ),
	  m_nSlotStride( 0 ),
	  m_nCapacitySlots( 0 ),
	  m_nFreshIndex( 0 ),
	  m_nFreeHead( SIR_POOL_INVALID_SLOT ),
	  m_nLiveCount( 0 ),
	  m_pLiveBits( nullptr ),
	  m_nLiveBitmapWords( 0 )
{
}

bool SIRPoolAllocator::init( SIRMemorySegment *pSegment, uint32_t nObjectBytes, uint32_t nAlignment, uint64_t nCommitIncrementBytes )
{
	if ( m_pSegment != nullptr || pSegment == nullptr || pSegment->getBase() == nullptr || nObjectBytes == 0 || !SIR_IS_POWER_OF_TWO( nAlignment ) ) {
		return false;
	}
	SIRSegmentOwnershipClaim claim( pSegment, this );
	if ( !claim ) {
		return false;
	}

	const uint64_t nPageSize = pSegment->getPageSize();
	const uint64_t nCapacityBytes = pSegment->getReservedBytes();
	if ( nPageSize == 0 || nCapacityBytes == 0 ) {
		return false;
	}

	uint64_t nStride = 0;
	const uint64_t nMinimumSlot = nObjectBytes > sizeof( uint32_t ) ? nObjectBytes : sizeof( uint32_t );
	if ( !SIRArithmeticOps::alignAddress( nMinimumSlot, nAlignment, &nStride ) ) {
		return false;
	}
	if ( nStride > ( std::numeric_limits<uint32_t>::max )() ) {
		return false;
	}

	const uintptr_t nBaseAddress = reinterpret_cast<uintptr_t>( pSegment->getBase() );
	uint64_t nAlignedAddress = 0;
	if ( !SIRArithmeticOps::alignAddress( nBaseAddress, nAlignment, &nAlignedAddress ) ) {
		return false;
	}
	if ( nAlignedAddress < nBaseAddress ) {
		return false;
	}

	const uint64_t nFirstOffset = nAlignedAddress - nBaseAddress;
	if ( nFirstOffset >= nCapacityBytes ) {
		return false;
	}

	uint64_t nCount = ( nCapacityBytes - nFirstOffset ) / nStride;
	if ( nCount > ( std::numeric_limits<uint32_t>::max )() ) {
		nCount = ( std::numeric_limits<uint32_t>::max )();
	}
	if ( nCount == 0 ) {
		return false;
	}

	uint64_t nIncrement = 0;
	if ( !SIRArithmeticOps::alignAddress( nCommitIncrementBytes != 0 ? nCommitIncrementBytes : nPageSize, nPageSize, &nIncrement ) ) {
		return false;
	}

	// One bit per slot rejects invalid double frees in every build.
	// Bitmap metadata lives in the manager's already-committed region.
	const uint64_t nWords = SIR_ROUND_UP_MULTIPLE( nCount, 64ull ) / 64;
	SIRMemoryManager *pManager = pSegment->getManager();
	if ( pManager == nullptr || nWords > ( std::numeric_limits<uint64_t>::max )() / sizeof( uint64_t ) ) {
		return false;
	}

	uint64_t *pLiveBits = static_cast<uint64_t *>( pManager->allocateRecyclableMetadata( nWords * sizeof( uint64_t ), pSegment->getDomain() ) );
	if ( pLiveBits == nullptr ) {
		return false;
	}
	m_pLiveBits = pLiveBits;
	m_nLiveBitmapWords = nWords;

	m_pSegment = pSegment;
	m_pBase = ( ( uint8_t * )static_cast<uintptr_t>( nAlignedAddress ) );
	if ( SIR_IS_POWER_OF_TWO( nStride ) ) {
		m_nStrideShift = SIRBitOps::firstBit( nStride );
		m_nStrideReciprocal = 0;
	} else {
		// Ceiling reciprocal: exact for divisible 32-bit offsets.
		m_nStrideShift = 0;
		m_nStrideReciprocal = static_cast<uint32_t>( SIRFixedSlotStorage::reciprocal( static_cast<uint32_t>( nStride ) ) );
	}
	m_nCommittedPrefixBytes = 0;
	m_nCommitIncrementBytes = nIncrement;
	m_nObjectBytes = nObjectBytes;
	m_nSlotStride = static_cast<uint32_t>( nStride );
	m_nCapacitySlots = static_cast<uint32_t>( nCount );
	m_nFreshIndex = 0;
	m_nFreeHead = SIR_POOL_INVALID_SLOT;
	m_nLiveCount = 0;
	claim.retain();
	return true;
}

bool SIRPoolAllocator::commitToSlotCount( uint32_t nSlots )
{
	if ( m_pSegment == nullptr || nSlots > m_nCapacitySlots ) {
		return false;
	}
	if ( nSlots == 0 ) {
		return true;
	}

	const uint64_t nFirstOffset = static_cast<uint64_t>( m_pBase - ( ( uint8_t * )( m_pSegment->getBase() ) ) );
	const uint64_t nRequestedEnd = nFirstOffset + static_cast<uint64_t>( nSlots ) * m_nSlotStride;
	if ( nRequestedEnd <= m_nCommittedPrefixBytes ) {
		return true;
	}

	uint64_t nTarget = 0;
	if ( !SIRFixedSlotStorage::commitmentTarget(
			 nRequestedEnd, m_nCommitIncrementBytes, m_pSegment->getReservedBytes(), m_pSegment->getPageSize(), nTarget ) ) {
		return false;
	}

	if ( !m_pSegment->commit( m_nCommittedPrefixBytes, nTarget - m_nCommittedPrefixBytes ) ) {
		return false;
	}

	m_nCommittedPrefixBytes = nTarget;
	const uint64_t nAvailable = ( nTarget - nFirstOffset ) / m_nSlotStride;
	m_nCommittedSlots = static_cast<uint32_t>( nAvailable < m_nCapacitySlots ? nAvailable : m_nCapacitySlots );
	return true;
}

bool SIRPoolAllocator::precommitSlots( uint32_t nSlots )
{
	return commitToSlotCount( nSlots );
}

bool SIRPoolAllocator::reset( bool bDecommit )
{
	if ( m_pSegment == nullptr || m_nLiveCount != 0 ) {
		return false;
	}

	if ( bDecommit && m_nCommittedPrefixBytes != 0 ) {
		if ( !m_pSegment->decommit( 0, m_nCommittedPrefixBytes ) ) {
			return false;
		}
		m_nCommittedPrefixBytes = 0;
		m_nCommittedSlots = 0;
	}

	m_nMagazineCount = 0;
	m_nFreshIndex = 0;
	m_nFreeHead = SIR_POOL_INVALID_SLOT;
	// Every live bit is already clear: reset requires zero outstanding slots.
	return true;
}

bool SIRPoolAllocator::shutdown( void )
{
	if ( !reset( true ) ) {
		return false;
	}
	if ( !m_pSegment->getManager()->releaseRecyclableMetadata( m_pLiveBits, m_nLiveBitmapWords * sizeof( uint64_t ), m_pSegment->getDomain() ) ) {
		return false;
	}

	if ( !m_pSegment->releaseAllocator( this ) ) {
		return false;
	}
	m_pSegment = nullptr;
	m_pBase = nullptr;
	m_nStrideReciprocal = 0;
	m_nStrideShift = 0;
	m_nCommittedPrefixBytes = 0;
	m_nCommitIncrementBytes = 0;
	m_nObjectBytes = 0;
	m_nSlotStride = 0;
	m_nCapacitySlots = 0;
	m_nFreshIndex = 0;
	m_nFreeHead = SIR_POOL_INVALID_SLOT;
	m_nLiveCount = 0;
	m_pLiveBits = nullptr;
	m_nLiveBitmapWords = 0;
	return true;
}

uint32_t SIRPoolAllocator::getObjectBytes( void ) const
{
	return m_nObjectBytes;
}

uint32_t SIRPoolAllocator::getSlotStride( void ) const
{
	return m_nSlotStride;
}

uint32_t SIRPoolAllocator::getCapacitySlots( void ) const
{
	return m_nCapacitySlots;
}

uint32_t SIRPoolAllocator::getLiveSlots( void ) const
{
	return m_nLiveCount;
}

uint32_t SIRPoolAllocator::getFreshSlots( void ) const
{
	return m_nFreshIndex;
}

uint64_t SIRPoolAllocator::getCommittedPrefixBytes( void ) const
{
	return m_nCommittedPrefixBytes;
}
