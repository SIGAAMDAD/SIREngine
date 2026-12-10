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

#ifndef __SIR_RENDER_VERTEX_BUFFER_H__
#define __SIR_RENDER_VERTEX_BUFFER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderStorageBuffer.h"

class SIRRenderVertexBuffer : public SIRRenderStorageBuffer
{
public:
	SIRRenderResult getVertexRange( uint64_t nFirstVertex, uint64_t nVertexCount, uint32_t nStride, SIRRenderBufferRange& rRange ) const noexcept;

protected:
	SIRRenderVertexBuffer( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderBufferDesc& rDesc, const Allocation& rAllocation ) noexcept
		: SIRRenderStorageBuffer( pDevice, rDesc, rAllocation )
	{
		if ( ( getUsage() & SIRRenderBufferUsage::Vertex ) == SIRRenderBufferUsage::None ) {
			invalidateMetadata();
		}
	}
};

#endif // __SIR_RENDER_VERTEX_BUFFER_H__
