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

#include <Core/VFS/SIRVFSFileHandleTable.h>
#include <Core/VFS/SIRVFSOverlayResolver.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>

static void sirVFSRequire( bool bResult, const char *pszReason )
{
	if ( !bResult ) {
		fprintf( stderr, "VFS file handle test failed: %s\n", pszReason );
		abort();
	}
}

static SIRVFSPathData sirVFSTestPath( const char *pszInput )
{
	SIRVFSPathData path = {};
	sirVFSRequire( SIRVFSPath::normalize( pszInput, ( uint32_t )strlen( pszInput ), &path ) == VfsPathOk, "normalize fixture" );
	return path;
}

static SIRVFSMountHandle sirVFSTestMount( SIRVFSMountTable& table, const char *pszNamespace, uint64_t nSource )
{
	SIRVFSMountDescriptor desc = {};
	strcpy( desc.szNamespace, pszNamespace );
	desc.eKind = VfsBackendMemory;
	desc.nSourceId = nSource;
	desc.nSourceRevision = nSource + 100;
	desc.nAllowedOps = VfsAccessRead;
	desc.bTrusted = true;
	SIRVFSMountHandle handle = {};
	sirVFSRequire( table.mount( desc, &handle ) == VfsOk, "mount fixture" );
	return handle;
}

static SIRVFSMountLease sirVFSTestAcquire( SIRVFSMountTable& table, const SIRVFSPathData& path )
{
	SIRVFSCandidateList candidates = {};
	sirVFSRequire( table.acquireCandidates( path, VfsAccessRead, &candidates ) == VfsOk, "acquire fixture" );
	sirVFSRequire( candidates.nCount == 1, "fixture one candidate" );
	return candidates.szCandidates[0].lease;
}

static sirVFSProbeResult_t sirVFSTestPresentProbe( const SIRVFSMountDescriptor *pDescriptor, const SIRVFSPathData *pPath,
                                                   void *pContext ) noexcept
{
	const uint64_t nExpectedSource = *( const uint64_t * )pContext;
	if ( pPath->nLength == 0 || pDescriptor->nSourceId != nExpectedSource ) {
		return VfsProbeError;
	}
	return VfsProbePresent;
}

static void sirVFSTestSourcePinAndRetirement( void )
{
	SIRVFSMountTable mounts( 1, 6 );
	const SIRVFSMountHandle original = sirVFSTestMount( mounts, "game", 19 );
	const SIRVFSPathData path = sirVFSTestPath( "game:/world/rock" );
	SIRVFSOverlayResolver resolver( mounts );
	uint64_t nExpectedSource = 19;
	SIRVFSMountCandidate chosen = {};
	sirVFSRequire( resolver.resolveRead( path, sirVFSTestPresentProbe, &nExpectedSource, &chosen ) == VfsOk,
	               "overlay resolver to handle table" );
	const SIRVFSMountLease lookup = chosen.lease;
	SIRVFSFileHandleTable files( mounts, 1, 2 );
	SIRVFSFileHandle handle = {};
	sirVFSRequire( files.openResolved( path, lookup, &handle ) == VfsOk, "open duplicates mount source pin" );
	sirVFSRequire( mounts.release( lookup ) == VfsOk, "lookup lease independent" );
	sirVFSRequire( files.openResolved( path, lookup, &handle ) == VfsNoCapacity, "full handle table" );
	SIRVFSFileView first = {}, second = {};
	sirVFSRequire( files.borrow( handle, &first ) == VfsOk, "first borrow" );
	sirVFSRequire( files.borrow( handle, &second ) == VfsOk, "second borrow" );
	sirVFSRequire( first.borrow.nToken != second.borrow.nToken, "unique borrow tickets" );
	SIRVFSFileView failed = {};
	failed.descriptor.nSourceId = 989;
	sirVFSRequire( files.borrow( handle, &failed ) == VfsNoCapacity, "borrow capacity" );
	sirVFSRequire( failed.descriptor.nSourceId == 989, "borrow failure atomic" );
	sirVFSRequire( mounts.unmount( original ) == VfsOk, "unmount while file pinned" );
	SIRVFSMountHandle attempted = {};
	SIRVFSMountDescriptor desc = {};
	strcpy( desc.szNamespace, "game" );
	desc.nSourceId = 20;
	desc.nAllowedOps = VfsAccessRead;
	desc.eKind = VfsBackendMemory;
	desc.bTrusted = true;
	sirVFSRequire( mounts.mount( desc, &attempted ) == VfsNoCapacity, "generation retained across unmount" );
	sirVFSRequire( files.close( handle ) == VfsOk, "close marks retired" );
	sirVFSRequire( files.close( handle ) == VfsStaleHandle, "double close" );
	sirVFSRequire( files.borrow( handle, &failed ) == VfsStaleHandle, "no borrow after close" );
	sirVFSRequire( files.shutdown() == VfsBusy, "cannot shutdown with live views" );
	sirVFSRequire( files.releaseBorrow( first.borrow ) == VfsOk, "release first" );
	sirVFSRequire( files.releaseBorrow( first.borrow ) == VfsStaleHandle, "double release rejected" );
	sirVFSRequire( mounts.mount( desc, &attempted ) == VfsNoCapacity, "second view pins mount" );
	sirVFSRequire( first.descriptor.nSourceId == 19 && second.descriptor.nSourceRevision == 119, "immutable source snapshots" );
	sirVFSRequire( strcmp( first.path.szPath, "game:/world/rock" ) == 0, "canonical path preserved" );
	sirVFSRequire( files.releaseBorrow( second.borrow ) == VfsOk, "release final view" );
	sirVFSRequire( mounts.mount( desc, &attempted ) == VfsOk, "mount reused after last borrow" );
	sirVFSRequire( attempted.nGeneration != original.nGeneration, "source generation bumped" );
	sirVFSRequire( files.releaseBorrow( second.borrow ) == VfsStaleHandle, "retired ticket rejected" );
	sirVFSRequire( files.borrow( handle, &failed ) == VfsStaleHandle, "old file stale" );
	sirVFSRequire( files.shutdown() == VfsOk, "clean shutdown" );
	sirVFSRequire( files.shutdown() == VfsStopped, "shutdown idempotent result" );
	SIRVFSFileHandle after = {};
	sirVFSRequire( files.openResolved( path, lookup, &after ) == VfsStopped, "no admission after shutdown" );
	sirVFSRequire( mounts.unmount( attempted ) == VfsOk, "fixture cleanup" );
}

