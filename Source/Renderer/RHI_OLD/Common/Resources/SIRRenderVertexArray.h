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

#ifndef __SIR_RENDER_VERTEX_ARRAY_H__
#define __SIR_RENDER_VERTEX_ARRAY_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include <Core/Containers/Sequences/SIRVector.h>

class SIRRenderVertexArray : public SIRRenderResource
{
public:
	static SIRRenderResult validateLayout( const SIRRenderVertexLayout& rLayout ) noexcept;
	const SIRRenderVertexBinding *findBinding( uint32_t nBinding ) const noexcept;
	const SIRRenderVertexAttribute *findAttribute( uint32_t nLocation ) const noexcept;
	bool matchesLayout( const SIRRenderVertexLayout& rLayout ) const noexcept;
	// Whole-record byte envelope relative to the stream start, not a native vertex-buffer address.
	SIRRenderResult getStreamRange( uint32_t nBinding, uint64_t nFirstElement, uint64_t nElementCount, SIRRenderBufferRange& rRange ) const noexcept;
	SIRRenderResult validateStream(
		uint32_t nBinding,
		const SIRRenderStorageBuffer& rBuffer,
		uint64_t nOffsetBytes,
		const SIRRenderBufferRange& rStreamRange
	) const noexcept;

	SIRRenderVertexLayout getLayout( void ) const noexcept
	{
		return { { m_Bindings.data(), m_Bindings.size() }, { m_Attributes.data(), m_Attributes.size() } };
	}

protected:
	SIRRenderVertexArray( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderVertexLayout& rLayout ) noexcept;

private:
	SIRVector<SIRRenderVertexBinding> m_Bindings;
	SIRVector<SIRRenderVertexAttribute> m_Attributes;
};

#endif // __SIR_RENDER_VERTEX_ARRAY_H__
