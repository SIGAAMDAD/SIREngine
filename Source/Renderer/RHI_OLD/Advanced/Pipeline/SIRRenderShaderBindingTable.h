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

#ifndef __SIRRENDER_SHADER_BINDING_TABLE_H__
#define __SIRRENDER_SHADER_BINDING_TABLE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../Types/SIRAdvancedRenderTypes.h"

class SIRRenderShaderBindingTable : public SIRRenderResource
{
public:
	// The table is constructed for, and retains, this exact compatible pipeline.
	const SIRResourcePtr<SIRRenderPipeline>& getPipeline( void ) const noexcept
	{
		return m_pPipeline;
	}

protected:
	SIRRenderShaderBindingTable( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRResourcePtr<SIRRenderPipeline>& pPipeline ) noexcept
		: SIRRenderResource( pDevice ),
		  m_pPipeline( pPipeline )
	{
	}

private:
	const SIRResourcePtr<SIRRenderPipeline> m_pPipeline;
};

#endif // __SIRRENDER_SHADER_BINDING_TABLE_H__
