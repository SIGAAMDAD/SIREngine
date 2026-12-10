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

#include "SIRRenderStorageBufferView.h"
#include "SIRRenderStorageBuffer.h"
#include "../SIRRenderDevice.h"

SIRRenderResult SIRRenderStorageBufferView::validateDescription( const SIRRenderBufferViewDesc& rDesc ) noexcept
{
	if ( !rDesc.range.nSizeBytes || rDesc.range.nOffsetBytes > UINT64_MAX - rDesc.range.nSizeBytes || rDesc.eUsage == SIRRenderBufferUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( ( rDesc.eUsage & ~SIR_RENDER_VALID_BUFFER_USAGE ) != SIRRenderBufferUsage::None || rDesc.eKind > SIRRenderBufferViewKind::Typed ||
		 rDesc.eCounterMode > SIRRenderBufferCounterMode::Counter ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eCounterMode != SIRRenderBufferCounterMode::None &&
		 ( rDesc.eKind != SIRRenderBufferViewKind::Structured || ( rDesc.eUsage & SIRRenderBufferUsage::Storage ) == SIRRenderBufferUsage::None ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	switch ( rDesc.eKind ) {
	case SIRRenderBufferViewKind::Raw:
		if ( rDesc.range.nOffsetBytes % 4U || rDesc.range.nSizeBytes % 4U || ( rDesc.nStrideBytes && rDesc.nStrideBytes != 4U ) ) {
			return SIRRenderResult::InvalidArgument;
		}
		break;
	case SIRRenderBufferViewKind::Structured:
		if ( !rDesc.nStrideBytes || rDesc.range.nSizeBytes % rDesc.nStrideBytes || rDesc.range.nOffsetBytes % rDesc.nStrideBytes ) {
			return SIRRenderResult::InvalidArgument;
		}
		break;
	case SIRRenderBufferViewKind::Typed:
		if ( rDesc.eFormat == SIRRenderFormat::Unknown ) {
			return SIRRenderResult::InvalidArgument;
		}
		break;
	default:
		return SIRRenderResult::InvalidArgument;
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBufferView::getElementStride( uint32_t& nStride ) const noexcept
{
	if ( !hasValidMetadata() ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( m_Description.eKind == SIRRenderBufferViewKind::Raw ) {
		nStride = 4;
		return SIRRenderResult::Success;
	}
	if ( m_Description.eKind == SIRRenderBufferViewKind::Structured ) {
		nStride = m_Description.nStrideBytes;
		return SIRRenderResult::Success;
	}
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	SIRRenderFormatSupport support{};
	const SIRRenderResult eFormat = getDevice()->queryFormatSupport( m_Description.eFormat, support );
	if ( eFormat != SIRRenderResult::Success ) {
		return eFormat;
	}
	if ( support.nBlockWidth != 1 || support.nBlockHeight != 1 || !support.nBytesPerBlock ) {
		return SIRRenderResult::Unsupported;
	}
	if ( ( support.eFeatures & SIRRenderFormatFeature::BufferView ) == SIRRenderFormatFeature::None ) {
		return SIRRenderResult::Unsupported;
	}
	if ( m_Description.nStrideBytes && m_Description.nStrideBytes != support.nBytesPerBlock ) {
		return SIRRenderResult::InvalidArgument;
	}
	nStride = support.nBytesPerBlock;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBufferView::getElementCount( uint64_t& nCount ) const noexcept
{
	uint32_t nStride = 0;
	const SIRRenderResult eResult = getElementStride( nStride );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !nStride || m_Description.range.nSizeBytes % nStride || m_Description.range.nOffsetBytes % nStride ) {
		return SIRRenderResult::InvalidArgument;
	}
	nCount = m_Description.range.nSizeBytes / nStride;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBufferView::getElementRange( uint64_t nFirst, uint64_t nCount, SIRRenderBufferRange& rRange ) const noexcept
{
	uint32_t nStride = 0;
	const SIRRenderResult eResult = getElementStride( nStride );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !nStride || m_Description.range.nSizeBytes % nStride || m_Description.range.nOffsetBytes % nStride ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nCapacity = m_Description.range.nSizeBytes / nStride;
	if ( nFirst > nCapacity || nCount > nCapacity - nFirst ) {
		return SIRRenderResult::InvalidArgument;
	}
	rRange = { m_Description.range.nOffsetBytes + nFirst * nStride, nCount * nStride };
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderStorageBufferView::validateAgainst( const SIRRenderStorageBuffer& rBuffer ) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rBuffer );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	if ( !rBuffer.containsRange( m_Description.range ) || !rBuffer.hasUsage( m_Description.eUsage ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	uint64_t nCount = 0;
	return getElementCount( nCount );
}

SIRRenderResult SIRRenderStorageBufferView::getAllocationRange( const SIRRenderStorageBuffer& rBuffer, SIRRenderBufferRange& rRange ) const noexcept
{
	const SIRRenderResult eResult = validateAgainst( rBuffer );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	return rBuffer.getAllocationRange( m_Description.range, rRange );
}
