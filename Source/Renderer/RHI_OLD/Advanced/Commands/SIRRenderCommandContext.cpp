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

#include "SIRRenderCommandContext.h"
#include "../Device/SIRAdvancedRenderDevice.h"

SIRRenderResult SIRRenderCommandContext::drawBatch( SIRSpan<const SIRRenderDrawArguments> draws ) noexcept
{
	for ( size_t i = 0; i < draws.getSize(); ++i ) {
		const SIRRenderResult eResult = draw( draws[i] );
		if ( eResult != SIRRenderResult::Success ) {
			return eResult;
		}
	}
	return SIRRenderResult::Success;
}

SIRRenderResult SIRRenderCommandContext::drawIndexedBatch( SIRSpan<const SIRRenderDrawIndexedArguments> draws ) noexcept
{
	for ( size_t i = 0; i < draws.getSize(); ++i ) {
		const SIRRenderResult eResult = drawIndexed( draws[i] );
		if ( eResult != SIRRenderResult::Success ) {
			return eResult;
		}
	}
	return SIRRenderResult::Success;
}

SIRRenderCommandSupport SIRRenderCommandContext::getSupport( SIRRenderCommandOp eOperation ) const noexcept
{
	if ( !isValid() ) {
		return {};
	}
	if ( getDevice()->getEra() != SIRPipelineEra::Advanced ) {
		return {};
	}
	return getDevice<SIRAdvancedRenderDevice>().getCommandSupport( m_nProfile, eOperation );
}

bool SIRRenderCommandContext::supportsTransfer( SIRRenderCommandOp eOperation ) const noexcept
{
	return getSupport( eOperation ).eAvailability != SIRRenderCommandAvailability::Unsupported;
}
