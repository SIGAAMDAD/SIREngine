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

#include "SIRRenderTransferContext.h"

bool SIRRenderTransferContext::acceptsResource( const SIRRenderResource& rResource ) const noexcept
{
	return validatePeer( rResource ) == SIRRenderResult::Success;
}

SIRRenderResult SIRRenderTransferContext::checkTransfer( const SIRRenderResource& rResource, SIRRenderCommandOp eOperation ) const noexcept
{
	const SIRRenderResult ePeer = validatePeer( rResource );
	if ( ePeer != SIRRenderResult::Success ) {
		return ePeer;
	}
	if ( !m_bCanIssue || !isTransferScopeAvailable() ) {
		return SIRRenderResult::InvalidState;
	}
	return supportsTransfer( eOperation ) ? SIRRenderResult::Success : SIRRenderResult::Unsupported;
}
