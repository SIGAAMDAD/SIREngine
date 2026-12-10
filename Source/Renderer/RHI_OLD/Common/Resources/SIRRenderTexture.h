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

#ifndef __SIR_RENDER_TEXTURE_H__
#define __SIR_RENDER_TEXTURE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include "SIRRenderResource.h"

#include "../Types/SIRRenderOperations.h"
#include "../Types/SIRRenderCommonExtensions.h"

struct SIRRenderTextureExtent
{
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nDepth;
};

class SIRRenderTexture : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderTextureDesc& rDesc ) noexcept;
	static bool isValidShape( const SIRRenderTextureDesc& rDesc ) noexcept;
	static SIRRenderTextureAspect getFormatAspects( SIRRenderFormat eFormat ) noexcept;
	static uint32_t getMaximumMipCount( const SIRRenderTextureExtent& rExtent ) noexcept;

	bool hasUsage( SIRRenderTextureUsage eUsage ) const noexcept
	{
		return ( m_eUsage & eUsage ) == eUsage;
	}

	bool supports( SIRRenderTextureOperations eOperations ) const noexcept
	{
		return sirRenderHasOperations( m_eOperations, eOperations );
	}

	SIRRenderTextureAspect getAspects( void ) const noexcept
	{
		return getFormatAspects( m_eFormat );
	}

	SIRRenderResult getMipExtent( uint32_t nMip, SIRRenderTextureExtent& rExtent ) const noexcept;
	SIRRenderSubresourceRange getFullRange( void ) const noexcept;
	bool containsSubresources( const SIRRenderSubresourceRange& rRange ) const noexcept;
	bool containsRegion( const SIRRenderTextureRegion& rRegion ) const noexcept;
	SIRRenderResult getTightFootprint( const SIRRenderTextureRegion& rRegion, SIRRenderTextureFootprint& rFootprint ) const noexcept;
	SIRRenderResult validateFootprint( const SIRRenderTextureRegion& rRegion, const SIRRenderTextureFootprint& rFootprint ) const noexcept;

	SIRRenderHostMapping getHostMapping( void ) const noexcept
	{
		return m_MemoryInfo.eHostMapping;
	}

	bool isMapped( void ) const noexcept
	{
		return m_Mapping.bytes.pData != nullptr;
	}

	bool isPersistentlyMapped( void ) const noexcept
	{
		return isMapped() && getHostMapping() != SIRRenderHostMapping::Transient;
	}

	SIRRenderSubresourceRange getMappedSubresources( void ) const noexcept
	{
		return m_MappedSubresources;
	}

	SIRRenderMapFlag getMapFlags( void ) const noexcept
	{
		return m_eMapFlags;
	}

	SIRRenderResult getMappedBytes( SIRRenderByteView& rBytes, SIRRenderTextureFootprint& rFootprint ) const noexcept;
	SIRRenderResult getMappedWritableBytes( SIRRenderMappedTexture& rMapping ) noexcept;
	SIRRenderResult map( const SIRRenderSubresourceRange& rRange, SIRRenderMapFlag eFlags, SIRRenderMappedTexture& rMapping ) noexcept;
	SIRRenderResult unmap( void ) noexcept;
	SIRRenderResult flush( const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult invalidate( const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult upload( SIRRenderTransferContext& rContext, const SIRRenderTextureRegion& rRegion, const SIRRenderTextureSubresourceData& rData ) noexcept;
	SIRRenderResult discard( SIRRenderTransferContext& rContext, const SIRRenderSubresourceRange& rRange ) noexcept;
	SIRRenderResult copyFrom( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureCopy& rCopy ) noexcept;
	SIRRenderResult copyFromBuffer(
		SIRRenderTransferContext& rContext,
		const SIRRenderStorageBuffer& rSource,
		const SIRRenderBufferTextureCopy& rCopy
	) noexcept;
	SIRRenderResult copyToBuffer(
		SIRRenderTransferContext& rContext,
		SIRRenderStorageBuffer& rDestination,
		const SIRRenderBufferTextureCopy& rCopy
	) const noexcept;
	SIRRenderResult clear( SIRRenderTransferContext& rContext, const SIRRenderClearTexture& rClear ) noexcept;
	SIRRenderResult blitFrom( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureBlit& rBlit ) noexcept;
	SIRRenderResult resolveFrom( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureResolve& rResolve ) noexcept;
	SIRRenderResult generateMipmaps( SIRRenderTransferContext& rContext, const SIRRenderSubresourceRange& rRange ) noexcept;
	SIRRenderResult generateMipmaps( SIRRenderTransferContext& rContext ) noexcept;
	SIRRenderResult validateTransferRegion( const SIRRenderTextureRegion& rRegion, SIRRenderTextureUsage eUsage, bool bWrite ) const noexcept;

	SIRRenderTextureDesc getDescription( void ) const noexcept
	{
		return { m_nWidth,
			m_nHeight,
			m_nMipCount,
			m_eUsage,
			m_eCPUAccess,
			m_eFormat,
			m_eUpdateFrequency,
			{},
			{},
			m_eDimension,
			m_nDepth,
			m_nArrayLayers,
			m_Samples };
	}

	uint32_t getWidth( void ) const noexcept
	{
		return m_nWidth;
	}

	uint32_t getHeight( void ) const noexcept
	{
		return m_nHeight;
	}

	uint32_t getMipCount( void ) const noexcept
	{
		return m_nMipCount;
	}

	SIRRenderFormat getFormat( void ) const noexcept
	{
		return m_eFormat;
	}

	SIRRenderTextureDimension getDimension( void ) const noexcept
	{
		return m_eDimension;
	}

	uint32_t getDepth( void ) const noexcept
	{
		return m_nDepth;
	}

	uint32_t getArrayLayers( void ) const noexcept
	{
		return m_nArrayLayers;
	}

	SIRRenderSampleDesc getSamples( void ) const noexcept
	{
		return m_Samples;
	}

	SIRRenderTextureMemoryInfo getMemoryInfo( void ) const noexcept
	{
		return m_MemoryInfo;
	}

	SIRRenderTextureUsage getUsage( void ) const noexcept
	{
		return m_eUsage;
	}

	SIRRenderCPUAccess getCPUAccess( void ) const noexcept
	{
		return m_eCPUAccess;
	}

	SIRRenderUpdateFrequency getUpdateFrequency( void ) const noexcept
	{
		return m_eUpdateFrequency;
	}

	SIRRenderTextureOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

protected:
	// Map a single mip. Native hook owns layout/aspect restrictions and returns one pitched span.
	// All GPU operations issue/record on the supplied context and preserve graph dependencies.
	virtual SIRRenderResult mapNative( const SIRRenderSubresourceRange& rRange, SIRRenderMapFlag eFlags, SIRRenderMappedTexture& rMapping ) noexcept;
	virtual SIRRenderResult unmapNative( bool& bReleased ) noexcept;
	virtual SIRRenderResult flushNative( const SIRRenderBufferRange& rRange ) noexcept;
	virtual SIRRenderResult invalidateNative( const SIRRenderBufferRange& rRange ) noexcept;
	virtual SIRRenderResult uploadNative(
		SIRRenderTransferContext& rContext,
		const SIRRenderTextureRegion& rRegion,
		const SIRRenderTextureSubresourceData& rData
	) noexcept;
	virtual SIRRenderResult discardNative( SIRRenderTransferContext& rContext, const SIRRenderSubresourceRange& rRange ) noexcept;
	virtual SIRRenderResult copyFromNative( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureCopy& rCopy ) noexcept;
	virtual SIRRenderResult copyFromBufferNative(
		SIRRenderTransferContext& rContext,
		const SIRRenderStorageBuffer& rSource,
		const SIRRenderBufferTextureCopy& rCopy
	) noexcept;
	virtual SIRRenderResult copyToBufferNative(
		SIRRenderTransferContext& rContext,
		SIRRenderStorageBuffer& rDestination,
		const SIRRenderBufferTextureCopy& rCopy
	) const noexcept;
	virtual SIRRenderResult clearNative( SIRRenderTransferContext& rContext, const SIRRenderClearTexture& rClear ) noexcept;
	virtual SIRRenderResult blitFromNative( SIRRenderTransferContext& rContext, const SIRRenderTexture& rSource, const SIRRenderTextureBlit& rBlit ) noexcept;
	virtual SIRRenderResult resolveFromNative(
		SIRRenderTransferContext& rContext,
		const SIRRenderTexture& rSource,
		const SIRRenderTextureResolve& rResolve
	) noexcept;
	virtual SIRRenderResult generateMipmapsNative( SIRRenderTransferContext& rContext, const SIRRenderSubresourceRange& rRange ) noexcept;

	SIRRenderTexture(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderTextureDesc& rDesc,
		const SIRRenderTextureMemoryInfo& rMemoryInfo,
		SIRRenderTextureOperations eOperations = SIRRenderTextureOperations::None
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_nWidth( rDesc.nWidth ),
		  m_nHeight( rDesc.nHeight ),
		  m_nMipCount( rDesc.nMipCount ),
		  m_eUsage( rDesc.eUsage ),
		  m_eCPUAccess( rDesc.eCPUAccess ),
		  m_eFormat( rDesc.eFormat ),
		  m_eUpdateFrequency( rDesc.eUpdateFrequency ),
		  m_eDimension( rDesc.eDimension ),
		  m_nDepth( rDesc.nDepth ),
		  m_nArrayLayers( rDesc.nArrayLayers ),
		  m_Samples( rDesc.samples ),
		  m_MemoryInfo( rMemoryInfo ),
		  m_eOperations( eOperations )
	{
		if ( !isValidShape( rDesc ) || getAspects() == SIRRenderTextureAspect::None || !isValidHostAccess( m_eCPUAccess, m_eUpdateFrequency ) ) {
			invalidateMetadata();
		}
	}

private:
	SIRRenderResult validateTransfer( SIRRenderTextureUsage eUsage, bool bWrite ) const noexcept;
	SIRRenderResult validateTransferRange( const SIRRenderSubresourceRange& rRange, SIRRenderTextureUsage eUsage, bool bWrite ) const noexcept;
	SIRRenderResult validateMappingRange( const SIRRenderBufferRange& rRange, SIRRenderMapFlag eAccess, SIRRenderTextureOperations eOperation ) const noexcept;
	SIRRenderResult validateCopyOperands(
		const SIRRenderTexture& rSource,
		const SIRRenderTextureRegion& rSourceRegion,
		const SIRRenderTextureRegion& rDestinationRegion
	) const noexcept;
	SIRRenderMappedTexture m_Mapping{};
	SIRRenderSubresourceRange m_MappedSubresources{};
	SIRRenderMapFlag m_eMapFlags{ SIRRenderMapFlag::None };
	const uint32_t m_nWidth;
	const uint32_t m_nHeight;
	const uint32_t m_nMipCount;
	const SIRRenderTextureUsage m_eUsage;
	const SIRRenderCPUAccess m_eCPUAccess;
	const SIRRenderFormat m_eFormat;
	const SIRRenderUpdateFrequency m_eUpdateFrequency;
	const SIRRenderTextureDimension m_eDimension;
	const uint32_t m_nDepth;
	const uint32_t m_nArrayLayers;
	const SIRRenderSampleDesc m_Samples;
	const SIRRenderTextureMemoryInfo m_MemoryInfo;
	const SIRRenderTextureOperations m_eOperations;
};

#endif // __SIR_RENDER_TEXTURE_H__
