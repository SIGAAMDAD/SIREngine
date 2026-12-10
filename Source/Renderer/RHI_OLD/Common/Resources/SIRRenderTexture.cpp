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

#include "SIRRenderTexture.h"
#include "SIRRenderStorageBuffer.h"
#include "../SIRRenderDevice.h"
#include "../SIRRenderTransferContext.h"
#include "../Types/SIRRenderExtensionValidation.h"

static SIRRenderResult validateTextureData( const SIRRenderTextureDesc& rDesc, const SIRRenderTextureSubresourceData& rData ) noexcept
{
	if ( rData.nMip >= rDesc.nMipCount || rData.nBaseLayer >= rDesc.nArrayLayers || !rData.bytes.isValid() ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rData.eAspects == SIRRenderTextureAspect::None || ( rData.eAspects & SIRRenderTexture::getFormatAspects( rDesc.eFormat ) ) != rData.eAspects ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderTextureFootprint& rFootprint = rData.footprint;
	if ( rFootprint.nSizeBytes == 0 || rFootprint.nRowPitchBytes == 0 ||
		 !SIRRenderBufferRange{ rFootprint.nOffsetBytes, rFootprint.nSizeBytes }.fits( rData.bytes.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	// Slice/layer pitches and layer index are ordinary operands; native format checks remain required.
	if ( rFootprint.nSlicePitchBytes && rFootprint.nSlicePitchBytes < rFootprint.nRowPitchBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rFootprint.nLayerPitchBytes && rFootprint.nLayerPitchBytes < rFootprint.nSlicePitchBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	return SIRRenderResult::Success;
}

bool SIRRenderTexture::isValidShape( const SIRRenderTextureDesc& rDesc ) noexcept
{
	if ( !rDesc.nWidth || !rDesc.nHeight || !rDesc.nMipCount ) {
		return false;
	}
	if ( !rDesc.nDepth || !rDesc.nArrayLayers || !rDesc.samples.nCount ) {
		return false;
	}
	if ( rDesc.samples.eMode > SIRRenderSampleMode::NonMaskable || rDesc.nMipCount > getMaximumMipCount( { rDesc.nWidth, rDesc.nHeight, rDesc.nDepth } ) ) {
		return false;
	}
	if ( !rDesc.samples.isSingleSample() && rDesc.nMipCount != 1 ) {
		return false;
	}
	switch ( rDesc.eDimension ) {
	case SIRRenderTextureDimension::Texture1D:
		return rDesc.nHeight == 1 && rDesc.nDepth == 1 && rDesc.nArrayLayers == 1;
	case SIRRenderTextureDimension::Texture2D:
		return rDesc.nDepth == 1 && rDesc.nArrayLayers == 1;
	case SIRRenderTextureDimension::Texture3D:
		return rDesc.nArrayLayers == 1 && rDesc.samples.isSingleSample();
	case SIRRenderTextureDimension::Cube:
		return rDesc.nWidth == rDesc.nHeight && rDesc.nDepth == 1 && rDesc.nArrayLayers == 6;
	case SIRRenderTextureDimension::Texture1DArray:
		return rDesc.nHeight == 1 && rDesc.nDepth == 1;
	case SIRRenderTextureDimension::Texture2DArray:
		return rDesc.nDepth == 1;
	case SIRRenderTextureDimension::CubeArray:
		return rDesc.nWidth == rDesc.nHeight && rDesc.nDepth == 1 && rDesc.nArrayLayers % 6 == 0;
	}
	return false;
}

SIRRenderResult SIRRenderTexture::validateDescription( const SIRRenderTextureDesc& rDesc ) noexcept
{
	if ( !isValidShape( rDesc ) || rDesc.eUsage == SIRRenderTextureUsage::None ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( getFormatAspects( rDesc.eFormat ) == SIRRenderTextureAspect::None || !isValidHostAccess( rDesc.eCPUAccess, rDesc.eUpdateFrequency ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rDesc.eUpdateFrequency == SIRRenderUpdateFrequency::Immutable && rDesc.initialData.getSize() == 0 ) {
		return SIRRenderResult::InvalidArgument;
	}
	SIRRenderTextureUsage eUsage{};
	const SIRRenderResult eResult = SIRRenderDevice::resolveTextureUsage( rDesc, eUsage );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( rDesc.initialData.getSize() && !rDesc.initialData.getData() ) {
		return SIRRenderResult::InvalidArgument;
	}
	// The backend validates full format, layer, mip and aspect coverage, including block pitches.
	for ( size_t i = 0; i < rDesc.initialData.getSize(); ++i ) {
		const SIRRenderResult eDataResult = validateTextureData( rDesc, rDesc.initialData[i] );
		if ( eDataResult != SIRRenderResult::Success ) {
			return eDataResult;
		}
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::mapNative(
	const SIRRenderSubresourceRange& rRange [[maybe_unused]],
	SIRRenderMapFlag eFlags [[maybe_unused]],
	SIRRenderMappedTexture& rMapping [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::unmapNative( bool& bReleased ) noexcept
{
	bReleased = false;
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::flushNative( const SIRRenderBufferRange& rRange [[maybe_unused]] ) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::invalidateNative( const SIRRenderBufferRange& rRange [[maybe_unused]] ) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::uploadNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderTextureRegion& rRegion [[maybe_unused]],
	const SIRRenderTextureSubresourceData& rData [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::discardNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderSubresourceRange& rRange [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::copyFromNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderTexture& rSource [[maybe_unused]],
	const SIRRenderTextureCopy& rCopy [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::copyFromBufferNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderStorageBuffer& rSource [[maybe_unused]],
	const SIRRenderBufferTextureCopy& rCopy [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::copyToBufferNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	SIRRenderStorageBuffer& rDestination [[maybe_unused]],
	const SIRRenderBufferTextureCopy& rCopy [[maybe_unused]]
) const noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::clearNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderClearTexture& rClear [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::blitFromNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderTexture& rSource [[maybe_unused]],
	const SIRRenderTextureBlit& rBlit [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::resolveFromNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderTexture& rSource [[maybe_unused]],
	const SIRRenderTextureResolve& rResolve [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::generateMipmapsNative(
	SIRRenderTransferContext& rContext [[maybe_unused]],
	const SIRRenderSubresourceRange& rRange [[maybe_unused]]
) noexcept
{
	return SIRRenderResult::Unsupported;
}

SIRRenderTextureAspect SIRRenderTexture::getFormatAspects( SIRRenderFormat eFormat ) noexcept
{
	switch ( eFormat ) {
	case SIRRenderFormat::Unknown:
		return SIRRenderTextureAspect::None;
	case SIRRenderFormat::D16Unorm:
	case SIRRenderFormat::D24UnormX8:
	case SIRRenderFormat::D24Unorm:
	case SIRRenderFormat::D32Unorm:
	case SIRRenderFormat::D32Float:
		return SIRRenderTextureAspect::Depth;
	case SIRRenderFormat::S8Uint:
		return SIRRenderTextureAspect::Stencil;
	case SIRRenderFormat::D16UnormS8Uint:
	case SIRRenderFormat::D15UnormS1Uint:
	case SIRRenderFormat::D24UnormS4Uint:
	case SIRRenderFormat::D24UnormS8Uint:
	case SIRRenderFormat::D32FloatS8Uint:
		return SIRRenderTextureAspect::Depth | SIRRenderTextureAspect::Stencil;
	default:
		return eFormat <= SIRRenderFormat::D24Unorm ? SIRRenderTextureAspect::Color : SIRRenderTextureAspect::None;
	}
}

uint32_t SIRRenderTexture::getMaximumMipCount( const SIRRenderTextureExtent& rExtent ) noexcept
{
	uint32_t nLargest = rExtent.nWidth > rExtent.nHeight ? rExtent.nWidth : rExtent.nHeight;
	if ( rExtent.nDepth > nLargest ) {
		nLargest = rExtent.nDepth;
	}
	uint32_t nCount = 0;
	while ( nLargest ) {
		++nCount;
		nLargest >>= 1U;
	}
	return nCount;
}

static uint32_t mipDimension( uint32_t nBase, uint32_t nMip ) noexcept
{
	const uint32_t nValue = nMip < 32U ? nBase >> nMip : 0U;
	return nValue ? nValue : 1U;
}

SIRRenderResult SIRRenderTexture::getMipExtent( uint32_t nMip, SIRRenderTextureExtent& rExtent ) const noexcept
{
	if ( nMip >= getMipCount() || !hasValidMetadata() ) {
		return SIRRenderResult::InvalidArgument;
	}
	rExtent = { mipDimension( getWidth(), nMip ), mipDimension( getHeight(), nMip ), mipDimension( getDepth(), nMip ) };
	return SIRRenderResult::Success;
}

SIRRenderSubresourceRange SIRRenderTexture::getFullRange( void ) const noexcept
{
	return { 0, getMipCount(), getAspects(), 0, getArrayLayers() };
}

bool SIRRenderTexture::containsSubresources( const SIRRenderSubresourceRange& rRange ) const noexcept
{
	if ( !hasValidMetadata() || !rRange.nMipCount || !rRange.nLayerCount ) {
		return false;
	}
	if ( rRange.eAspects == SIRRenderTextureAspect::None || ( rRange.eAspects & getAspects() ) != rRange.eAspects ) {
		return false;
	}
	return SIRRenderBufferRange{ rRange.nBaseMip, rRange.nMipCount }.fits( getMipCount() ) &&
		   SIRRenderBufferRange{ rRange.nBaseLayer, rRange.nLayerCount }.fits( getArrayLayers() );
}

bool SIRRenderTexture::containsRegion( const SIRRenderTextureRegion& rRegion ) const noexcept
{
	if ( !containsSubresources( { rRegion.nMip, 1, rRegion.eAspects, rRegion.nBaseLayer, rRegion.nLayerCount } ) ) {
		return false;
	}
	if ( !rRegion.nWidth || !rRegion.nHeight || !rRegion.nDepth ) {
		return false;
	}
	SIRRenderTextureExtent extent{};
	if ( getMipExtent( rRegion.nMip, extent ) != SIRRenderResult::Success ) {
		return false;
	}
	return SIRRenderBufferRange{ rRegion.nX, rRegion.nWidth }.fits( extent.nWidth ) &&
		   SIRRenderBufferRange{ rRegion.nY, rRegion.nHeight }.fits( extent.nHeight ) &&
		   SIRRenderBufferRange{ rRegion.nZ, rRegion.nDepth }.fits( extent.nDepth );
}

static bool checkedProduct( uint64_t nLeft, uint64_t nRight, uint64_t& nResult ) noexcept
{
	if ( nRight && nLeft > UINT64_MAX / nRight ) {
		return false;
	}
	nResult = nLeft * nRight;
	return true;
}

static bool checkedSum( uint64_t nLeft, uint64_t nRight, uint64_t& nResult ) noexcept
{
	if ( nLeft > UINT64_MAX - nRight ) {
		return false;
	}
	nResult = nLeft + nRight;
	return true;
}

// Exact texel-block geometry for color formats. Aspect-specific depth/stencil and opaque layouts
// are not guessed from a combined format's block size.
static SIRRenderResult getColorRows( const SIRRenderTexture& rTexture, const SIRRenderTextureRegion& rRegion, uint64_t& nRowBytes, uint64_t& nRows ) noexcept
{
	if ( !rTexture.containsRegion( rRegion ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRegion.eAspects != SIRRenderTextureAspect::Color || !rTexture.getSamples().isSingleSample() ) {
		return SIRRenderResult::Unsupported;
	}
	SIRRenderFormatSupport support{};
	const SIRRenderResult eResult = rTexture.getDevice()->queryFormatSupport( rTexture.getFormat(), support );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( !support.nBlockWidth || !support.nBlockHeight || !support.nBytesPerBlock ) {
		return SIRRenderResult::Unsupported;
	}
	SIRRenderTextureExtent extent{};
	if ( rTexture.getMipExtent( rRegion.nMip, extent ) != SIRRenderResult::Success ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRegion.nX % support.nBlockWidth || rRegion.nY % support.nBlockHeight ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRegion.nWidth % support.nBlockWidth && rRegion.nX + rRegion.nWidth != extent.nWidth ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRegion.nHeight % support.nBlockHeight && rRegion.nY + rRegion.nHeight != extent.nHeight ) {
		return SIRRenderResult::InvalidArgument;
	}
	const uint64_t nBlocksX = ( static_cast<uint64_t>( rRegion.nWidth ) + support.nBlockWidth - 1 ) / support.nBlockWidth;
	nRowBytes = nBlocksX * support.nBytesPerBlock;
	nRows = ( static_cast<uint64_t>( rRegion.nHeight ) + support.nBlockHeight - 1 ) / support.nBlockHeight;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::getTightFootprint( const SIRRenderTextureRegion& rRegion, SIRRenderTextureFootprint& rFootprint ) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	uint64_t nRowBytes = 0;
	uint64_t nRows = 0;
	const SIRRenderResult eResult = getColorRows( *this, rRegion, nRowBytes, nRows );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	uint64_t nSlice = 0;
	uint64_t nLayer = 0;
	uint64_t nSize = 0;
	if ( !checkedProduct( nRowBytes, nRows, nSlice ) || !checkedProduct( nSlice, rRegion.nDepth, nLayer ) ||
		 !checkedProduct( nLayer, rRegion.nLayerCount, nSize ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	rFootprint = { 0, nRowBytes, nSize, nSlice, nLayer };
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::validateFootprint( const SIRRenderTextureRegion& rRegion, const SIRRenderTextureFootprint& rFootprint ) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( !containsRegion( rRegion ) || !rFootprint.nSizeBytes || !rFootprint.nRowPitchBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rFootprint.nOffsetBytes > UINT64_MAX - rFootprint.nSizeBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	uint64_t nRowBytes = 0;
	uint64_t nRows = 0;
	const SIRRenderResult eResult = getColorRows( *this, rRegion, nRowBytes, nRows );
	if ( eResult != SIRRenderResult::Success ) {
		return eResult;
	}
	if ( rFootprint.nRowPitchBytes < nRowBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	uint64_t nSliceBytes = 0;
	uint64_t nLayerBytes = 0;
	uint64_t nSize = 0;
	if ( !checkedProduct( rFootprint.nRowPitchBytes, nRows - 1, nSliceBytes ) || !checkedSum( nSliceBytes, nRowBytes, nSliceBytes ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	uint64_t nSlicePitch = rFootprint.nSlicePitchBytes;
	if ( !nSlicePitch && !checkedProduct( rFootprint.nRowPitchBytes, nRows, nSlicePitch ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	if ( nSlicePitch < nSliceBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !checkedProduct( nSlicePitch, rRegion.nDepth - 1, nLayerBytes ) || !checkedSum( nLayerBytes, nSliceBytes, nLayerBytes ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	uint64_t nLayerPitch = rFootprint.nLayerPitchBytes;
	if ( !nLayerPitch && !checkedProduct( nSlicePitch, rRegion.nDepth, nLayerPitch ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	if ( nLayerPitch < nLayerBytes ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !checkedProduct( nLayerPitch, rRegion.nLayerCount - 1, nSize ) || !checkedSum( nSize, nLayerBytes, nSize ) ) {
		return SIRRenderResult::CapacityExceeded;
	}
	return nSize <= rFootprint.nSizeBytes ? SIRRenderResult::Success : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRRenderTexture::validateTransfer( SIRRenderTextureUsage eUsage, bool bWrite ) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( !hasUsage( eUsage ) || ( bWrite && getUpdateFrequency() == SIRRenderUpdateFrequency::Immutable ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( isMapped() && !isPersistentlyMapped() ) {
		return SIRRenderResult::Busy;
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::validateTransferRange( const SIRRenderSubresourceRange& rRange, SIRRenderTextureUsage eUsage, bool bWrite ) const noexcept
{
	return containsSubresources( rRange ) ? validateTransfer( eUsage, bWrite ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRRenderTexture::validateTransferRegion( const SIRRenderTextureRegion& rRegion, SIRRenderTextureUsage eUsage, bool bWrite ) const noexcept
{
	return containsRegion( rRegion ) ? validateTransfer( eUsage, bWrite ) : SIRRenderResult::InvalidArgument;
}

SIRRenderResult SIRRenderTexture::map( const SIRRenderSubresourceRange& rRange, SIRRenderMapFlag eFlags, SIRRenderMappedTexture& rMapping ) noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( isMapped() ) {
		return SIRRenderResult::Busy;
	}
	if ( !containsSubresources( rRange ) || rRange.nMipCount != 1 || !getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !supports( SIRRenderTextureOperations::Map | SIRRenderTextureOperations::Unmap ) ) {
		return SIRRenderResult::Unsupported;
	}
	if ( ( eFlags & SIRRenderMapFlag::FlushExplicit ) != SIRRenderMapFlag::None && !supports( SIRRenderTextureOperations::Flush ) ) {
		return SIRRenderResult::Unsupported;
	}
	const SIRRenderResult eFlagsResult = validateMapFlags( getCPUAccess(), getUpdateFrequency(), m_MemoryInfo.eMapFlags, eFlags );
	if ( eFlagsResult != SIRRenderResult::Success ) {
		return eFlagsResult;
	}
	SIRRenderMappedTexture mapping{};
	const SIRRenderResult eMap = mapNative( rRange, eFlags, mapping );
	if ( eMap != SIRRenderResult::Success ) {
		return eMap;
	}
	const SIRRenderTextureFootprint& rFootprint = mapping.footprint;
	if ( !mapping.bytes.isValid() || !rFootprint.nRowPitchBytes || !rFootprint.nSizeBytes ||
		 !SIRRenderBufferRange{ rFootprint.nOffsetBytes, rFootprint.nSizeBytes }.fits( mapping.bytes.nSizeBytes ) ) {
		bool bReleased = false;
		unmapNative( bReleased );
		if ( !bReleased ) {
			invalidateMetadata();
		}
		return SIRRenderResult::DriverError;
	}
	m_Mapping = mapping;
	m_MappedSubresources = rRange;
	m_eMapFlags = eFlags;
	rMapping = mapping;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::unmap( void ) noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( !isMapped() ) {
		return SIRRenderResult::InvalidState;
	}
	bool bReleased = false;
	const SIRRenderResult eResult = unmapNative( bReleased );
	if ( bReleased ) {
		m_Mapping = {};
		m_MappedSubresources = {};
		m_eMapFlags = SIRRenderMapFlag::None;
	}
	return eResult == SIRRenderResult::Success && !bReleased ? SIRRenderResult::DriverError : eResult;
}

SIRRenderResult SIRRenderTexture::getMappedBytes( SIRRenderByteView& rBytes, SIRRenderTextureFootprint& rFootprint ) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( !isMapped() || ( m_eMapFlags & SIRRenderMapFlag::Read ) == SIRRenderMapFlag::None ) {
		return SIRRenderResult::InvalidState;
	}
	rBytes = { m_Mapping.bytes.pData, m_Mapping.bytes.nSizeBytes };
	rFootprint = m_Mapping.footprint;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::getMappedWritableBytes( SIRRenderMappedTexture& rMapping ) noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( !isMapped() || ( m_eMapFlags & SIRRenderMapFlag::Write ) == SIRRenderMapFlag::None ) {
		return SIRRenderResult::InvalidState;
	}
	rMapping = m_Mapping;
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTexture::validateMappingRange(
	const SIRRenderBufferRange& rRange,
	SIRRenderMapFlag eAccess,
	SIRRenderTextureOperations eOperation
) const noexcept
{
	const SIRRenderResult eUse = validateUse();
	if ( eUse != SIRRenderResult::Success ) {
		return eUse;
	}
	if ( !isMapped() || ( m_eMapFlags & eAccess ) != eAccess ) {
		return SIRRenderResult::InvalidState;
	}
	if ( !rRange.fits( m_Mapping.bytes.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	return supports( eOperation ) ? SIRRenderResult::Success : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::flush( const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRRenderResult eResult = validateMappingRange( rRange, SIRRenderMapFlag::Write, SIRRenderTextureOperations::Flush );
	if ( eResult != SIRRenderResult::Success || !rRange.nSizeBytes ) {
		return eResult;
	}
	return flushNative( rRange );
}

SIRRenderResult SIRRenderTexture::invalidate( const SIRRenderBufferRange& rRange ) noexcept
{
	const SIRRenderResult eResult = validateMappingRange( rRange, SIRRenderMapFlag::Read, SIRRenderTextureOperations::Invalidate );
	if ( eResult != SIRRenderResult::Success || !rRange.nSizeBytes ) {
		return eResult;
	}
	return invalidateNative( rRange );
}

SIRRenderResult SIRRenderTexture::upload(
	SIRRenderTransferContext& rContext,
	const SIRRenderTextureRegion& rRegion,
	const SIRRenderTextureSubresourceData& rData
) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::UploadTexture );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eRegion = validateTransferRegion( rRegion, SIRRenderTextureUsage::CopyDestination, true );
	if ( eRegion != SIRRenderResult::Success ) {
		return eRegion;
	}
	if ( rData.nMip != rRegion.nMip || rData.nBaseLayer != rRegion.nBaseLayer || rData.eAspects != rRegion.eAspects ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !getSamples().isSingleSample() || !rData.bytes.isValid() ||
		 !SIRRenderBufferRange{ rData.footprint.nOffsetBytes, rData.footprint.nSizeBytes }.fits( rData.bytes.nSizeBytes ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eFootprint = validateFootprint( rRegion, rData.footprint );
	if ( eFootprint != SIRRenderResult::Success && eFootprint != SIRRenderResult::Unsupported ) {
		return eFootprint;
	}
	// Unsupported footprint arithmetic (e.g. separate depth aspect) is validated natively.
	return supports( SIRRenderTextureOperations::Upload ) ? uploadNative( rContext, rRegion, rData ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::discard( SIRRenderTransferContext& rContext, const SIRRenderSubresourceRange& rRange ) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::DiscardResource );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eRange = validateTransferRange( rRange, SIRRenderTextureUsage::None, true );
	if ( eRange != SIRRenderResult::Success ) {
		return eRange;
	}
	return supports( SIRRenderTextureOperations::Discard ) ? discardNative( rContext, rRange ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::validateCopyOperands(
	const SIRRenderTexture& rSource,
	const SIRRenderTextureRegion& rSourceRegion,
	const SIRRenderTextureRegion& rDestinationRegion
) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rSource );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	if ( rSourceRegion.eAspects != rDestinationRegion.eAspects || rSourceRegion.nLayerCount != rDestinationRegion.nLayerCount ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( !rSource.containsRegion( rSourceRegion ) || !containsRegion( rDestinationRegion ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	return SIRRenderResult::Success;
}

static bool sameCopyExtent( const SIRRenderTextureRegion& rLeft, const SIRRenderTextureRegion& rRight ) noexcept
{
	return rLeft.nWidth == rRight.nWidth && rLeft.nHeight == rRight.nHeight && rLeft.nDepth == rRight.nDepth;
}

static bool regionsOverlap( const SIRRenderTextureRegion& rLeft, const SIRRenderTextureRegion& rRight ) noexcept
{
	if ( rLeft.nMip != rRight.nMip || ( rLeft.eAspects & rRight.eAspects ) == SIRRenderTextureAspect::None ) {
		return false;
	}
	if ( rLeft.nBaseLayer >= rRight.nBaseLayer + rRight.nLayerCount || rRight.nBaseLayer >= rLeft.nBaseLayer + rLeft.nLayerCount ) {
		return false;
	}
	if ( rLeft.nX >= rRight.nX + rRight.nWidth || rRight.nX >= rLeft.nX + rLeft.nWidth ) {
		return false;
	}
	if ( rLeft.nY >= rRight.nY + rRight.nHeight || rRight.nY >= rLeft.nY + rLeft.nHeight ) {
		return false;
	}
	return rLeft.nZ < rRight.nZ + rRight.nDepth && rRight.nZ < rLeft.nZ + rLeft.nDepth;
}

SIRRenderResult SIRRenderTexture::copyFrom( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureCopy& rCopy ) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::CopyTexture );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eOperands = validateCopyOperands( rSource, rCopy.source, rCopy.destination );
	if ( eOperands != SIRRenderResult::Success ) {
		return eOperands;
	}
	if ( !sameCopyExtent( rCopy.source, rCopy.destination ) || !rSource.getSamples().matches( getSamples() ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eRead = rSource.validateTransfer( SIRRenderTextureUsage::CopySource, false );
	if ( eRead != SIRRenderResult::Success ) {
		return eRead;
	}
	const SIRRenderResult eWrite = validateTransfer( SIRRenderTextureUsage::CopyDestination, true );
	if ( eWrite != SIRRenderResult::Success ) {
		return eWrite;
	}
	if ( &rSource == this && regionsOverlap( rCopy.source, rCopy.destination ) ) {
		return SIRRenderResult::ResourceHazard;
	}
	return supports( SIRRenderTextureOperations::CopyFrom ) ? copyFromNative( rContext, rSource, rCopy ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::copyFromBuffer(
	SIRRenderTransferContext& rContext,
	const SIRRenderStorageBuffer& rSource,
	const SIRRenderBufferTextureCopy& rCopy
) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::CopyBufferToTexture );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult ePeer = validatePeer( rSource );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	const SIRRenderResult eRead =
		rSource.validateTransferRange( { rCopy.buffer.nOffsetBytes, rCopy.buffer.nSizeBytes }, SIRRenderBufferUsage::CopySource, false );
	if ( eRead != SIRRenderResult::Success ) {
		return eRead;
	}
	const SIRRenderResult eWrite = validateTransferRegion( rCopy.texture, SIRRenderTextureUsage::CopyDestination, true );
	if ( eWrite != SIRRenderResult::Success ) {
		return eWrite;
	}
	if ( !getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eFootprint = validateFootprint( rCopy.texture, rCopy.buffer );
	if ( eFootprint != SIRRenderResult::Success && eFootprint != SIRRenderResult::Unsupported ) {
		return eFootprint;
	}
	return supports( SIRRenderTextureOperations::CopyFromBuffer ) ? copyFromBufferNative( rContext, rSource, rCopy ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::copyToBuffer(
	SIRRenderTransferContext& rContext,
	SIRRenderStorageBuffer& rDestination,
	const SIRRenderBufferTextureCopy& rCopy
) const noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::CopyTextureToBuffer );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult ePeer = validatePeer( rDestination );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	const SIRRenderResult eRead = validateTransferRegion( rCopy.texture, SIRRenderTextureUsage::CopySource, false );
	if ( eRead != SIRRenderResult::Success ) {
		return eRead;
	}
	const SIRRenderResult eWrite =
		rDestination.validateTransferRange( { rCopy.buffer.nOffsetBytes, rCopy.buffer.nSizeBytes }, SIRRenderBufferUsage::CopyDestination, true );
	if ( eWrite != SIRRenderResult::Success ) {
		return eWrite;
	}
	if ( !getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eFootprint = validateFootprint( rCopy.texture, rCopy.buffer );
	if ( eFootprint != SIRRenderResult::Success && eFootprint != SIRRenderResult::Unsupported ) {
		return eFootprint;
	}
	return supports( SIRRenderTextureOperations::CopyToBuffer ) ? copyToBufferNative( rContext, rDestination, rCopy ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::clear( SIRRenderTransferContext& rContext, const SIRRenderClearTexture& rClear ) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::ClearTexture );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eRange = validateTransferRange( rClear.subresources, SIRRenderTextureUsage::None, true );
	if ( eRange != SIRRenderResult::Success ) {
		return eRange;
	}
	const SIRRenderResult eExtensions = sirValidateRenderExtensions( SIRRenderExtensionParent::ClearTexture, rClear.extensions );
	if ( eExtensions != SIRRenderResult::Success ) {
		return eExtensions;
	}
	if ( ( rClear.subresources.eAspects & SIRRenderTextureAspect::Depth ) != SIRRenderTextureAspect::None &&
		 !( rClear.fDepth >= 0.0f && rClear.fDepth <= 1.0f ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	// Actual clear route (transfer, attachment, native image clear) is selected by the backend.
	return supports( SIRRenderTextureOperations::Clear ) ? clearNative( rContext, rClear ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::blitFrom( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureBlit& rBlit ) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::BlitTexture );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eOperands = validateCopyOperands( rSource, rBlit.source, rBlit.destination );
	if ( eOperands != SIRRenderResult::Success ) {
		return eOperands;
	}
	if ( rBlit.eFilter > SIRRenderFilter::Cubic || !rSource.getSamples().isSingleSample() || !getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eRead = rSource.validateTransfer( SIRRenderTextureUsage::CopySource, false );
	if ( eRead != SIRRenderResult::Success ) {
		return eRead;
	}
	const SIRRenderResult eWrite = validateTransfer( SIRRenderTextureUsage::CopyDestination, true );
	if ( eWrite != SIRRenderResult::Success ) {
		return eWrite;
	}
	if ( &rSource == this && regionsOverlap( rBlit.source, rBlit.destination ) ) {
		return SIRRenderResult::ResourceHazard;
	}
	return supports( SIRRenderTextureOperations::BlitFrom ) ? blitFromNative( rContext, rSource, rBlit ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::resolveFrom(
	SIRRenderTransferContext& rContext,
	const SIRRenderTexture& rSource,
	const SIRRenderTextureResolve& rResolve
) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::ResolveTexture );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eOperands = validateCopyOperands( rSource, rResolve.source, rResolve.destination );
	if ( eOperands != SIRRenderResult::Success ) {
		return eOperands;
	}
	if ( rResolve.eMode == SIRRenderResolveMode::None || rResolve.eMode > SIRRenderResolveMode::SampleZero ||
		 !sameCopyExtent( rResolve.source, rResolve.destination ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rSource.getSamples().isSingleSample() || !getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	const SIRRenderResult eRead = rSource.validateTransfer( SIRRenderTextureUsage::ResolveSource, false );
	if ( eRead != SIRRenderResult::Success ) {
		return eRead;
	}
	const SIRRenderResult eWrite = validateTransfer( SIRRenderTextureUsage::ResolveDestination, true );
	if ( eWrite != SIRRenderResult::Success ) {
		return eWrite;
	}
	return supports( SIRRenderTextureOperations::ResolveFrom ) ? resolveFromNative( rContext, rSource, rResolve ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::generateMipmaps( SIRRenderTransferContext& rContext, const SIRRenderSubresourceRange& rRange ) noexcept
{
	const SIRRenderResult eContext = rContext.checkTransfer( *this, SIRRenderCommandOp::GenerateMipmaps );
	if ( eContext != SIRRenderResult::Success ) {
		return eContext;
	}
	const SIRRenderResult eRange = validateTransferRange( rRange, SIRRenderTextureUsage::GenerateMipmaps, true );
	if ( eRange != SIRRenderResult::Success ) {
		return eRange;
	}
	if ( !getSamples().isSingleSample() ) {
		return SIRRenderResult::InvalidArgument;
	}
	if ( rRange.nMipCount == 1 ) {
		return SIRRenderResult::Success;
	}
	return supports( SIRRenderTextureOperations::GenerateMipmaps ) ? generateMipmapsNative( rContext, rRange ) : SIRRenderResult::Unsupported;
}

SIRRenderResult SIRRenderTexture::generateMipmaps( SIRRenderTransferContext& rContext ) noexcept
{
	return generateMipmaps( rContext, getFullRange() );
}
