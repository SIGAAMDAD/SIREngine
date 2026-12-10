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

#ifndef __SIR_RENDER_STORAGE_BUFFER_VIEW_H__
#define __SIR_RENDER_STORAGE_BUFFER_VIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include "SIRRenderResource.h"
#include "../Types/SIRRenderPipelineTypes.h"

class SIRRenderStorageBufferView : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderBufferViewDesc& rDesc ) noexcept;
	SIRRenderResult validateAgainst( const SIRRenderStorageBuffer& rBuffer ) const noexcept;
	SIRRenderResult getElementStride( uint32_t& nStride ) const noexcept;
	SIRRenderResult getElementCount( uint64_t& nCount ) const noexcept;
	SIRRenderResult getElementRange( uint64_t nFirst, uint64_t nCount, SIRRenderBufferRange& rRange ) const noexcept;
	SIRRenderResult getAllocationRange( const SIRRenderStorageBuffer& rBuffer, SIRRenderBufferRange& rRange ) const noexcept;

	bool hasCounter( void ) const noexcept
	{
		return m_Description.eCounterMode != SIRRenderBufferCounterMode::None;
	}

	const SIRResourcePtr<SIRRenderStorageBuffer>& getBuffer( void ) const noexcept
	{
		return m_pResource;
	}

	SIRRenderBufferViewDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

protected:
	SIRRenderStorageBufferView(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRResourcePtr<SIRRenderStorageBuffer>& pResource,
		const SIRRenderBufferViewDesc& rDesc
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_pResource( pResource ),
		  m_Description( rDesc )
	{
		if ( validateDescription( rDesc ) != SIRRenderResult::Success ) {
			invalidateMetadata();
		}
	}

private:
	const SIRResourcePtr<SIRRenderStorageBuffer> m_pResource;
	SIRRenderBufferViewDesc m_Description;
};

#endif // __SIR_RENDER_STORAGE_BUFFER_VIEW_H__
