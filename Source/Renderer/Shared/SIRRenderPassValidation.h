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

#ifndef __SIR_RENDER_PASS_VALIDATION_H__
#define __SIR_RENDER_PASS_VALIDATION_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Renderer/RHI/SIRRenderCommandContext.h>
#include <Renderer/RHI/SIRRenderRenderPass.h>

// Read-only prechecks; the native driver still validates exact attachment access,
// resource leases, queue capability and native render-pass configuration.
[[nodiscard]] inline SIRRenderResult SIRRenderValidatePassBegin( const SIRRenderCommandContext& rContext, const SIRRenderRenderPass& rPass ) noexcept
{
	if ( !rContext.acceptsResource( rPass ) ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( !rContext.canIssueCommands() || rContext.hasActiveRenderPass() ) {
		return SIRRenderResult::Busy;
	}
	return SIRRenderResult::Success;
}

[[nodiscard]] inline SIRRenderResult SIRRenderValidatePassEnd( const SIRRenderCommandContext& rContext, const SIRRenderRenderPass& rPass ) noexcept
{
	if ( !rContext.acceptsResource( rPass ) ) {
		return SIRRenderResult::InvalidResource;
	}
	if ( !rContext.canIssueCommands() || !rContext.isActiveRenderPass( rPass ) ) {
		return SIRRenderResult::InvalidArgument;
	}
	return SIRRenderResult::Success;
}

#endif // __SIR_RENDER_PASS_VALIDATION_H__
