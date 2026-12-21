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

#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourceLease.h>

SIRResourceLease::SIRResourceLease( SIRResourceGraph& rGraph, SIRResourceHandle handle, const void *pType, Access eAccess, SIRResourceGraph::Failure *pFailure ) noexcept
{
	if ( pFailure ) {
		*pFailure = SIRResourceGraph::Failure::None;
	}
	const uint32_t nAccess = accessBits( eAccess );
	if ( !nAccess ) {
		SIRResourceGraph::setFailure( pFailure, SIRResourceGraph::Failure::InvalidArgument );
		return;
	}
	void *pAddress = rGraph.acquireAccess( handle, pType, nAccess, pFailure );
	if ( pAddress ) {
		m_pGraph = &rGraph;
		m_handle = handle;
		m_pAddress = pAddress;
		m_nAccess = nAccess;
	}
}
