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

#include <Core/VFS/SIRVFSOverlayResolver.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct SIRVFSTestProbeContext
{
	SIRVFSMountTable *pTable;
	SIRVFSMountHandle retiredHandle;
	uint64_t nPresentSource;
	uint64_t nBlockedSource;
	uint64_t nFaultedSource;
	uint32_t nProbeCalls;
	bool bRetireInProbe;
};
static void sirVFSTestRequire( bool bCondition, const char *pszMessage )
{
	if ( !bCondition ) {
		fprintf( stderr, "VFS overlay test failed: %s\n", pszMessage );
		abort();
	}
}

static SIRVFSPathData sirVFSTestPath( const char *pszText )
{
	SIRVFSPathData result = {};
	sirVFSTestRequire( SIRVFSPath::normalize( pszText, ( uint32_t )strlen( pszText ), &result ) == VfsPathOk, "path" );
	return result;
}

static SIRVFSMountDescriptor sirVFSTestMount( uint64_t nSourceId, int32_t iPriority )
{
	SIRVFSMountDescriptor result = {};
	strcpy( result.szNamespace, "game" );
	result.nSourceId = nSourceId;
	result.nSourceRevision = 1;
	result.iPriority = iPriority;
	result.nAllowedOps = VfsAccessRead;
	result.eKind = VfsBackendMemory;
	result.bTrusted = true;
	return result;
}

static sirVFSProbeResult_t sirVFSTestProbe( const SIRVFSMountDescriptor *pDescriptor, const SIRVFSPathData *pPath, void *pContext ) noexcept
{
	SIRVFSTestProbeContext *pState = ( SIRVFSTestProbeContext * )pContext;
	++pState->nProbeCalls;
	if ( pState->bRetireInProbe && pDescriptor->nSourceId == pState->nPresentSource ) {
		if ( pState->pTable->unmount( pState->retiredHandle ) != VfsOk ) {
			return VfsProbeError;
		}
	}
	if ( pPath->nLength == 0 ) {
		return VfsProbeError;
	}
	if ( pDescriptor->nSourceId == pState->nBlockedSource ) {
		return VfsProbeForbidden;
	}
	if ( pDescriptor->nSourceId == pState->nFaultedSource ) {
		return VfsProbeError;
	}
	if ( pDescriptor->nSourceId == pState->nPresentSource ) {
		return VfsProbePresent;
	}
	return VfsProbeMissing;
}

int main( void )
{
	SIRVFSMountTable table( 3, 4 );
	SIRVFSOverlayResolver resolver( table );
	SIRVFSMountHandle low = {}, high = {}, middle = {};
	SIRVFSMountDescriptor descriptor = sirVFSTestMount( 10, 0 );
	sirVFSTestRequire( table.mount( descriptor, &low ) == VfsOk, "low mount" );
	descriptor = sirVFSTestMount( 20, 10 );
	sirVFSTestRequire( table.mount( descriptor, &high ) == VfsOk, "high mount" );
	descriptor = sirVFSTestMount( 30, 5 );
	sirVFSTestRequire( table.mount( descriptor, &middle ) == VfsOk, "middle mount" );

	const SIRVFSPathData path = sirVFSTestPath( "game:/asset" );
	SIRVFSTestProbeContext probe = {};
	probe.nPresentSource = 30;
	SIRVFSMountCandidate winner = {};
	winner.descriptor.nSourceId = 999;
	sirVFSTestRequire( resolver.resolveRead( path, nullptr, &probe, &winner ) == VfsInvalidArgument, "null callback" );
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, nullptr ) == VfsInvalidArgument, "null result" );
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, &winner ) == VfsOk, "overlay resolution" );
	sirVFSTestRequire( winner.descriptor.nSourceId == 30 && probe.nProbeCalls == 2, "priority, absent top fallback" );
	sirVFSTestRequire( table.release( winner.lease ) == VfsOk, "winner lease" );
	sirVFSTestRequire( table.release( winner.lease ) == VfsStaleHandle, "winner released once" );

	probe.nProbeCalls = 0;
	probe.nBlockedSource = 20;
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, &winner ) == VfsForbidden, "denied top is terminal" );
	sirVFSTestRequire( probe.nProbeCalls == 1 && winner.descriptor.nSourceId == 30, "denied does not overwrite output" );
	probe.nBlockedSource = 0;
	probe.nFaultedSource = 20;
	probe.nProbeCalls = 0;
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, &winner ) == VfsIoError, "failed top is terminal" );
	sirVFSTestRequire( probe.nProbeCalls == 1, "failed top does not fall through" );

	probe.nFaultedSource = 0;
	probe.nPresentSource = 0;
	probe.nProbeCalls = 0;
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, &winner ) == VfsNotFound, "all absent" );
	sirVFSTestRequire( probe.nProbeCalls == 3, "all entries probed" );
	// A leaked probe candidate would make four concurrent leases impossible.
	SIRVFSCandidateList all = {};
	sirVFSTestRequire( table.acquireCandidates( path, VfsAccessRead, &all ) == VfsOk && all.nCount == 3,
	                   "no leaked leases after fault/miss" );
	for ( uint32_t i = 0; i < all.nCount; ++i ) {
		sirVFSTestRequire( table.release( all.szCandidates[i].lease ) == VfsOk, "release candidate" );
	}

	probe.nPresentSource = 20;
	probe.bRetireInProbe = true;
	probe.pTable = &table;
	probe.retiredHandle = high;
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, &winner ) == VfsOk, "reentrant retirement from callback" );
	sirVFSTestRequire( winner.descriptor.nSourceId == 20, "retired mount is still the pinned winner" );
	sirVFSTestRequire( table.unmount( high ) == VfsStaleHandle, "retired handle invisible" );
	sirVFSTestRequire( table.release( winner.lease ) == VfsOk, "pinned retired source released" );
	probe.bRetireInProbe = false;
	probe.nPresentSource = 10;
	sirVFSTestRequire( resolver.resolveRead( path, sirVFSTestProbe, &probe, &winner ) == VfsOk && winner.descriptor.nSourceId == 10,
	                   "next lookup skips retired mount" );
	sirVFSTestRequire( table.release( winner.lease ) == VfsOk, "last winner release" );

	const SIRVFSPathData invalid = sirVFSTestPath( "mods:/asset" );
	sirVFSTestRequire( resolver.resolveRead( invalid, sirVFSTestProbe, &probe, &winner ) == VfsNotFound, "namespaces are isolated" );
	sirVFSTestRequire( table.unmount( low ) == VfsOk, "low unmount" );
	sirVFSTestRequire( table.unmount( middle ) == VfsOk, "middle unmount" );
	return 0;
}
