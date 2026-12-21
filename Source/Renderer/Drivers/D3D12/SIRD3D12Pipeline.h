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

#ifndef __SIR_D3D12_PIPELINE_H__
#define __SIR_D3D12_PIPELINE_H__

#include "Renderer/RHI/SIRRenderPipeline.h"
#include <Core/SIRPCH.h>

#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif

#include "SIRD3D12Shared.h"
#include <Renderer/RHI/SIRRenderPipeline.h>

class SIRD3D12Pipeline final : public SIRRenderPipeline
{
public:
	explicit SIRD3D12Pipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept;

private:
	Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pPipelineState;
};

#endif // __SIR_D3D12_PIPELINE_H__
