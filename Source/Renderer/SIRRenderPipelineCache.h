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

#ifndef __SIR_RENDER_PIPELINE_CACHE_H__
#define __SIR_RENDER_PIPELINE_CACHE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "RHI/SIRRenderBuffer.h"
#include "RHI/SIRRenderRenderPass.h"
#include "RHI/SIRRenderRenderPassAttachment.h"

/**
 * A method of caching shared pipeline resources for reuse and temporary aliasing.
 */
class SIRRenderPipelineCache
{
public:
	explicit SIRRenderPipelineCache( void ) noexcept;
	SIRRenderPipelineCache( const SIRRenderPipelineCache& ) noexcept = delete;
	SIRRenderPipelineCache( SIRRenderPipelineCache&& ) noexcept = delete;
	~SIRRenderPipelineCache() noexcept;

	SIRRenderPipelineCache& operator=( const SIRRenderPipelineCache& ) noexcept = delete;
	SIRRenderPipelineCache& operator=( SIRRenderPipelineCache&& ) noexcept = delete;

private:
	SIRHashMap
};

#endif // __SIR_RENDER_PIPELINE_CACHE_H__
