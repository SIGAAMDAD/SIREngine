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

#include <Core/VFS/SIRVFSMountTable.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void sirVFSRequire( bool bCondition, const char *pszMessage )
{
	if ( !bCondition ) {
		fprintf( stderr, "VFS mount test failed: %s\n", pszMessage );
		abort();
	}
}

static SIRVFSPathData sirVFSTestPath( const char *pszPath )
{
	SIRVFSPathData path = {};
	sirVFSRequire( SIRVFSPath::normalize( pszPath, ( uint32_t )strlen( pszPath ), &path ) == VfsPathOk, "normalize setup path" );
	return path;
}

static SIRVFSMountDescriptor sirVFSTestMount( const char *pszNamespace, uint64_t nSourceId, int32_t iPriority, uint32_t nAllowedOps )
{
	SIRVFSMountDescriptor descriptor = {};
	strcpy( descriptor.szNamespace, pszNamespace );
	descriptor.nSourceId = nSourceId;
	descriptor.nSourceRevision = 7;
	descriptor.iPriority = iPriority;
	descriptor.nAllowedOps = nAllowedOps;
	descriptor.bTrusted = true;
	descriptor.eKind = VfsBackendDirectory;
	return descriptor;
}

static void sirVFSTestOrderingAndRetirement( void )
{
	SIRVFSMountTable table( 3, 8 );
	SIRVFSMountHandle base = {}, patch = {}, tie = {}, newer = {};
	SIRVFSMountDescriptor descriptor = sirVFSTestMount( "GAME", 11, 0, VfsAccessRead );
	const uint64_t nInitialRevision = table.getRevision();
	sirVFSRequire( table.mount( descriptor, &base ) == VfsOk, "base mount" );
	descriptor = sirVFSTestMount( "game", 22, 10, VfsAccessRead );
	sirVFSRequire( table.mount( descriptor, &patch ) == VfsOk, "patch mount" );
	descriptor.nSourceId = 33;
	sirVFSRequire( table.mount( descriptor, &tie ) == VfsOk, "equal-priority mount" );
	sirVFSRequire( table.getRevision() == nInitialRevision + 3, "mount revisions" );
	const SIRVFSPathData path = sirVFSTestPath( "game:/content/mesh" );
	SIRVFSCandidateList found = {};
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &found ) == VfsOk, "read candidates" );
	sirVFSRequire( found.nCount == 3 && found.nRevision == table.getRevision(), "read count and snapshot revision" );
	sirVFSRequire( found.szCandidates[0].descriptor.nSourceId == 22 && found.szCandidates[1].descriptor.nSourceId == 33 &&
	                   found.szCandidates[2].descriptor.nSourceId == 11,
	               "priority descending, oldest tie first" );
	sirVFSRequire( strcmp( found.szCandidates[2].descriptor.szNamespace, "game" ) == 0, "namespace canonicalized" );
	sirVFSRequire( table.unmount( patch ) == VfsOk, "retire active leased mount" );
	sirVFSRequire( table.unmount( patch ) == VfsStaleHandle, "double unmount rejected" );
	sirVFSRequire( table.getRevision() == nInitialRevision + 4, "retirement publishes revision" );
	descriptor.nSourceId = 44;
	sirVFSRequire( table.mount( descriptor, &newer ) == VfsNoCapacity, "leased retired slot not recycled" );
	SIRVFSCandidateList current = {};
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &current ) == VfsOk && current.nCount == 2,
	               "retired mount invisible to new opens" );
	for ( uint32_t i = 0; i < current.nCount; ++i ) {
		sirVFSRequire( table.release( current.szCandidates[i].lease ) == VfsOk, "release current candidate" );
	}
	const SIRVFSMountLease retained = found.szCandidates[0].lease;
	sirVFSRequire( table.release( found.szCandidates[0].lease ) == VfsOk, "release retired lease" );
	sirVFSRequire( table.release( retained ) == VfsStaleHandle, "double release rejected" );
	sirVFSRequire( table.mount( descriptor, &newer ) == VfsOk, "retired slot recyclable after last pin" );
	sirVFSRequire( newer.nSlot == patch.nSlot && newer.nGeneration != patch.nGeneration, "generation increments on reuse" );
	sirVFSRequire( table.unmount( patch ) == VfsStaleHandle, "stale generation cannot unmount new mount" );
	sirVFSRequire( table.release( found.szCandidates[1].lease ) == VfsOk, "release tied mount" );
	sirVFSRequire( table.release( found.szCandidates[2].lease ) == VfsOk, "release base mount" );
	sirVFSRequire( table.unmount( newer ) == VfsOk, "new mount cleanup" );
	sirVFSRequire( table.unmount( tie ) == VfsOk, "tie cleanup" );
	sirVFSRequire( table.unmount( base ) == VfsOk, "base cleanup" );
}

