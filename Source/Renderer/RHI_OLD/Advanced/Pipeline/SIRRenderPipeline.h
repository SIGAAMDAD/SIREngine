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

#ifndef __SIRRENDER_PIPELINE_H__
#define __SIRRENDER_PIPELINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "../../Common/Resources/SIRRenderResource.h"
#include "../../Common/Pipeline/SIRRenderShaderProgram.h"

class SIRRenderPipeline : public SIRRenderResource
{
public:
	SIRRenderPipelineKind getKind( void ) const noexcept
	{
		return m_eKind;
	}

	const SIRResourcePtr<SIRRenderBindingLayout>& getBindingLayout( void ) const noexcept
	{
		return m_pLayout;
	}

	const SIRResourcePtr<SIRRenderShaderProgram>& getProgram( void ) const noexcept
	{
		return m_pProgram;
	}

protected:
	SIRRenderPipeline(
		const SIRSharedPtr<SIRRenderDevice>& pDevice,
		SIRRenderPipelineKind eKind,
		const SIRResourcePtr<SIRRenderBindingLayout>& pLayout,
		const SIRResourcePtr<SIRRenderShaderProgram>& pProgram = {}
	) noexcept
		: SIRRenderResource( pDevice ),
		  m_eKind( eKind ),
		  m_pLayout( pLayout ),
		  m_pProgram( pProgram )
	{
	}

private:
	const SIRRenderPipelineKind m_eKind;
	const SIRResourcePtr<SIRRenderBindingLayout> m_pLayout;
	const SIRResourcePtr<SIRRenderShaderProgram> m_pProgram;
};

#endif // __SIRRENDER_PIPELINE_H__
