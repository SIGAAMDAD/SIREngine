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

#ifndef __SIRRENDER_PRESENTATION_H__
#define __SIRRENDER_PRESENTATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"

class SIRRenderPresentation : public SIRRenderResource
{
public:
	// Logical drawable selection; GL/D3D7 need no invented image index. Vulkan may acquire+wait
	// for this portable path; explicit queue users should use the specialized swapchain operations.
	virtual SIRRenderResult beginFrame( SIRResourcePtr<SIRRenderFramebuffer>& pTarget ) noexcept = 0;
	// Caller has ordered all writes and established actual completion/queue dependencies.
	virtual SIRRenderResult presentFrame( void ) noexcept = 0;
	// Reconfigure against the actual drawable; does not require changing the OS window size.
	virtual SIRRenderResult resize( const SIRRenderPresentationDesc& rDesc ) noexcept = 0;

	const SIRResourcePtr<SIRRenderSurface>& getSurface( void ) const noexcept
	{
		return m_pSurface;
	}

	SIRRenderPresentationDesc getDescription( void ) const noexcept
	{
		return m_Description;
	}

protected:
	SIRRenderPresentation(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRResourcePtr<SIRRenderSurface>& pSurface,
		const SIRRenderPresentationDesc& rDesc
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_pSurface( pSurface ),
		  m_Description( rDesc )
	{
		updateDescription( rDesc );
	}

	// Publish realized (not requested) dimensions after successful native resize.
	void updateDescription( const SIRRenderPresentationDesc& rDesc ) noexcept
	{
		m_Description = rDesc;
		m_Description.extensions = {};
	}

private:
	const SIRResourcePtr<SIRRenderSurface> m_pSurface;
	SIRRenderPresentationDesc m_Description;
};

#endif // __SIRRENDER_PRESENTATION_H__
