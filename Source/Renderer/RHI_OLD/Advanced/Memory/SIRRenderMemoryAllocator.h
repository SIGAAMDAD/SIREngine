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

#ifndef __SIRRENDER_MEMORY_ALLOCATOR_H__
#define __SIRRENDER_MEMORY_ALLOCATOR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"

#include "../../Common/Types/SIRRenderAdvancedExtensions.h"
#include "../../Common/Types/SIRRenderOperations.h"

class SIRRenderMemoryAllocator
{
public:
	virtual ~SIRRenderMemoryAllocator() noexcept = default;
	// Report known logical usage; physical budget/commitment may be unknown.
	virtual SIRRenderResult getMemoryBudget( SIRRenderMemoryUsage& rUsage ) const noexcept = 0;
	virtual SIRRenderResult collectCompleted( void ) noexcept = 0;

	// Advertise only implemented optional operations for this object.
	SIRRenderMemoryAllocatorOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

	// Physical aliasing is optional and distinct from non-overlapping logical suballocation.
	// Caller orders both lifetimes and backend requires exact native alias barriers.
	virtual SIRRenderResult createAliasedBuffer(
		const SIRRenderResource& rSource [[maybe_unused]],
		const SIRRenderBufferDesc& rDesc [[maybe_unused]],
		SIRResourcePtr<SIRRenderStorageBuffer>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult createAliasedTexture(
		const SIRRenderResource& rSource [[maybe_unused]],
		const SIRRenderTextureDesc& rDesc [[maybe_unused]],
		SIRResourcePtr<SIRRenderTexture>& pOut [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Queries physical sparse-buffer page requirements, independently of sparse textures or explicit heap allocation.
	virtual SIRRenderResult querySparseBufferRequirements(
		const SIRRenderBufferDesc& rDesc [[maybe_unused]],
		SIRRenderSparseBufferRequirements& rOut [[maybe_unused]]
	) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Queries format/aspect/tile/mip-tail requirements for native sparse textures.
	virtual SIRRenderResult querySparseTextureRequirements(
		const SIRRenderTextureDesc& rDesc [[maybe_unused]],
		SIRRenderSparseTextureRequirements& rOut [[maybe_unused]]
	) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Final tiling/mip-tail facts must be queried on the allocated sparse texture.
	// GL NUM_SPARSE_LEVELS_ARB and D3D12 GetResourceTiling are resource-specific.
	virtual SIRRenderResult querySparseTextureRequirements(
		const SIRRenderTexture& rTexture [[maybe_unused]],
		SIRRenderSparseTextureRequirements& rOut [[maybe_unused]]
	) const noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	uint64_t getLogicalUsedBytes( void ) const noexcept
	{
		return m_nLogicalUsedBytes;
	}

protected:
	explicit SIRRenderMemoryAllocator( SIRRenderMemoryAllocatorOperations eOperations = SIRRenderMemoryAllocatorOperations::None ) noexcept
		: m_eOperations( eOperations )
	{
	}

	// Single allocator writer accounts successful creation and confirmed retirement exactly once.
	bool accountAllocation( uint64_t nBytes ) noexcept
	{
		if ( nBytes > UINT64_MAX - m_nLogicalUsedBytes ) {
			return false;
		}
		m_nLogicalUsedBytes += nBytes;
		return true;
	}

	bool accountRetirement( uint64_t nBytes ) noexcept
	{
		if ( nBytes > m_nLogicalUsedBytes ) {
			return false;
		}
		m_nLogicalUsedBytes -= nBytes;
		return true;
	}
	friend class SIRAdvancedRenderDevice;
	// Single allocation authority behind device factories. No physical heap promise in common.
	virtual SIRRenderResult allocateBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderStorageBuffer>& pOut ) noexcept = 0;
	virtual SIRRenderResult allocateVertexBuffer( const SIRRenderBufferDesc& rDesc, SIRResourcePtr<SIRRenderVertexBuffer>& pOut ) noexcept = 0;
	virtual SIRRenderResult allocateIndexBuffer(
		const SIRRenderBufferDesc& rDesc,
		SIRRenderIndexType eType,
		SIRResourcePtr<SIRRenderIndexBuffer>& pOut
	) noexcept = 0;
	virtual SIRRenderResult allocateTexture( const SIRRenderTextureDesc& rDesc, SIRResourcePtr<SIRRenderTexture>& pOut ) noexcept = 0;

private:
	const SIRRenderMemoryAllocatorOperations m_eOperations;
	uint64_t m_nLogicalUsedBytes{};
};

#endif // __SIRRENDER_MEMORY_ALLOCATOR_H__
