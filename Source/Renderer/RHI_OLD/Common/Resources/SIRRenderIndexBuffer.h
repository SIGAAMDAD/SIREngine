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

#ifndef __SIR_SIRRENDERINDEXBUFFER_H__
#define __SIR_SIRRENDERINDEXBUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderStorageBuffer.h"

class SIRRenderIndexBuffer : public SIRRenderStorageBuffer
{
public:
	struct SIRRenderIndexRun
	{
		uint32_t nFirstIndex;
		uint32_t nIndexCount;
	};

	struct SIRRenderIndexConversion
	{
		SIRRenderIndexType eSource;
		SIRRenderIndexType eDestination;
		uint32_t nCount;
		int32_t nBaseVertex;
	};

	static uint32_t getIndexStride( SIRRenderIndexType eType ) noexcept;
	static SIRRenderResult convertIndices( SIRRenderMutableByteView dst, SIRRenderByteView src, const SIRRenderIndexConversion& rConversion ) noexcept;
	static SIRRenderResult splitRestart( SIRRenderByteView src, SIRRenderIndexType eType, uint32_t nRestart, SIRRenderMutableByteView output ) noexcept;
	static SIRRenderResult expandTriangleFan( SIRRenderMutableByteView dst, SIRRenderByteView src, SIRRenderIndexType eType ) noexcept;
	SIRRenderResult getIndexRange( uint64_t nFirstIndex, uint64_t nCount, SIRRenderBufferRange& rRange ) const noexcept;

	SIRRenderIndexType getIndexType( void ) const noexcept
	{
		return m_eIndexType;
	}

	uint32_t getIndexStride( void ) const noexcept
	{
		return m_nIndexStride;
	}

	uint64_t getIndexCount( void ) const noexcept
	{
		return m_nIndexStride ? getSize() / m_nIndexStride : 0;
	}

protected:
	SIRRenderIndexBuffer(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderBufferDesc& rDesc,
		const Allocation& rAllocation,
		SIRRenderIndexType eIndexType
	) noexcept
		: SIRRenderStorageBuffer( pDevice, rDesc, rAllocation ),
		  m_eIndexType( eIndexType ),
		  m_nIndexStride( getIndexStride( eIndexType ) )
	{
		if ( !m_nIndexStride || ( getUsage() & SIRRenderBufferUsage::Index ) == SIRRenderBufferUsage::None ) {
			invalidateMetadata();
			return;
		}
		if ( getSize() % m_nIndexStride || getOffset() % m_nIndexStride ) {
			invalidateMetadata();
		}
	}

private:
	const SIRRenderIndexType m_eIndexType;
	const uint32_t m_nIndexStride;
};

#endif // __SIR_SIRRENDERINDEXBUFFER_H__
