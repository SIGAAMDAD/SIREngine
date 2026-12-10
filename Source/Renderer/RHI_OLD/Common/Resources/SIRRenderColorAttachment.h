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

#ifndef __SIR_SIRRENDERCOLORATTACHMENT_H__
#define __SIR_SIRRENDERCOLORATTACHMENT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderResource.h"
#include "SIRRenderTextureView.h"

struct SIRRenderColorAttachmentInfo
{
	SIRRenderFormat eFormat;
	uint32_t nWidth;
	uint32_t nHeight;
	uint32_t nLayerCount{ 1 };
	SIRRenderSampleDesc samples{};
};

class SIRRenderColorAttachment : public SIRRenderResource
{
public:
	static SIRRenderResult validateDescription( const SIRRenderColorAttachmentInfo& rDesc ) noexcept;
	bool matchesExtent( uint32_t nWidth, uint32_t nHeight, uint32_t nLayers, const SIRRenderSampleDesc& rSamples ) const noexcept;
	SIRRenderResult validateView( const SIRRenderTextureView& rView, const SIRRenderTexture& rTexture ) const noexcept;

	SIRRenderFormat getFormat( void ) const noexcept
	{
		return m_Description.eFormat;
	}

	uint32_t getWidth( void ) const noexcept
	{
		return m_Description.nWidth;
	}

	uint32_t getHeight( void ) const noexcept
	{
		return m_Description.nHeight;
	}

	uint32_t getLayerCount( void ) const noexcept
	{
		return m_Description.nLayerCount;
	}

	SIRRenderSampleDesc getSamples( void ) const noexcept
	{
		return m_Description.samples;
	}

	const SIRRenderColorAttachmentInfo& getDescription( void ) const noexcept
	{
		return m_Description;
	}

	const SIRResourcePtr<SIRRenderTextureView>& getView( void ) const noexcept
	{
		return m_pView;
	}

protected:
	SIRRenderColorAttachment(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRRenderColorAttachmentInfo& rDesc,
		const SIRResourcePtr<SIRRenderTextureView>& pView = {}
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_Description( rDesc ),
		  m_pView( pView )
	{
		if ( validateDescription( rDesc ) != SIRRenderResult::Success ) {
			invalidateMetadata();
		}
	}

private:
	const SIRRenderColorAttachmentInfo m_Description;
	const SIRResourcePtr<SIRRenderTextureView> m_pView;
};

#endif // __SIR_SIRRENDERCOLORATTACHMENT_H__
