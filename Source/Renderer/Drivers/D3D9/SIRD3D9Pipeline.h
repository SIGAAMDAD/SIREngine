/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_D3D9_PIPELINE_H__
#define __SIR_D3D9_PIPELINE_H__

#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D9Shared.h"
#include <Renderer/RHI/Pipeline/SIRRenderPipeline.h>

class SIRD3D9Pipeline final : public SIRRenderPipeline
{
public:
	explicit SIRD3D9Pipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept;

	void bind( void ) noexcept override;

private:
	Microsoft::WRL::ComPtr<IDirect3DVertexDeclaration9> m_pBindings;
};

#endif // __SIR_D3D9_PIPELINE_H__