static void sirVFSTestPermissionsAndAtomicity( void )
{
	SIRVFSMountTable table( 4, 3 );
	SIRVFSMountHandle readOnly = {}, writable = {}, unused = { 999, 999 };
	SIRVFSMountDescriptor descriptor = sirVFSTestMount( "user", 21, 100, VfsAccessRead );
	sirVFSRequire( table.mount( descriptor, &readOnly ) == VfsOk, "read overlay" );
	descriptor.nSourceId = 22;
	descriptor.iPriority = 0;
	descriptor.nAllowedOps = VfsAccessRead | VfsAccessWrite;
	sirVFSRequire( table.mount( descriptor, &writable ) == VfsOk, "explicit write mount" );
	const SIRVFSPathData path = sirVFSTestPath( "user:/save.dat" );
	SIRVFSMountCandidate result = {};
	result.descriptor.nSourceId = 999;
	sirVFSRequire( table.acquireWriteTarget( path, readOnly, &result ) == VfsForbidden, "no implicit write via read overlay" );
	sirVFSRequire( result.descriptor.nSourceId == 999, "failed write leaves output unchanged" );
	sirVFSRequire( table.acquireWriteTarget( path, writable, &result ) == VfsOk, "explicit write route" );
	sirVFSRequire( result.descriptor.nSourceId == 22, "write target identity" );
	sirVFSRequire( table.release( result.lease ) == VfsOk, "release write lease" );
	const SIRVFSPathData unrelated = sirVFSTestPath( "game:/save.dat" );
	sirVFSRequire( table.acquireWriteTarget( unrelated, writable, &result ) == VfsForbidden, "namespace isolated" );
	descriptor = sirVFSTestMount( "game", 55, 0, VfsAccessWrite );
	sirVFSRequire( table.mount( descriptor, &unused ) == VfsForbidden, "game writes forbidden" );
	descriptor = sirVFSTestMount( "user", 55, 0, VfsAccessWrite );
	descriptor.eKind = VfsBackendSirpack;
	sirVFSRequire( table.mount( descriptor, &unused ) == VfsForbidden, "pack writes forbidden" );
	descriptor = sirVFSTestMount( "game", 55, 0, VfsAccessRead );
	descriptor.bTrusted = false;
	sirVFSRequire( table.mount( descriptor, &unused ) == VfsForbidden, "untrusted game overlays forbidden" );
	descriptor = sirVFSTestMount( "mods", 55, 0, VfsAccessRead );
	descriptor.bTrusted = false;
	sirVFSRequire( table.mount( descriptor, &unused ) == VfsOk, "untrusted mods confined" );
	sirVFSRequire( table.unmount( unused ) == VfsOk, "untrusted cleanup" );
	descriptor = sirVFSTestMount( "x", 55, 0, VfsAccessRead );
	sirVFSRequire( table.mount( descriptor, &unused ) == VfsInvalidArgument, "invalid namespace" );
	descriptor = sirVFSTestMount( "game", 0, 0, VfsAccessRead );
	sirVFSRequire( table.mount( descriptor, &unused ) == VfsInvalidArgument, "zero source id" );
	SIRVFSPathData forged = path;
	forged.szPath[0] = 'U';
	SIRVFSCandidateList candidates = {};
	candidates.nCount = 777;
	sirVFSRequire( table.acquireCandidates( forged, VfsAccessRead, &candidates ) == VfsInvalidArgument,
	               "forged noncanonical path" );
	sirVFSRequire( table.acquireCandidates( path, VfsAccessWrite, &candidates ) == VfsInvalidArgument,
	               "write cannot enumerate overlays" );
	sirVFSRequire( candidates.nCount == 777, "failed list does not mutate caller" );
	sirVFSRequire( table.unmount( readOnly ) == VfsOk && table.unmount( writable ) == VfsOk, "cleanup" );
}

static void sirVFSTestLeaseCapacity( void )
{
	SIRVFSMountTable table( 2, 1 );
	SIRVFSMountHandle left = {}, right = {};
	SIRVFSMountDescriptor descriptor = sirVFSTestMount( "game", 1, 0, VfsAccessRead );
	sirVFSRequire( table.mount( descriptor, &left ) == VfsOk, "first mount" );
	descriptor.nSourceId = 2;
	sirVFSRequire( table.mount( descriptor, &right ) == VfsOk, "second mount" );
	SIRVFSCandidateList result = {};
	result.nCount = 919;
	const SIRVFSPathData path = sirVFSTestPath( "game:/level" );
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &result ) == VfsNoCapacity, "all-or-nothing lease capacity" );
	sirVFSRequire( result.nCount == 919, "capacity rejection is atomic" );
	sirVFSRequire( table.unmount( left ) == VfsOk, "remove first" );
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &result ) == VfsOk && result.nCount == 1,
	               "one mount fits lease pool" );
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &result ) == VfsNoCapacity, "second lease rejected" );
	sirVFSRequire( table.release( result.szCandidates[0].lease ) == VfsOk, "release one lease" );
	sirVFSRequire( table.unmount( right ) == VfsOk, "remove second" );
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &result ) == VfsNotFound, "empty namespace" );
}

int main( void )
{
	sirVFSTestOrderingAndRetirement();
	sirVFSTestPermissionsAndAtomicity();
	sirVFSTestLeaseCapacity();
	return 0;
}
