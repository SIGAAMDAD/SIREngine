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

#include <Core/VFS/Mounts/SIRVFSOverlayResolver.h>

SIRVFSOverlayResolver::SIRVFSOverlayResolver( SIRVFSMountTable& table ) noexcept
	: m_Table( table )
{
}

SIRVFSOverlayResolver::~SIRVFSOverlayResolver( void ) noexcept
{
}

SIRVFSResult SIRVFSOverlayResolver::resolveRead( const SIRVFSPath& path, const SIRResolveRequest& rRequest, SIRVFSMountCandidate *pWinner ) noexcept
{
	if ( rRequest.pfnProbe == nullptr || pWinner == nullptr ) {
		return SIRVFSResult::VfsInvalidArgument;
	}

	// Acquire a generation-pinned mount view under one lock. Backend metadata
	// callbacks run outside that lock, including reentrant mount operations.
	SIRVFSCandidateList candidates = rRequest.Workspace;
	const SIRVFSResult eAcquire = m_Table.acquireCandidates( path, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ), &candidates );
	if ( eAcquire != SIRVFSResult::VfsOk ) {
		return eAcquire;
	}

	uint32_t nWinner = candidates.nCount;
	SIRVFSResult eResult = SIRVFSResult::VfsNotFound;
	for ( uint32_t i = 0; i < candidates.nCount; ++i ) {
		const SIRVFSMountCandidate& candidate = candidates.szCandidates[i];
		const SIRVFSProbeResult eProbe = rRequest.pfnProbe( &candidate.descriptor, &path, rRequest.pContext );
		if ( eProbe == SIRVFSProbeResult::VfsProbeMissing ) {
			continue;
		}
		if ( eProbe == SIRVFSProbeResult::VfsProbePresent ) {
			nWinner = i;
			eResult = SIRVFSResult::VfsOk;
		} else if ( eProbe == SIRVFSProbeResult::VfsProbeForbidden ) {
			eResult = SIRVFSResult::VfsForbidden;
		} else {
			eResult = SIRVFSResult::VfsIoError;
		}
		break;
	}

	// Retain exactly one lease, even when the winning mount is retired by a
	// callback before resolution returns. All other leases are released here.
	for ( uint32_t i = 0; i < candidates.nCount; ++i ) {
		if ( i != nWinner ) {
			static_cast<void>( m_Table.release( candidates.szCandidates[i].lease ) );
		}
	}
	if ( eResult == SIRVFSResult::VfsOk ) {
		*pWinner = candidates.szCandidates[nWinner];
	}
	return eResult;
}
