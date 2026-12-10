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

#include <Renderer/RHI/SIRRenderRenderPass.h>
#include <Renderer/RHI/SIRRenderCommandContext.h>
#include <Renderer/Shared/SIRRenderPassValidation.h>

SIRRenderResult SIRRenderRenderPass::begin(
	SIRRenderCommandContext& rContext,
	const SIRRenderRenderPassDesc& rDescription,
	SIRSpan<SIRResourceLease> attachmentLeases
) const noexcept
{
	const SIRRenderResult eValidation = SIRRenderValidatePassBegin( rContext, *this );
	if ( eValidation != SIRRenderResult::Success ) {
		return eValidation;
	}

	const SIRRenderResult eResult = beginNative( rContext, rDescription, attachmentLeases );
	if ( eResult == SIRRenderResult::Success ) {
		rContext.m_pActiveRenderPass = this;
	}
	return eResult;
}

SIRRenderResult SIRRenderRenderPass::end( SIRRenderCommandContext& rContext ) const noexcept
{
	const SIRRenderResult eValidation = SIRRenderValidatePassEnd( rContext, *this );
	if ( eValidation != SIRRenderResult::Success ) {
		return eValidation;
	}

	const SIRRenderResult eResult = endNative( rContext );
	if ( eResult == SIRRenderResult::Success ) {
		rContext.clearActiveRenderPass();
	}
	return eResult;
}
