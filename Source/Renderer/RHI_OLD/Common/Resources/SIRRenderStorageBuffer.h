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

#ifndef __SIR_RENDER_STORAGE_BUFFER_H__
#define __SIR_RENDER_STORAGE_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include "SIRRenderResource.h"

#include "../Types/SIRRenderOperations.h"

class SIRRenderStorageBuffer : public SIRRenderResource
{
public:
	struct SIRRenderStridedCopy
	{
		uint64_t nSourceOffset;
		uint64_t nDestinationOffset;
		uint64_t nSourceStride;
		uint64_t nDestinationStride;
		uint64_t nElementBytes;
		uint64_t nElementCount;
	};

	static SIRRenderResult validateDescription( const SIRRenderBufferDesc& rDesc ) noexcept;
	static SIRRenderResult copyStrided( SIRRenderMutableByteView dst, SIRRenderByteView src, const SIRRenderStridedCopy& rCopy ) noexcept;

	bool supports( SIRRenderStorageBufferOperations eOperations ) const noexcept
	{
		return sirRenderHasOperations( m_eOperations, eOperations );
	}

	bool hasUsage( SIRRenderBufferUsage eUsage ) const noexcept
	{
		return ( m_eUsage & eUsage ) == eUsage;
	}

	SIRRenderHostMapping getHostMapping( void ) const noexcept
	{
		return m_MemoryInfo.eHostMapping;
	}

	bool isMapped( void ) const noexcept
	{
		return m_Mapping.pData != nullptr;
	}

	bool isPersistentlyMapped( void ) const noexcept
	{
		return isMapped() && getHostMapping() != SIRRenderHostMapping::Transient;
	}

	SIRRenderBufferRange getMappedRange( void ) const noexcept
	{
		return m_MappedRange;
	}

	SIRRenderMapFlag getMapFlags( void ) const noexcept
	{
		return m_eMapFlags;
	}