static void sirVFSTestRetainAndValidation( void )
{
	SIRVFSMountTable mounts( 2, 2 );
	const SIRVFSMountHandle game = sirVFSTestMount( mounts, "game", 1 );
	const SIRVFSPathData path = sirVFSTestPath( "game:/asset" );
	const SIRVFSMountLease lookup = sirVFSTestAcquire( mounts, path );
	SIRVFSMountCandidate clone = {};
	sirVFSRequire( mounts.retain( lookup, &clone ) == VfsOk, "retain validates ticket" );
	sirVFSRequire( clone.lease.nToken != lookup.nToken, "distinct source pin" );
	sirVFSRequire( mounts.retain( lookup, &clone ) == VfsNoCapacity, "mount lease capacity" );
	sirVFSRequire( mounts.release( clone.lease ) == VfsOk, "release clone" );
	sirVFSRequire( mounts.release( lookup ) == VfsOk, "release source" );
	sirVFSRequire( mounts.retain( lookup, &clone ) == VfsStaleHandle, "cannot resurrect released lease" );
	sirVFSRequire( mounts.unmount( game ) == VfsOk, "release mount" );

	const SIRVFSMountHandle user = sirVFSTestMount( mounts, "user", 2 );
	const SIRVFSPathData userPath = sirVFSTestPath( "user:/settings" );
	const SIRVFSMountLease userLease = sirVFSTestAcquire( mounts, userPath );
	SIRVFSFileHandleTable files( mounts, 2, 3 );
	SIRVFSFileHandle opened = { 88, 88 };
	sirVFSRequire( files.openResolved( path, userLease, &opened ) == VfsForbidden, "cannot attach wrong namespace" );
	sirVFSRequire( opened.nSlot == 88 && opened.nGeneration == 88, "failed open atomic" );
	sirVFSRequire( files.openResolved( path, { 0, 0, 0 }, &opened ) == VfsInvalidArgument, "reject stale pin" );
	SIRVFSPathData forged = path;
	forged.szPath[0] = 'G';
	sirVFSRequire( files.openResolved( forged, userLease, &opened ) == VfsInvalidArgument, "reject noncanonical path" );
	sirVFSRequire( files.openResolved( userPath, userLease, &opened ) == VfsOk, "valid open" );
	sirVFSRequire( files.close( opened ) == VfsOk, "close without borrows releases pin" );
	sirVFSRequire( files.openResolved( userPath, userLease, &opened ) == VfsOk, "recycled handle slot" );
	sirVFSRequire( files.borrow( { opened.nSlot, opened.nGeneration - 1 }, nullptr ) == VfsInvalidArgument, "null view rejected" );
	SIRVFSFileView dummy = {};
	sirVFSRequire( files.borrow( { opened.nSlot, opened.nGeneration - 1 }, &dummy ) == VfsStaleHandle, "old generation denied" );
	sirVFSRequire( files.shutdown() == VfsOk, "shutdown releases unborrowed handle" );
	sirVFSRequire( mounts.release( userLease ) == VfsOk, "lookup still owned by caller" );
	sirVFSRequire( mounts.unmount( user ) == VfsOk, "unmount user" );
}

