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

#include "SIRRenderGlobalBuffer.h"

SIRRenderGlobalBuffer::SIRRenderGlobalBuffer(
	const SIRSharedPtr<SIRRenderDevice>& pDevice,
	const SIRRenderGlobalBufferDesc& rDesc,
	const SIRRenderBufferMemoryInfo& rMemoryInfo
) noexcept
	: SIRRenderResource( pDevice ),
	  m_nSize( rDesc.buffer.nSizeBytes ),
	  m_nMinimumAlignment( rDesc.nMinimumRangeAlignment ),
	  m_MemoryInfo( rMemoryInfo ),
	  m_Ranges( getHostAllocator() ),
	  m_FreeRanges( getHostAllocator() )
{
	if ( !m_nSize || !m_nMinimumAlignment || m_FreeRanges.tryPushBack( { 0, m_nSize } ) != SIRContainerResult::SIR_CONTAINER_OK ) {
		invalidateMetadata();
	}
}

// GPU offsets are 64-bit even on 32-bit hosts, and need not be powers of two.
static bool alignRange( uint64_t nOffset, uint64_t nAlignment, uint64_t& rAligned ) noexcept
{
	const uint64_t nRemainder = nOffset % nAlignment;
	const uint64_t nPadding = nRemainder ? nAlignment - nRemainder : 0;
	if ( nOffset > UINT64_MAX - nPadding ) {
		return false;
	}
	rAligned = nOffset + nPadding;
	return true;
}

static bool combineAlignments( uint64_t nA, uint64_t nB, uint64_t& nAlignment ) noexcept
{
	uint64_t nX = nA;
	uint64_t nY = nB;
	while ( nY ) {
		const uint64_t nRemainder = nX % nY;
		nX = nY;
		nY = nRemainder;
	}
	if ( !nX || nA / nX > UINT64_MAX / nB ) {
		return false;
	}
	nAlignment = ( nA / nX ) * nB;
	return true;
}

uint32_t SIRRenderGlobalBuffer::lowerBoundRange( uint64_t nOffset ) const noexcept
{
	uint32_t nFirst = 0;
	uint32_t nLast = m_Ranges.size();
	while ( nFirst < nLast ) {
		const uint32_t nMiddle = nFirst + ( nLast - nFirst ) / 2;
		if ( m_Ranges[nMiddle].range.nOffsetBytes < nOffset ) {
			nFirst = nMiddle + 1;
		} else {
			nLast = nMiddle;
		}
	}
	return nFirst;
}

uint32_t SIRRenderGlobalBuffer::lowerBoundFreeRange( uint64_t nOffset ) const noexcept
{
	uint32_t nFirst = 0;
	uint32_t nLast = m_FreeRanges.size();
	while ( nFirst < nLast ) {
		const uint32_t nMiddle = nFirst + ( nLast - nFirst ) / 2;
		if ( m_FreeRanges[nMiddle].nOffsetBytes < nOffset ) {
			nFirst = nMiddle + 1;
		} else {
			nLast = nMiddle;
		}
	}
	return nFirst;
}

uint32_t SIRRenderGlobalBuffer::findRange( const RangeReservation& rReservation ) const noexcept
{
	if ( rReservation.pOwner != this ) {
		return UINT32_MAX;
	}
	const uint32_t nIndex = lowerBoundRange( rReservation.range.nOffsetBytes );
	if ( nIndex == m_Ranges.size() ) {
		return UINT32_MAX;
	}
	const RangeRecord& rRecord = m_Ranges[nIndex];
	if ( rRecord.nSerial != rReservation.nSerial || rRecord.range.nOffsetBytes != rReservation.range.nOffsetBytes ||
		 rRecord.range.nSizeBytes != rReservation.range.nSizeBytes ) {
		return UINT32_MAX;
	}
	return nIndex;
}

