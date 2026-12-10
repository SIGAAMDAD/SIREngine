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

#include "SIRRenderStorageBuffer.h"
#include <string.h>
#include <Core/Memory/SIRStorageMath.h>
#include "../SIRRenderDevice.h"
#include "../SIRRenderTransferContext.h"
#include "../Types/SIRRenderExtensionValidation.h"

SIRRenderResult SIRRenderStorageBuffer::copyHostBytes(
	SIRRenderMutableByteView dst,
	SIRRenderByteView src,
	uint64_t nDestinationOffset,
	const SIRRenderBufferRange& rSource
) noexcept
{
	const SIRRenderBufferRange destination{ nDestinationOffset, rSource.nSizeBytes };
	if ( !dst.isValid() || !src.isValid() || !rSource.fits( src.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !destination.fits( dst.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rSource.nSizeBytes != 0 ) {
		memmove(
			static_cast<uint8_t *>( dst.pData ) + nDestinationOffset,
			static_cast<const uint8_t *>( src.pData ) + rSource.nOffsetBytes,
			static_cast<size_t>( rSource.nSizeBytes )
		);
	}
	return SIRRenderResult::Success;
}

// Exact 32-bit repeated pattern encoded little endian, including a trailing partial pattern.
// The GPU-native fill path may impose stronger offset/size restrictions; use staged upload otherwise.
SIRRenderResult SIRRenderStorageBuffer::fillHostBytes( SIRRenderMutableByteView dst, const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept
{
	if ( !dst.isValid() || !rRange.fits( dst.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRange.nSizeBytes == 0 ) {
		return SIRRenderResult::Success;
	}
	uint8_t *pData = static_cast<uint8_t *>( dst.pData ) + rRange.nOffsetBytes;
	for ( uint64_t i = 0; i < rRange.nSizeBytes; ++i ) {
		pData[i] = static_cast<uint8_t>( nPattern >> ( ( i & 3U ) * 8U ) );
	}
	return SIRRenderResult::Success;
}

static bool sirRenderStridedRangeFits(
	uint64_t nCapacity,
	uint64_t nOffset,
	uint64_t nStride,
	const SIRRenderStorageBuffer::SIRRenderStridedCopy& rCopy
) noexcept
{
	if ( rCopy.nElementCount == 0 ) {
		return nOffset <= nCapacity;
	}
	if ( rCopy.nElementBytes == 0 || nStride < rCopy.nElementBytes || nOffset > nCapacity ) {
		return false;
	}
	size_t nLast = 0;
	if ( rCopy.nElementCount - 1 > SIZE_MAX || nStride > SIZE_MAX ||
		 !SIRStorageMath::checkedMultiply( static_cast<size_t>( rCopy.nElementCount - 1 ), static_cast<size_t>( nStride ), &nLast ) ) {
		return false;
	}
	return nLast <= nCapacity - nOffset && rCopy.nElementBytes <= nCapacity - nOffset - nLast;
}

bool SIRRenderStorageBuffer::areHostViewsDisjoint( SIRRenderMutableByteView dst, SIRRenderByteView src ) noexcept
{
	if ( dst.nSizeBytes == 0 || src.nSizeBytes == 0 ) {
		return true;
	}
	const uintptr_t nDst = reinterpret_cast<uintptr_t>( dst.pData );
	const uintptr_t nSrc = reinterpret_cast<uintptr_t>( src.pData );
	return nDst >= nSrc ? nDst - nSrc >= src.nSizeBytes : nSrc - nDst >= dst.nSizeBytes;
}

SIRRenderResult SIRRenderStorageBuffer::copyStrided(
	SIRRenderMutableByteView dst,
	SIRRenderByteView src,
	const SIRRenderStorageBuffer::SIRRenderStridedCopy& rCopy
) noexcept
{
	if ( !dst.isValid() || !src.isValid() || !areHostViewsDisjoint( dst, src ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !sirRenderStridedRangeFits( src.nSizeBytes, rCopy.nSourceOffset, rCopy.nSourceStride, rCopy ) ||
		 !sirRenderStridedRangeFits( dst.nSizeBytes, rCopy.nDestinationOffset, rCopy.nDestinationStride, rCopy ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	for ( uint64_t i = 0; i < rCopy.nElementCount; ++i ) {
		memcpy(
			static_cast<uint8_t *>( dst.pData ) + rCopy.nDestinationOffset + i * rCopy.nDestinationStride,
			static_cast<const uint8_t *>( src.pData ) + rCopy.nSourceOffset + i * rCopy.nSourceStride,
			static_cast<size_t>( rCopy.nElementBytes )
		);
	}
	return SIRRenderResult::Success;
}

// Immutable buffers require complete, nonoverlapping initial coverage of the logical allocation.
static bool validBufferInitialData( const SIRRenderBufferDesc& rDescription ) noexcept
{
	if ( rDescription.initialData.getSize() && !rDescription.initialData.getData() ) {
		return false;
	}
	uint64_t nCoveredBytes = 0;
	const bool bImmutable = rDescription.eUpdateFrequency == SIRRenderUpdateFrequency::Immutable;
	for ( size_t i = 0; i < rDescription.initialData.getSize(); ++i ) {
		const SIRRenderBufferInitialData& rData = rDescription.initialData[i];
		const SIRRenderBufferRange& rRange = rData.range;
		if ( rRange.nOffsetBytes > rDescription.nSizeBytes || rRange.nSizeBytes > rDescription.nSizeBytes - rRange.nOffsetBytes ) {
			return false;
		}
		if ( rRange.nSizeBytes == 0 || !rData.bytes.isValid() || rData.bytes.nSizeBytes < rRange.nSizeBytes ) {
			return false;
		}
		if ( !bImmutable ) {
			continue;
		}
		// Immutable initialization must cover the full logical resource. Overlapping ranges
		// cannot establish coverage by counting the same bytes twice.
		const uint64_t nEnd = rRange.nOffsetBytes + rRange.nSizeBytes;
		for ( size_t j = 0; j < i; ++j ) {
			const SIRRenderBufferRange& rPrevious = rDescription.initialData[j].range;
			if ( rRange.nOffsetBytes < rPrevious.nOffsetBytes + rPrevious.nSizeBytes && rPrevious.nOffsetBytes < nEnd ) {
				return false;
			}
		}
		nCoveredBytes += rRange.nSizeBytes;
	}
	return !bImmutable || nCoveredBytes == rDescription.nSizeBytes;
}

SIRRenderResult SIRRenderStorageBuffer::validateDescription( const SIRRenderBufferDesc& rDesc ) noexcept
{
	if ( rDesc.nSizeBytes == 0 || rDesc.eUsage == SIRRenderBufferUsage::None || !isValidHostAccess( rDesc.eCPUAccess, rDesc.eUpdateFrequency ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !validBufferInitialData( rDesc ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderBufferUsage eUsage{};
	return SIRRenderDevice::resolveBufferUsage( rDesc, eUsage );
}

SIRRenderResult SIRRenderStorageBuffer::mapNative(
	const SIRRenderBufferRange& rRange [[maybe_unused]],
	SIRRenderMapFlag eFlags [[maybe_unused]],
	SIRRenderMutableByteView& rMapping [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::unmapNative( bool& bReleased ) noexcept
{
	bReleased = false;
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::flushNative( const SIRRenderBufferRange& rRange [[maybe_unused]] ) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::invalidateNative( const SIRRenderBufferRange& rRange [[maybe_unused]] ) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::getNativeDeviceAddress( uint64_t& nAddress [[maybe_unused]] ) const noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::updateNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	uint64_t nOffset [[maybe_unused]],
	SIRRenderByteView bytes [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::fillNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderBufferRange& rRange [[maybe_unused]],
	uint32_t nPattern [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::discardNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderBufferRange& rRange [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::copyFromNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderStorageBuffer& rSource [[maybe_unused]],
	const SIRRenderBufferCopy& rCopy [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::getAllocationRange( const SIRRenderBufferRange& rRange, SIRRenderBufferRange& rAllocationRange ) const noexcept
{
	if ( !containsRange( rRange ) || !hasValidMetadata() ) {
		return SIRRenderResult::InvalidArgument;
	}
	rAllocationRange = { getOffset() + rRange.nOffsetBytes, rRange.nSizeBytes };
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBuffer::validateTransferRange( const SIRRenderBufferRange& rRange, SIRRenderBufferUsage eUsage, bool bWrite ) const noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !containsRange( rRange ) || !hasUsage( eUsage ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( bWrite && getUpdateFrequency() == SIRRenderUpdateFrequency::Immutable ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( isMapped() && !isPersistentlyMapped() ) {
		return SIRRenderResult::Busy;
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBuffer::map( const SIRRenderBufferRange& rRange, SIRRenderMapFlag eFlags, SIRRenderMutableByteView& rMapping ) noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( isMapped() ) {
		return SIRRenderResult::Busy;
	}
	if ( !rRange.nSizeBytes || rRange.nSizeBytes > SIZE_MAX || !containsRange( rRange ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !supports( SIRRenderStorageBufferOperations::Map | SIRRenderStorageBufferOperations::Unmap ) ) {
		return SIRRenderResult::Unsupported;
	}
	if ( ( eFlags & SIRRenderMapFlag::FlushExplicit ) != SIRRenderMapFlag::None && !supports( SIRRenderStorageBufferOperations::Flush ) ) {
		return SIRRenderResult::Unsupported;
	}
	const SIRRenderResult eFlagsResult = validateMapFlags( getCPUAccess(), getUpdateFrequency(), m_MemoryInfo.eMapFlags, eFlags );
	if ( eFlagsResult != SIRRenderResult::Success ) {
		return eFlagsResult;
	}
	SIRRenderMutableByteView mapping{};
	const SIRRenderResult eMap = mapNative( rRange, eFlags, mapping );
	if ( eMap != SIRRenderResult::Success ) {
		return eMap;
	}
	if ( !mapping.isValid() || mapping.nSizeBytes != rRange.nSizeBytes ) {
		bool bReleased = false;
		unmapNative( bReleased );
		if ( !bReleased ) {
			invalidateMetadata();
		}
		return SIRRenderResult::DriverError;
	}
	m_Mapping = mapping;
	m_MappedRange = rRange;
	m_eMapFlags = eFlags;
	rMapping = mapping;
	return SIRRenderResult::Success;
}

void SIRRenderStorageBuffer::clearMapping( void ) noexcept
{
	m_Mapping = {};
	m_MappedRange = {};
	m_eMapFlags = SIRRenderMapFlag::None;
}

SIRRenderResult SIRRenderStorageBuffer::unmap( void ) noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !isMapped() ) {
		return SIRRenderResult::InvalidState;
	}
	bool bReleased = false;
	const SIRRenderResult eUnmap = unmapNative( bReleased );
	if ( bReleased ) {
		clearMapping();
	}
	if ( eUnmap == SIRRenderResult::Success && !bReleased ) {
		return SIRRenderResult::DriverError;
	}
	return eUnmap;
}

SIRRenderResult SIRRenderStorageBuffer::getMappedBytes( SIRRenderByteView& rBytes ) const noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !isMapped() || ( m_eMapFlags & SIRRenderMapFlag::Read ) == SIRRenderMapFlag::None ) {
		return SIRRenderResult::InvalidState;
	}
	rBytes = { m_Mapping.pData, m_Mapping.nSizeBytes };
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBuffer::getMappedWritableBytes( SIRRenderMutableByteView& rBytes ) noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !isMapped() || ( m_eMapFlags & SIRRenderMapFlag::Write ) == SIRRenderMapFlag::None ) {
		return SIRRenderResult::InvalidState;
	}
	rBytes = m_Mapping;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBuffer::validateMappingRange(
	const SIRRenderBufferRange& rRange,
	SIRRenderMapFlag eAccess,
	SIRRenderStorageBufferOperations eOperation
) const noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !isMapped() || ( m_eMapFlags & eAccess ) != eAccess ) {
		return SIRRenderResult::InvalidState;
	}
	if ( rRange.nOffsetBytes < m_MappedRange.nOffsetBytes ||
		 !SIRRenderBufferRange{ rRange.nOffsetBytes - m_MappedRange.nOffsetBytes, rRange.nSizeBytes }.fits( m_MappedRange.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	return supports( eOperation ) ? SIRRenderResult::Success : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::flush( const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRRenderResult eResult = validateMappingRange( rRange, SIRRenderMapFlag::Write, SIRRenderStorageBufferOperations::Flush );
	if ( eResult != SIRRenderResult::Success || !rRange.nSizeBytes ) {
		return eResult;
	}
	return flushNative( rRange );
}

SIRRenderResult SIRRenderStorageBuffer::invalidate( const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRRenderResult eResult = validateMappingRange( rRange, SIRRenderMapFlag::Read, SIRRenderStorageBufferOperations::Invalidate );
	if ( eResult != SIRRenderResult::Success || !rRange.nSizeBytes ) {
		return eResult;
	}
	return invalidateNative( rRange );
}

SIRRenderResult SIRRenderStorageBuffer::getDeviceAddress( uint64_t& nAddress ) const noexcept
{
	const SIRRenderResult eResult = validateUse();
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !supports( SIRRenderStorageBufferOperations::GetDeviceAddress ) || !hasUsage( SIRRenderBufferUsage::DeviceAddress ) ) {
		return SIRRenderResult::Unsupported;
	}
	uint64_t nValue = 0;
	const SIRRenderResult eAddress = getNativeDeviceAddress( nValue );
	if ( eAddress == SIRRenderResult::Success ) {
		if ( !nValue ) {
			return SIRRenderResult::DriverError;
		}
		nAddress = nValue;
	}
	return eAddress;
}

SIRRenderResult SIRRenderStorageBuffer::update( SIRRenderTransferContext& rContext, uint64_t nOffset, SIRRenderByteView bytes ) noexcept
{
	if ( !bytes.isValid() ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eRange = validateTransferRange( { nOffset, bytes.nSizeBytes }, SIRRenderBufferUsage::CopyDestination, true );
	if ( eRange != SIRRenderResult::Success || !bytes.nSizeBytes ) {
		return eRange;
	}
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::UpdateBuffer );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	return supports( SIRRenderStorageBufferOperations::Update ) ? updateNative( rContext, nOffset, bytes ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::fill( SIRRenderTransferContext& rContext, const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept
{
	const SIRRenderResult eRange = validateTransferRange( rRange, SIRRenderBufferUsage::CopyDestination, true );
	if ( eRange != SIRRenderResult::Success || !rRange.nSizeBytes ) {
		return eRange;
	}
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::FillBuffer );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	return supports( SIRRenderStorageBufferOperations::Fill ) ? fillNative( rContext, rRange, nPattern ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::discard( SIRRenderTransferContext& rContext, const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRRenderResult eRange = validateTransferRange( rRange, SIRRenderBufferUsage::None, true );
	if ( eRange != SIRRenderResult::Success || !rRange.nSizeBytes ) {
		return eRange;
	}
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::DiscardResource );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	return supports( SIRRenderStorageBufferOperations::Discard ) ? discardNative( rContext, rRange ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderStorageBuffer::copyFrom(
	SIRRenderTransferContext& rContext,
	const SIRRenderStorageBuffer& rSource,
	const SIRRenderBufferCopy& rCopy
) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::CopyBuffer );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eSource = validatePeer( rSource );
	if ( eSource != SIRRenderResult::Success ) {
		return eSource;
	}
	const SIRRenderResult eRead = rSource.validateTransferRange( { rCopy.nSourceOffsetBytes, rCopy.nSizeBytes }, SIRRenderBufferUsage::CopySource, false );
	if ( eRead != SIRRenderResult::Success ) {
		return eRead;
	}
	const SIRRenderResult eWrite = validateTransferRange( { rCopy.nDestinationOffsetBytes, rCopy.nSizeBytes }, SIRRenderBufferUsage::CopyDestination, true );
	if ( eWrite != SIRRenderResult::Success || !rCopy.nSizeBytes ) {
		return eWrite;
	}
	if ( &rSource == this && rCopy.nSourceOffsetBytes < rCopy.nDestinationOffsetBytes + rCopy.nSizeBytes &&
		 rCopy.nDestinationOffsetBytes < rCopy.nSourceOffsetBytes + rCopy.nSizeBytes ) {
		return SIRRenderResult::ResourceHazard;
	}
	return supports( SIRRenderStorageBufferOperations::CopyFrom ) ? copyFromNative( rContext, rSource, rCopy ) : SIRRenderResult::Unsupported;
}
