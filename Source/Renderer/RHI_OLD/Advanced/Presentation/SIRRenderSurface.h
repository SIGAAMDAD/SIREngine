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

#ifndef __SIRRENDER_SURFACE_H__
#define __SIRRENDER_SURFACE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"

class SIRRenderSurface : public SIRRenderResource
{
public:
	SIRRenderPresentationSupport getSupport( void ) const noexcept
	{
		return m_Support;
	}

protected:
	SIRRenderSurface( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPresentationSupport& rSupport ) noexcept
		: SIRRenderResource( pDevice ),
		  m_Support( rSupport )
	{
	}

	void updateSupport( const SIRRenderPresentationSupport& rSupport ) noexcept
	{
		m_Support = rSupport;
	}

private:
	SIRRenderPresentationSupport m_Support;
};

#endif // __SIRRENDER_SURFACE_H__
