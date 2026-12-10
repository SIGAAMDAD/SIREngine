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

#ifndef __SIR_RENDER_PIPELINE_H__
#define __SIR_RENDER_PIPELINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIRRenderTypes.h"
#include "SIRRenderResource.h"
#include "SIRRenderBuffer.h"

/**
 * @brief An immutable pipeline object that describes a fixed-state representation of a GPU's rendering pipeline that can be
 * bound to a command buffer for rendering at runtime. The resources bound to the pipeline can be changed, however the pipeline's
 * internal state cannot be changed once it has been created for performance reasons.
 */
class SIRRenderPipeline : public SIRRenderResource
{
public:
	virtual ~SIRRenderPipeline() noexcept;

protected:
	explicit SIRRenderPipeline( const SIRSharedPtr<SIRRenderDevice>& pDevice, const SIRRenderPipelineDesc& rDesc ) noexcept;

	using SIRRenderResource::SIRRenderResource;
};

#endif // __SIR_RENDER_PIPELINE_H__