	SIRRenderResult getMappedBytes( SIRRenderByteView& rBytes ) const noexcept;
	SIRRenderResult getMappedWritableBytes( SIRRenderMutableByteView& rBytes ) noexcept;
	SIRRenderResult map( const SIRRenderBufferRange& rRange, SIRRenderMapFlag eFlags, SIRRenderMutableByteView& rMapping ) noexcept;
	SIRRenderResult unmap( void ) noexcept;
	SIRRenderResult flush( const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult invalidate( const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult getDeviceAddress( uint64_t& nAddress ) const noexcept;
	// Destination receiver. The caller holds exact graph access and synchronizes native hazards.
	SIRRenderResult update( SIRRenderTransferContext& rContext, uint64_t nOffset, SIRRenderByteView bytes ) noexcept;
	SIRRenderResult fill( SIRRenderTransferContext& rContext, const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept;
	SIRRenderResult discard( SIRRenderTransferContext& rContext, const SIRRenderBufferRange& rRange ) noexcept;
	SIRRenderResult copyFrom( SIRRenderTransferContext& rContext, const SIRRenderStorageBuffer& rSource, const SIRRenderBufferCopy& rCopy ) noexcept;
	SIRRenderResult validateTransferRange( const SIRRenderBufferRange& rRange, SIRRenderBufferUsage eUsage, bool bWrite ) const noexcept;
	SIRRenderResult getAllocationRange( const SIRRenderBufferRange& rRange, SIRRenderBufferRange& rAllocationRange ) const noexcept;
	// Host-visible snapshots only; backend establishes GPU synchronization.
	static SIRRenderResult copyHostBytes(
		SIRRenderMutableByteView dst,
		SIRRenderByteView src,
		uint64_t nDestinationOffset,
		const SIRRenderBufferRange& rSource
	) noexcept;
	static SIRRenderResult fillHostBytes( SIRRenderMutableByteView dst, const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept;

	SIRRenderBufferDesc getDescription( void ) const noexcept
	{
		return { m_nSizeBytes, m_eUsage, m_eCPUAccess, m_eUpdateFrequency, {}, {} };
	}

	SIRRenderBufferMemoryInfo getMemoryInfo( void ) const noexcept
	{
		return m_MemoryInfo;
	}

	uint64_t getSize( void ) const noexcept
	{
		return m_nSizeBytes;
	}

	uint64_t getOffset( void ) const noexcept
	{
		return m_nOffset;
	}

	bool containsRange( const SIRRenderBufferRange& rRange ) const noexcept
	{
		return rRange.fits( getSize() );
	}

	SIRRenderBufferUsage getUsage( void ) const noexcept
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

	SIRRenderStorageBufferOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

protected:
	// Native map success publishes exactly the requested logical span. On failure no map remains.
	// Unmap reports whether the native mapping was released even when contents became invalid.
	// Native hooks own API-specific alignment, synchronization and recording. No implicit readback.
	static bool areHostViewsDisjoint( SIRRenderMutableByteView dst, SIRRenderByteView src ) noexcept;
	virtual SIRRenderResult mapNative( const SIRRenderBufferRange& rRange, SIRRenderMapFlag eFlags, SIRRenderMutableByteView& rMapping ) noexcept;
	virtual SIRRenderResult unmapNative( bool& bReleased ) noexcept;
	virtual SIRRenderResult flushNative( const SIRRenderBufferRange& rRange ) noexcept;
	virtual SIRRenderResult invalidateNative( const SIRRenderBufferRange& rRange ) noexcept;
	virtual SIRRenderResult getNativeDeviceAddress( uint64_t& nAddress ) const noexcept;
	virtual SIRRenderResult updateNative( SIRRenderTransferContext& rContext, uint64_t nOffset, SIRRenderByteView bytes ) noexcept;
	virtual SIRRenderResult fillNative( SIRRenderTransferContext& rContext, const SIRRenderBufferRange& rRange, uint32_t nPattern ) noexcept;
	virtual SIRRenderResult discardNative( SIRRenderTransferContext& rContext, const SIRRenderBufferRange& rRange ) noexcept;
	virtual SIRRenderResult copyFromNative(
		SIRRenderTransferContext& rContext,
		const SIRRenderStorageBuffer& rSource,
		const SIRRenderBufferCopy& rCopy
	) noexcept;

	struct Allocation
	{
		SIRRenderBufferMemoryInfo memory{};
		SIRRenderStorageBufferOperations eOperations{ SIRRenderStorageBufferOperations::None };
		uint64_t nOffset{};
	};

	SIRRenderStorageBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc, const Allocation& rAllocation ) noexcept
		: SIRRenderResource( pDevice ),
		  m_nSizeBytes( rDesc.nSizeBytes ),
		  m_eUsage( rDesc.eUsage ),
		  m_eCPUAccess( rDesc.eCPUAccess ),
		  m_eUpdateFrequency( rDesc.eUpdateFrequency ),
		  m_MemoryInfo( rAllocation.memory ),
		  m_eOperations( rAllocation.eOperations ),
		  m_nOffset( rAllocation.nOffset )
	{
		if ( !m_nSizeBytes || m_nOffset > UINT64_MAX - m_nSizeBytes ) {
			invalidateMetadata();
		}
	}

private:
	SIRRenderResult validateMappingRange(
		const SIRRenderBufferRange& rRange,
		SIRRenderMapFlag eAccess,
		SIRRenderStorageBufferOperations eOperation
	) const noexcept;
	void clearMapping( void ) noexcept;
	SIRRenderMutableByteView m_Mapping{};
	SIRRenderBufferRange m_MappedRange{};
	SIRRenderMapFlag m_eMapFlags{ SIRRenderMapFlag::None };
	const uint64_t m_nSizeBytes;
	const SIRRenderBufferUsage m_eUsage;
	const SIRRenderCPUAccess m_eCPUAccess;
	const SIRRenderUpdateFrequency m_eUpdateFrequency;
	const SIRRenderBufferMemoryInfo m_MemoryInfo;
	const SIRRenderStorageBufferOperations m_eOperations;
	const uint64_t m_nOffset;
};

#endif // __SIR_RENDER_STORAGE_BUFFER_H__
