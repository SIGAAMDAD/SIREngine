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

#ifndef __SIRRENDER_RASTER_PIPELINE_H__
#define __SIRRENDER_RASTER_PIPELINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "../Device/SIRRenderForwardDeclarations.h"
#include "SIRRenderPipeline.h"

class SIRRenderRasterPipeline : public SIRRenderPipeline
{
public:
	~SIRRenderRasterPipeline() noexcept override;

	SIRRenderTargetLayout getTargetLayout( void ) const noexcept
	{
		return m_Targets;
	}

	SIRRenderGraphicsState getGraphicsState( void ) const noexcept
	{
		return m_State;
	}

	SIRRenderVertexLayout getVertexLayout( void ) const noexcept
	{
		return m_VertexLayout;
	}

protected:
	struct Configuration
	{
		SIRRenderPipelineKind eKind;
		SIRResourcePtr<SIRRenderBindingLayout> pLayout;
		SIRResourcePtr<SIRRenderShaderProgram> pProgram;
		SIRRenderTargetLayout targets;
		SIRRenderGraphicsState state;
		SIRRenderVertexLayout vertexLayout; // Realized snapshot of the prepared program input; not an independent creation layout.
	};

	SIRRenderRasterPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const Configuration& rConfig ) noexcept;

private:
	SIRRenderTargetLayout m_Targets;
	SIRRenderGraphicsState m_State;
	SIRRenderVertexLayout m_VertexLayout;
	void *m_pMetadata{};
	size_t m_nMetadataBytes{};
};

#endif // __SIRRENDER_RASTER_PIPELINE_H__
