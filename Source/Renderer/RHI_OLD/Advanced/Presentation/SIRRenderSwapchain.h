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

#ifndef __SIRRENDER_SWAPCHAIN_H__
#define __SIRRENDER_SWAPCHAIN_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "SIRRenderPresentation.h"
#include "../../Common/Resources/SIRRenderFramebuffer.h"

#include "../../Common/Types/SIRRenderOperations.h"
#include "../Commands/SIRRenderQueue.h"

class SIRRenderSwapchain : public SIRRenderPresentation
{
public:
	// Acquired drawable token. OpenGL may wrap the current default framebuffer; this
	// does not make it an enumerable, shader-readable native swapchain image.
	struct AcquiredImage
	{
		SIRResourcePtr<SIRRenderSwapchain> pOwner;
		SIRResourcePtr<SIRRenderFramebuffer> pFramebuffer;
		uint64_t nAcquisition;
		SIRRenderDeviceIdentity deviceIdentity;
	};

	// Some native swapchains support only one acquisition mode. An unsupported mode has no side effects.
	virtual SIRRenderResult acquireImage( uint64_t nTimeoutNanoseconds [[maybe_unused]], AcquiredImage& rImage [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult presentAcquired( const AcquiredImage& rImage [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Advertise only implemented optional operations for this object.
	SIRRenderSwapchainOperations getOperations( void ) const noexcept
	{
		return m_eOperations;
	}

	// Required for Advanced presentation. Readiness is either a real pending GPU
	// dependency or a token already satisfied by drawable availability. Present consumes
	// its waits and the acquisition exactly once. No CPU wait for ordinary GPU dependencies.
	virtual SIRRenderResult acquireImageAsync(
		uint64_t nTimeoutNanoseconds [[maybe_unused]],
		SIRRenderSwapchain::AcquiredImage& rImage [[maybe_unused]],
		SIRRenderBinaryPoint& rReady [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	virtual SIRRenderResult presentAcquiredAsync(
		const SIRRenderSwapchain::AcquiredImage& rImage [[maybe_unused]],
		SIRSpan<const SIRRenderBinaryPoint> waits [[maybe_unused]]
	) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

	// Releases an acquired image without presentation only where the native lifecycle can preserve that contract.
	virtual SIRRenderResult abandon( const SIRRenderSwapchain::AcquiredImage& rImage [[maybe_unused]] ) noexcept
	{
		return SIRRenderResult::Unsupported;
	}

protected:
	SIRRenderSwapchain(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		const SIRResourcePtr<SIRRenderSurface>& pSurface,
		const SIRRenderPresentationDesc& rDesc,
		SIRRenderSwapchainOperations eOperations = SIRRenderSwapchainOperations::None
	) noexcept
		: SIRRenderPresentation( pDevice, pSurface, rDesc ),
		  m_eOperations( eOperations )
	{
	}

private:
	const SIRRenderSwapchainOperations m_eOperations;
};

#endif // __SIRRENDER_SWAPCHAIN_H__