static void sirVFSTestZeroCapacityAndParallelRelease( void )
{
	SIRVFSMountTable mounts( 1, 8 );
	const SIRVFSMountHandle original = sirVFSTestMount( mounts, "game", 9 );
	const SIRVFSPathData path = sirVFSTestPath( "game:/parcel" );
	const SIRVFSMountLease lookup = sirVFSTestAcquire( mounts, path );
	SIRVFSFileHandleTable empty( mounts, 0, 0 );
	SIRVFSFileHandle handle = {};
	sirVFSRequire( empty.openResolved( path, lookup, &handle ) == VfsNoCapacity, "zero file capacity" );
	sirVFSRequire( empty.shutdown() == VfsOk, "empty shutdown" );
	SIRVFSFileHandleTable files( mounts, 1, 4 );
	sirVFSRequire( files.openResolved( path, lookup, &handle ) == VfsOk, "open concurrent fixture" );
	SIRVFSFileView views[4] = {};
	for ( uint32_t i = 0; i < 4; ++i ) {
		sirVFSRequire( files.borrow( handle, &views[i] ) == VfsOk, "borrow concurrent fixture" );
	}
	sirVFSRequire( files.close( handle ) == VfsOk, "close concurrent fixture" );
	sirVFSRequire( mounts.unmount( original ) == VfsOk, "unmount while borrows exist" );
	std::thread threads[4];
	for ( uint32_t i = 0; i < 4; ++i ) {
		threads[i] = std::thread(
		    [&files, &views, i]() { sirVFSRequire( files.releaseBorrow( views[i].borrow ) == VfsOk, "parallel release" ); } );
	}
	for ( uint32_t i = 0; i < 4; ++i ) {
		threads[i].join();
	}
	sirVFSRequire( mounts.release( lookup ) == VfsOk, "lookup released" );
	sirVFSRequire( files.shutdown() == VfsOk, "concurrent cleanup" );
}

static void sirVFSTestWriteOnlyLeaseCannotOpenRead( void )
{
	SIRVFSMountTable mounts( 1, 2 );
	SIRVFSMountDescriptor desc = {};
	strcpy( desc.szNamespace, "user" );
	desc.nSourceId = 61;
	desc.nAllowedOps = VfsAccessWrite;
	desc.eKind = VfsBackendMemory;
	desc.bTrusted = true;
	SIRVFSMountHandle mount = {};
	sirVFSRequire( mounts.mount( desc, &mount ) == VfsOk, "write-only mount" );
	const SIRVFSPathData path = sirVFSTestPath( "user:/secret" );
	SIRVFSMountCandidate writeCandidate = {};
	sirVFSRequire( mounts.acquireWriteTarget( path, mount, &writeCandidate ) == VfsOk, "write-only lease" );
	SIRVFSFileHandleTable files( mounts, 1, 1 );
	SIRVFSFileHandle opened = { 7, 7 };
	sirVFSRequire( files.openResolved( path, writeCandidate.lease, &opened ) == VfsForbidden, "deny read on write-only mount" );
	sirVFSRequire( opened.nSlot == 7 && opened.nGeneration == 7, "read-denied output atomic" );
	SIRVFSMountCandidate check = {};
	sirVFSRequire( mounts.retain( writeCandidate.lease, &check ) == VfsOk, "denied open released retained pin" );
	sirVFSRequire( mounts.release( check.lease ) == VfsOk, "release extra lease" );
	sirVFSRequire( mounts.release( writeCandidate.lease ) == VfsOk, "release write lease" );
	sirVFSRequire( files.shutdown() == VfsOk, "write-only table shutdown" );
	sirVFSRequire( mounts.unmount( mount ) == VfsOk, "write-only mount cleanup" );
}

int main( void )
{
	sirVFSTestSourcePinAndRetirement();
	sirVFSTestRetainAndValidation();
	sirVFSTestZeroCapacityAndParallelRelease();
	sirVFSTestWriteOnlyLeaseCannotOpenRead();
	return 0;
}
