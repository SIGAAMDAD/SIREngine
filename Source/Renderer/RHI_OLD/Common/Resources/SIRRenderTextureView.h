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

#ifndef __SIR_RENDER_TEXTURE_VIEW_H__
#define __SIR_RENDER_TEXTURE_VIEW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../SIRRenderForwardDeclarations.h"
#include "SIRRenderTexture.h"
#include "../Types/SIRRenderCommonExtensions.h"

class SIRRenderTextureView : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderTextureViewDesc& rDesc ) noexcept;
	SIRRenderResult validateAgainst( const SIRRenderTexture& rTexture ) const noexcept;
	SIRRenderFormat getEffectiveFormat( const SIRRenderTexture& rTexture ) const noexcept;
	SIRRenderResult getExtent( const SIRRenderTexture& rTexture, uint32_t nRelativeMip, SIRRenderTextureExtent& rExtent ) const noexcept;
	SIRRenderResult translateRange( const SIRRenderSubresourceRange& rRelative, SIRRenderSubresourceRange& rAbsolute ) const noexcept;

	const SIRResourcePtr<SIRRenderTexture>& getTexture( void ) const noexcept
	{
		return m_pResource;
	}

	SIRRenderTextureViewDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

protected:
	SIRRenderTextureView(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRResourcePtr<SIRRenderTexture>& pResource,
		const SIRRenderTextureViewDesc& rDesc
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
	const SIRResourcePtr<SIRRenderTexture> m_pResource;
	SIRRenderTextureViewDesc m_Description;
};

#endif // __SIR_RENDER_TEXTURE_VIEW_H__