SIRRenderResult SIRRenderGlobalBuffer::reserveRange( uint64_t nSize, uint64_t nAlignment, RangeReservation& rReservation ) noexcept
{
	if ( !isValid() ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( !nSize || !nAlignment ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( m_nNextSerial == UINT64_MAX || m_Ranges.size() > UINT32_MAX - 2 ) {
		return SIRRenderResult::CapacityExceeded;
	}
	uint64_t nCombined = 0;
	if ( !combineAlignments( nAlignment, m_nMinimumAlignment, nCombined ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	// Search free intervals only; in-flight intervals never participate in the search.
	uint64_t nStart = 0;
	uint32_t nFree = 0;
	for ( ; nFree < m_FreeRanges.size(); ++nFree ) {
		const SIRRenderBufferRange& rFree = m_FreeRanges[nFree];
		const uint64_t nEnd = rFree.nOffsetBytes + rFree.nSizeBytes;
		if ( alignRange( rFree.nOffsetBytes, nCombined, nStart ) && nStart <= nEnd && nSize <= nEnd - nStart ) {
			break;
		}
	}
	if ( nFree == m_FreeRanges.size() ) {
		return SIRRenderResult::OutOfMemory;
	}
	// At most N+1 free intervals exist for N live allocations. Reserve before publishing so release cannot allocate.
	const uint32_t nRequired = m_Ranges.size() + 2;
	if ( nRequired > m_FreeRanges.capacity() ) {
		uint32_t nCapacity = 0;
		if ( SIRRawStorage::calculateGrowth( m_FreeRanges.capacity(), nRequired, &nCapacity ) != SIRContainerResult::SIR_CONTAINER_OK ) {
			return SIRRenderResult::CapacityExceeded;
		}
		const SIRContainerResult eReserve = m_FreeRanges.tryReserve( nCapacity );
		if ( eReserve != SIRContainerResult::SIR_CONTAINER_OK ) {
			return eReserve == SIRContainerResult::SIR_CONTAINER_OUT_OF_MEMORY ? SIRRenderResult::OutOfMemory : SIRRenderResult::CapacityExceeded;
		}
	}
	const SIRRenderBufferRange freeRange = m_FreeRanges[nFree];
	const RangeRecord record{ { nStart, nSize }, m_nNextSerial, false };
	const uint32_t nIndex = lowerBoundRange( nStart );
	const SIRContainerResult eInsert = m_Ranges.tryInsert( nIndex, record );
	if ( eInsert != SIRContainerResult::SIR_CONTAINER_OK ) {
		return eInsert == SIRContainerResult::SIR_CONTAINER_OUT_OF_MEMORY ? SIRRenderResult::OutOfMemory : SIRRenderResult::CapacityExceeded;
	}
	const uint64_t nPrefix = nStart - freeRange.nOffsetBytes;
	const uint64_t nSuffix = freeRange.nSizeBytes - nPrefix - nSize;
	if ( nPrefix && nSuffix ) {
		const SIRRenderBufferRange suffix{ nStart + nSize, nSuffix };
		if ( m_FreeRanges.tryInsert( nFree + 1, suffix ) != SIRContainerResult::SIR_CONTAINER_OK ) {
			m_Ranges.tryEraseOrdered( nIndex );
			return SIRRenderResult::CapacityExceeded;
		}
		m_FreeRanges[nFree].nSizeBytes = nPrefix;
	} else if ( nPrefix ) {
		m_FreeRanges[nFree].nSizeBytes = nPrefix;
	} else if ( nSuffix ) {
		m_FreeRanges[nFree] = { nStart + nSize, nSuffix };
	} else {
		m_FreeRanges.tryEraseOrdered( nFree );
	}
	rReservation = { record.range, record.nSerial, this };
	++m_nNextSerial;
	m_nUsed += nSize;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderGlobalBuffer::retireRange( const RangeReservation& rReservation ) noexcept
{
	const uint32_t nIndex = findRange( rReservation );
	if ( nIndex == UINT32_MAX || m_Ranges[nIndex].bRetired ) {
		return SIRRenderResult::InvalidArgument;
	}
	m_Ranges[nIndex].bRetired = true;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderGlobalBuffer::insertFreeRange( const SIRRenderBufferRange& rRange ) noexcept
{
	const uint32_t nIndex = lowerBoundFreeRange( rRange.nOffsetBytes );
	const bool bJoinPrevious = nIndex != 0 && m_FreeRanges[nIndex - 1].nOffsetBytes + m_FreeRanges[nIndex - 1].nSizeBytes == rRange.nOffsetBytes;
	const bool bJoinNext = nIndex < m_FreeRanges.size() && rRange.nOffsetBytes + rRange.nSizeBytes == m_FreeRanges[nIndex].nOffsetBytes;
	if ( bJoinPrevious ) {
		m_FreeRanges[nIndex - 1].nSizeBytes += rRange.nSizeBytes;
		if ( bJoinNext ) {
			m_FreeRanges[nIndex - 1].nSizeBytes += m_FreeRanges[nIndex].nSizeBytes;
			m_FreeRanges.tryEraseOrdered( nIndex );
		}
	} else if ( bJoinNext ) {
		m_FreeRanges[nIndex].nOffsetBytes = rRange.nOffsetBytes;
		m_FreeRanges[nIndex].nSizeBytes += rRange.nSizeBytes;
	} else if ( m_FreeRanges.tryInsert( nIndex, rRange ) != SIRContainerResult::SIR_CONTAINER_OK ) {
		return SIRRenderResult::CapacityExceeded;
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderGlobalBuffer::removeRange( const RangeReservation& rReservation, bool bRetired ) noexcept
{
	const uint32_t nIndex = findRange( rReservation );
	if ( nIndex == UINT32_MAX || m_Ranges[nIndex].bRetired != bRetired ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderBufferRange range = m_Ranges[nIndex].range;
	const SIRRenderResult eResult = insertFreeRange( range );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	m_Ranges.tryEraseOrdered( nIndex );
	m_nUsed -= range.nSizeBytes;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderGlobalBuffer::releaseRetiredRange( const RangeReservation& rReservation ) noexcept
{
	return removeRange( rReservation, true );
}

SIRRenderResult SIRRenderGlobalBuffer::cancelReservation( const RangeReservation& rReservation ) noexcept
{
	return removeRange( rReservation, false );
}
