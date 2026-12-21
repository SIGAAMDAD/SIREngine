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

#include <Core/VFS/SIRVFSDirectorySource.h>
#include <Core/VFS/SIRVFSNativeFile.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined( _WIN32 )
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static void sirVFSDirectoryRequire( bool bValid, const char *pszFailure )
{
	if ( !bValid ) {
		fprintf( stderr, "VFS directory source: %s\n", pszFailure );
		abort();
	}
}

static SIRVFSPathData sirVFSDirectoryPath( const char *pszInput )
{
	SIRVFSPathData path = {};
	sirVFSDirectoryRequire( SIRVFSPath::normalize( pszInput, ( uint32_t )strlen( pszInput ), &path ) == VfsPathOk, "path fixture" );
	return path;
}

static SIRVFSMountDescriptor sirVFSDirectoryDescriptor( uint64_t nSourceId, uint64_t nSourceRevision )
{
	SIRVFSMountDescriptor descriptor = {};
	strcpy( descriptor.szNamespace, "game" );
	descriptor.nSourceId = nSourceId;
	descriptor.nSourceRevision = nSourceRevision;
	descriptor.nOwnerScope = 77;
	descriptor.nAllowedOps = static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ) | static_cast<uint32_t>( SIRVFSAccess::VfsAccessEnumerate );
	descriptor.eKind = VfsBackendDirectory;
	descriptor.bTrusted = true;
	return descriptor;
}

static void sirVFSDirectoryWriteFixture( const char *pszFilename )
{
	FILE *pFile = fopen( pszFilename, "wb" );
	sirVFSDirectoryRequire( pFile != nullptr, "fixture fopen" );
	sirVFSDirectoryRequire( fwrite( "DIRECTORY", 1, 9, pFile ) == 9, "fixture fwrite" );
	sirVFSDirectoryRequire( fclose( pFile ) == 0, "fixture fclose" );
}

static bool sirVFSDirectoryFindObject( SIRStringView name, const SIRVFSFileInfo *, void *pContext ) noexcept
{
	bool *pFound = static_cast<bool *>( pContext );
	*pFound = *pFound || name.equals( "object.bin" );
	return true;
}

int main( void )
{
	char szBase[768] = {};
#if defined( _WIN32 )
	char szTemp[512] = {};
	const DWORD nLength = GetTempPathA( sizeof( szTemp ), szTemp );
	sirVFSDirectoryRequire( nLength != 0 && nLength < sizeof( szTemp ), "windows temp path" );
	snprintf( szBase, sizeof( szBase ), "%ssir_vfs_directory_%lu", szTemp, ( unsigned long )GetCurrentProcessId() );
	sirVFSDirectoryRequire( CreateDirectoryA( szBase, nullptr ), "windows mkdir" );
#else
	strcpy( szBase, "/tmp/sir_vfs_directory_XXXXXX" );
	sirVFSDirectoryRequire( mkdtemp( szBase ) != nullptr, "mkdtemp" );
#endif
	char szNested[896] = {};
	char szFilename[896] = {};
	char szFileLink[896] = {};
	char szDirectoryLink[896] = {};
	char szBrokenLink[896] = {};
	snprintf( szNested, sizeof( szNested ), "%s/assets", szBase );
	snprintf( szFilename, sizeof( szFilename ), "%s/assets/object.bin", szBase );
	snprintf( szFileLink, sizeof( szFileLink ), "%s/assets/link.bin", szBase );
	snprintf( szDirectoryLink, sizeof( szDirectoryLink ), "%s/assets-link", szBase );
	snprintf( szBrokenLink, sizeof( szBrokenLink ), "%s/assets/broken-link", szBase );
#if defined( _WIN32 )
	sirVFSDirectoryRequire( CreateDirectoryA( szNested, nullptr ), "windows assets mkdir" );
#else
	sirVFSDirectoryRequire( mkdir( szNested, 0700 ) == 0, "assets mkdir" );
#endif
	sirVFSDirectoryWriteFixture( szFilename );
#if defined( _WIN32 )
	const bool bFileLink = CreateSymbolicLinkA( szFileLink, "object.bin", SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
	const bool bDirectoryLink =
	    CreateSymbolicLinkA( szDirectoryLink, "assets", SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
	const bool bBrokenLink = CreateSymbolicLinkA( szBrokenLink, "missing.bin", SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
#else
	const bool bFileLink = symlink( "object.bin", szFileLink ) == 0;
	const bool bDirectoryLink = symlink( "assets", szDirectoryLink ) == 0;
	const bool bBrokenLink = symlink( "missing.bin", szBrokenLink ) == 0;
#endif

	SIRVFSMountTable mounts( 2, 12 );
	const SIRVFSMountDescriptor descriptor = sirVFSDirectoryDescriptor( 123, 7 );
	SIRVFSMountHandle mount = {};
	sirVFSDirectoryRequire( mounts.mount( descriptor, &mount ) == VfsOk, "mount directory descriptor" );
	const SIRVFSPathData path = sirVFSDirectoryPath( "game:/assets/object.bin" );
	SIRVFSCandidateList candidates = {};
	sirVFSDirectoryRequire( mounts.acquireCandidates( path, VfsAccessRead, &candidates ) == VfsOk && candidates.nCount == 1,
	                        "acquire directory lease" );
	SIRVFSFileHandleTable files( mounts, 3, 3 );
	SIRVFSFileHandle handle = {};
	sirVFSDirectoryRequire( files.openResolved( path, candidates.szCandidates[0].lease, &handle ) == VfsOk, "open logical handle" );
	SIRVFSFileView borrowed = {};
	sirVFSDirectoryRequire( files.borrow( handle, &borrowed ) == VfsOk, "borrow logical handle" );

	SIRVFSMountTable memoryMounts( 1, 4 );
	SIRVFSMountDescriptor memoryDescriptor = descriptor;
	memoryDescriptor.eKind = VfsBackendMemory;
	SIRVFSMountHandle memoryMount = {};
	sirVFSDirectoryRequire( memoryMounts.mount( memoryDescriptor, &memoryMount ) == VfsOk, "memory mount" );
	SIRVFSCandidateList memoryCandidates = {};
	sirVFSDirectoryRequire( memoryMounts.acquireCandidates( path, VfsAccessRead, &memoryCandidates ) == VfsOk,
	                        "memory candidate" );
	SIRVFSDirectorySource rejectedKind;
	sirVFSDirectoryRequire( rejectedKind.bind( memoryMounts, memoryCandidates.szCandidates[0].lease, szBase ) == VfsForbidden,
	                        "reject non-directory leased backend" );
	sirVFSDirectoryRequire( memoryMounts.release( memoryCandidates.szCandidates[0].lease ) == VfsOk, "memory lease cleanup" );
	sirVFSDirectoryRequire( memoryMounts.unmount( memoryMount ) == VfsOk, "memory mount cleanup" );

	SIRVFSDirectorySource source;
	SIRVFSMountLease forged = candidates.szCandidates[0].lease;
	forged.nToken += 1000;
	sirVFSDirectoryRequire( source.bind( mounts, forged, szBase ) == VfsStaleHandle, "deny forged mount lease" );
	sirVFSDirectoryRequire( source.bind( mounts, candidates.szCandidates[0].lease, szBase ) == VfsOk,
	                        "bind root to authenticated mount generation" );
	sirVFSDirectoryRequire( mounts.release( candidates.szCandidates[0].lease ) == VfsOk, "release lookup lease" );
	if ( bFileLink ) {
		SIRVFSPath linkPath;
		sirVFSDirectoryRequire( linkPath.tryAssign( "game:/assets/link.bin" ) == SIRVFSPathResult::VfsPathOk, "canonical link path" );
		SIRVFSLinkResolution resolution{};
		const SIRVFSResult eResolveLink = source.resolveLink( linkPath, &resolution );
#if defined( _WIN32 )
		sirVFSDirectoryRequire( eResolveLink == SIRVFSResult::VfsUnsupported, "Windows rooted resolution stays unsupported" );
#else
		sirVFSDirectoryRequire( eResolveLink == SIRVFSResult::VfsOk && resolution.bValid && !resolution.bDirectory,
		                        "resolve internal file link with source identity" );
		sirVFSDirectoryRequire( resolution.ResolvedPath.getNamespace().equals( "game" ) &&
								resolution.ResolvedPath.getRelativePath().equals( "assets/object.bin" ) && resolution.nSourceSlot == mount.nSlot &&
								resolution.nSourceGeneration == mount.nGeneration && resolution.nSourceLifetimeId != 0,
								"resolution carries logical target and source generation" );
		SIRVFSDirectorySource siblingSource;
		SIRVFSCandidateList siblingCandidates{};
		sirVFSDirectoryRequire( mounts.acquireCandidates( path, VfsAccessRead, &siblingCandidates ) == VfsOk && siblingCandidates.nCount == 1,
		                        "acquire sibling source lease" );
		sirVFSDirectoryRequire( siblingSource.bind( mounts, siblingCandidates.szCandidates[0].lease, szBase ) == VfsOk,
		                        "bind sibling source with same mount generation" );
		sirVFSDirectoryRequire( mounts.release( siblingCandidates.szCandidates[0].lease ) == VfsOk, "release sibling source lookup lease" );
		SIRVFSLinkResolution siblingResolution{};
		sirVFSDirectoryRequire( siblingSource.resolveLink( linkPath, &siblingResolution ) == VfsOk &&
								siblingResolution.nSourceSlot == resolution.nSourceSlot && siblingResolution.nSourceGeneration == resolution.nSourceGeneration &&
								siblingResolution.nSourceLifetimeId != resolution.nSourceLifetimeId,
								"source lifetime identity distinguishes equal mount generations" );
		sirVFSDirectoryRequire( siblingSource.close() == VfsOk, "close sibling directory source" );
		alignas( SIRVFSNativeFile ) uint8_t storageBytes[sizeof( SIRVFSNativeFile )]{};
		SIRVFSFile *pResolved = nullptr;
		sirVFSDirectoryRequire( source.openResolved( siblingResolution, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ),
									  SIRSpan<uint8_t>( storageBytes, sizeof( storageBytes ) ), &pResolved ) == SIRVFSResult::VfsStaleHandle && !pResolved,
								"reject receipt minted by a different source instance" );
		SIRVFSLinkResolution staleResolution = resolution;
		++staleResolution.nSourceGeneration;
		sirVFSDirectoryRequire( source.openResolved( staleResolution, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ),
									  SIRSpan<uint8_t>( storageBytes, sizeof( storageBytes ) ), &pResolved ) == SIRVFSResult::VfsStaleHandle && !pResolved,
						"reject resolution from a different source generation" );
		sirVFSDirectoryRequire( source.openResolved( resolution, static_cast<uint32_t>( SIRVFSAccess::VfsAccessRead ),
									  SIRSpan<uint8_t>( storageBytes, sizeof( storageBytes ) ), &pResolved ) == SIRVFSResult::VfsUnsupported && !pResolved,
								"resolved file activation is unavailable without pinned identity" );
#endif
	}
	if ( bDirectoryLink ) {
		SIRVFSPath linkPath;
		sirVFSDirectoryRequire( linkPath.tryAssign( "game:/assets-link" ) == SIRVFSPathResult::VfsPathOk, "canonical directory link path" );
		SIRVFSLinkResolution resolution{};
		const SIRVFSResult eResolveLink = source.resolveLink( linkPath, &resolution );
#if defined( _WIN32 )
		sirVFSDirectoryRequire( eResolveLink == SIRVFSResult::VfsUnsupported, "Windows directory resolution stays unsupported" );
#else
		sirVFSDirectoryRequire( eResolveLink == SIRVFSResult::VfsOk && resolution.bValid && resolution.bDirectory,
		                        "resolve internal directory link" );
		SIRVFSDirectorySource siblingSource;
		SIRVFSCandidateList siblingCandidates{};
		sirVFSDirectoryRequire( mounts.acquireCandidates( path, VfsAccessRead, &siblingCandidates ) == VfsOk && siblingCandidates.nCount == 1,
		                        "acquire sibling directory source lease" );
		sirVFSDirectoryRequire( siblingSource.bind( mounts, siblingCandidates.szCandidates[0].lease, szBase ) == VfsOk,
		                        "bind sibling directory source" );
		sirVFSDirectoryRequire( mounts.release( siblingCandidates.szCandidates[0].lease ) == VfsOk, "release sibling directory lookup lease" );
		SIRVFSLinkResolution siblingResolution{};
		sirVFSDirectoryRequire( siblingSource.resolveLink( linkPath, &siblingResolution ) == VfsOk && siblingResolution.bDirectory,
		                        "resolve directory link from sibling source" );
		sirVFSDirectoryRequire( siblingSource.close() == VfsOk, "close sibling directory source" );
		bool siblingFound = false;
		sirVFSDirectoryRequire( source.enumerateResolved( siblingResolution, sirVFSDirectoryFindObject, &siblingFound ) == SIRVFSResult::VfsStaleHandle &&
								!siblingFound,
					"reject directory receipt minted by another source instance" );
		bool foundObject = false;
		sirVFSDirectoryRequire( source.enumerateResolved( resolution, sirVFSDirectoryFindObject, &foundObject ) == SIRVFSResult::VfsUnsupported && !foundObject,
								"resolved directory activation is unavailable without pinned identity" );
#endif
	}
	if ( bBrokenLink ) {
		SIRVFSPath brokenPath;
		sirVFSDirectoryRequire( brokenPath.tryAssign( "game:/assets/broken-link" ) == SIRVFSPathResult::VfsPathOk, "canonical broken link path" );
		SIRVFSLinkResolution unchanged{};
		sirVFSDirectoryRequire( unchanged.LogicalPath.tryAssign( "game:/assets/object.bin" ) == SIRVFSPathResult::VfsPathOk, "sentinel logical path" );
		sirVFSDirectoryRequire( unchanged.ResolvedPath.tryAssign( "game:/assets/object.bin" ) == SIRVFSPathResult::VfsPathOk, "sentinel resolved path" );
		unchanged.nSourceSlot = 23;
		unchanged.nSourceGeneration = 29;
		unchanged.nSourceLifetimeId = 41;
		unchanged.nTargetDevice = 31;
		unchanged.nTargetFileId = 37;
		unchanged.bDirectory = true;
		unchanged.bValid = true;
		const SIRVFSResult eBroken = source.resolveLink( brokenPath, &unchanged );
#if defined( _WIN32 )
		sirVFSDirectoryRequire( eBroken == SIRVFSResult::VfsUnsupported, "Windows broken-link resolution remains unsupported" );
#else
		sirVFSDirectoryRequire( eBroken == SIRVFSResult::VfsNotFound, "broken link resolves to not found" );
#endif
		sirVFSDirectoryRequire( unchanged.LogicalPath.getView().equals( "game://assets/object.bin" ) &&
								unchanged.ResolvedPath.getView().equals( "game://assets/object.bin" ) && unchanged.nSourceSlot == 23 &&
								unchanged.nSourceGeneration == 29 && unchanged.nSourceLifetimeId == 41 && unchanged.nTargetDevice == 31 &&
								unchanged.nTargetFileId == 37 && unchanged.bDirectory &&
								unchanged.bValid,
								"failed resolution leaves receipt unchanged" );
	}
	sirVFSDirectoryRequire( borrowed.sourceMount.nSlot == mount.nSlot && borrowed.sourceMount.nGeneration == mount.nGeneration,
	                        "borrow carries authenticated mount identity" );
	sirVFSDirectoryRequire( source.isOpen(), "root opened" );
	sirVFSDirectoryRequire( source.bind( mounts, forged, szBase ) == VfsStopped, "reject binding same source twice" );
	SIRPlatformFile native;
	sirVFSDirectoryRequire( source.openRead( files, borrowed.borrow, &native ) == VfsOk, "open trusted borrowed path" );
	char szContent[10] = {};
	uint64_t nTransferred = 0;
	sirVFSDirectoryRequire( native.readAt( 0, szContent, 9, &nTransferred ) == SIRFileResult::FileOk && nTransferred == 9, "physical read" );
	sirVFSDirectoryRequire( strcmp( szContent, "DIRECTORY" ) == 0, "read expected bytes" );
	sirVFSDirectoryRequire( source.openRead( files, borrowed.borrow, &native ) == VfsInvalidArgument, "reject already open output" );
	sirVFSDirectoryRequire( native.close() == SIRFileResult::FileOk, "native close" );

	// A second mount can deliberately use identical public descriptor fields.
	// The directory source must still enforce the actual slot/generation.
	SIRVFSMountHandle duplicateMount = {};
	sirVFSDirectoryRequire( mounts.mount( descriptor, &duplicateMount ) == VfsOk, "mount identical second source" );
	SIRVFSCandidateList duplicates = {};
	sirVFSDirectoryRequire( mounts.acquireCandidates( path, VfsAccessRead, &duplicates ) == VfsOk && duplicates.nCount == 2,
	                        "acquire both identical source descriptors" );
	SIRVFSDirectorySource wrong;
	sirVFSDirectoryRequire( wrong.bind( mounts, duplicates.szCandidates[1].lease, szBase ) == VfsOk, "bind second mount generation" );
	sirVFSDirectoryRequire( wrong.openRead( files, borrowed.borrow, &native ) == VfsForbidden,
	                        "deny identical descriptor from different mount slot" );
	sirVFSDirectoryRequire( !native.isOpen(), "wrong source did not modify output" );
	for ( uint32_t i = 0; i < duplicates.nCount; ++i ) {
		sirVFSDirectoryRequire( mounts.release( duplicates.szCandidates[i].lease ) == VfsOk, "release duplicate candidate" );
	}
	sirVFSDirectoryRequire( wrong.close() == VfsOk, "close wrong source" );
	sirVFSDirectoryRequire( mounts.unmount( duplicateMount ) == VfsOk, "unmount duplicate source" );

	// Two independently allocated tables can generate the same slot and generation.
	// A provider bound to the other table must reject this caller's file handle.
	SIRVFSMountTable foreignMounts( 1, 4 );
	SIRVFSMountHandle foreignMount = {};
	sirVFSDirectoryRequire( foreignMounts.mount( descriptor, &foreignMount ) == VfsOk, "foreign identical mount" );
	SIRVFSCandidateList foreignCandidates = {};
	sirVFSDirectoryRequire( foreignMounts.acquireCandidates( path, VfsAccessRead, &foreignCandidates ) == VfsOk,
	                        "foreign candidate" );
	SIRVFSDirectorySource foreign;
	sirVFSDirectoryRequire( foreign.bind( foreignMounts, foreignCandidates.szCandidates[0].lease, szBase ) == VfsOk,
	                        "foreign source bind" );
	sirVFSDirectoryRequire( foreignMounts.release( foreignCandidates.szCandidates[0].lease ) == VfsOk, "foreign lookup cleanup" );
	sirVFSDirectoryRequire( foreign.openRead( files, borrowed.borrow, &native ) == VfsForbidden,
	                        "reject identical numeric slot in different mount table" );
	sirVFSDirectoryRequire( foreign.close() == VfsOk, "foreign source close" );
	sirVFSDirectoryRequire( foreignMounts.unmount( foreignMount ) == VfsOk, "foreign unmount" );

	SIRVFSFileView cloned = {};
	sirVFSDirectoryRequire( files.retainBorrow( borrowed.borrow, &cloned ) == VfsOk, "borrow ticket clone" );
	sirVFSDirectoryRequire( cloned.borrow.nToken != borrowed.borrow.nToken, "unique cloned ticket" );
	sirVFSDirectoryRequire( files.releaseBorrow( cloned.borrow ) == VfsOk, "release clone" );
	sirVFSDirectoryRequire( files.releaseBorrow( cloned.borrow ) == VfsStaleHandle, "reject duplicate release" );

	sirVFSDirectoryRequire( files.close( handle ) == VfsOk, "close logical handle with borrowed view" );
	sirVFSDirectoryRequire( mounts.unmount( mount ) == VfsOk, "unmount while borrow retained" );
	sirVFSDirectoryRequire( source.openRead( files, borrowed.borrow, &native ) == VfsOk, "open after retirement via pinned view" );
	sirVFSDirectoryRequire( files.releaseBorrow( borrowed.borrow ) == VfsOk, "release final original borrow" );
	sirVFSDirectoryRequire( native.readAt( 0, szContent, 9, &nTransferred ) == SIRFileResult::FileOk, "native handle independent of VFS lease" );
	sirVFSDirectoryRequire( source.openRead( files, borrowed.borrow, &native ) == VfsInvalidArgument, "reject open output file" );
	sirVFSDirectoryRequire( native.close() == SIRFileResult::FileOk, "native file cleanup" );
	sirVFSDirectoryRequire( source.openRead( files, borrowed.borrow, &native ) == VfsStaleHandle, "reject released view" );
	sirVFSDirectoryRequire( source.close() == VfsOk, "close bound source" );
	sirVFSDirectoryRequire( source.openRead( files, borrowed.borrow, &native ) == VfsStopped, "closed source rejects lookup" );
	sirVFSDirectoryRequire( source.bind( mounts, forged, szBase ) == VfsStopped, "closed source cannot rebind generation" );
	sirVFSDirectoryRequire( files.shutdown() == VfsOk, "clean logical shutdown" );

	SIRVFSMountTable capMounts( 1, 4 );
	SIRVFSMountHandle capMount = {};
	sirVFSDirectoryRequire( capMounts.mount( descriptor, &capMount ) == VfsOk, "capacity mount" );
	SIRVFSCandidateList capCandidates = {};
	sirVFSDirectoryRequire( capMounts.acquireCandidates( path, VfsAccessRead, &capCandidates ) == VfsOk,
	                        "capacity source lease" );
	SIRVFSFileHandleTable capacityFiles( capMounts, 1, 1 );
	SIRVFSFileHandle capHandle = {};
	sirVFSDirectoryRequire( capacityFiles.openResolved( path, capCandidates.szCandidates[0].lease, &capHandle ) == VfsOk,
	                        "capacity open" );
	SIRVFSDirectorySource capSource;
	sirVFSDirectoryRequire( capSource.bind( capMounts, capCandidates.szCandidates[0].lease, szBase ) == VfsOk,
	                        "capacity source bind" );
	sirVFSDirectoryRequire( capMounts.release( capCandidates.szCandidates[0].lease ) == VfsOk, "capacity lookup release" );
	SIRVFSFileView capBorrow = {};
	sirVFSDirectoryRequire( capacityFiles.borrow( capHandle, &capBorrow ) == VfsOk, "capacity first borrow" );
	SIRVFSFileView blocked = {};
	blocked.descriptor.nSourceId = 919;
	sirVFSDirectoryRequire( capacityFiles.retainBorrow( capBorrow.borrow, &blocked ) == VfsNoCapacity,
	                        "cannot clone beyond ticket capacity" );
	sirVFSDirectoryRequire( blocked.descriptor.nSourceId == 919, "rejection is output-atomic" );
	sirVFSDirectoryRequire( capSource.openRead( capacityFiles, capBorrow.borrow, &native ) == VfsNoCapacity,
	                        "native open requires independent ticket" );
	sirVFSDirectoryRequire( !native.isOpen(), "capacity rejection leaves output closed" );
	sirVFSDirectoryRequire( capacityFiles.releaseBorrow( capBorrow.borrow ) == VfsOk, "capacity release" );
	sirVFSDirectoryRequire( capacityFiles.close( capHandle ) == VfsOk, "capacity close" );
	sirVFSDirectoryRequire( capacityFiles.shutdown() == VfsOk, "capacity shutdown" );
	sirVFSDirectoryRequire( capMounts.unmount( capMount ) == VfsOk, "capacity unmount" );
	sirVFSDirectoryRequire( capSource.close() == VfsOk, "release capacity root source pin" );

	// A bound root retains its source generation even without an open file.
	SIRVFSMountTable pinMounts( 1, 3 );
	SIRVFSMountHandle pinMount = {};
	sirVFSDirectoryRequire( pinMounts.mount( descriptor, &pinMount ) == VfsOk, "independent pinned mount" );
	SIRVFSCandidateList pinCandidates = {};
	sirVFSDirectoryRequire( pinMounts.acquireCandidates( path, VfsAccessRead, &pinCandidates ) == VfsOk, "root source lookup" );
	SIRVFSDirectorySource pinned;
	sirVFSDirectoryRequire( pinned.bind( pinMounts, pinCandidates.szCandidates[0].lease, szBase ) == VfsOk,
	                        "root source independently retained" );
	sirVFSDirectoryRequire( pinMounts.release( pinCandidates.szCandidates[0].lease ) == VfsOk, "release root lookup lease" );
	sirVFSDirectoryRequire( pinMounts.unmount( pinMount ) == VfsOk, "retire pinned mount" );
	SIRVFSMountHandle replacement = {};
	sirVFSDirectoryRequire( pinMounts.mount( descriptor, &replacement ) == VfsNoCapacity, "root pin prevents generation slot reuse" );
	sirVFSDirectoryRequire( pinned.close() == VfsOk, "root close releases last source pin" );
	sirVFSDirectoryRequire( pinMounts.mount( descriptor, &replacement ) == VfsOk, "mount slot reopens after root release" );
	sirVFSDirectoryRequire( replacement.nGeneration != pinMount.nGeneration, "reopened mount has new generation" );
	sirVFSDirectoryRequire( pinMounts.unmount( replacement ) == VfsOk, "replacement cleanup" );

#if defined( _WIN32 )
	if ( bFileLink ) {
		DeleteFileA( szFileLink );
	}
	if ( bDirectoryLink ) {
		RemoveDirectoryA( szDirectoryLink );
	}
	if ( bBrokenLink ) {
		DeleteFileA( szBrokenLink );
	}
	DeleteFileA( szFilename );
	RemoveDirectoryA( szNested );
	RemoveDirectoryA( szBase );
#else
	unlink( szFileLink );
	unlink( szDirectoryLink );
	unlink( szBrokenLink );
	unlink( szFilename );
	rmdir( szNested );
	rmdir( szBase );
#endif
	return 0;
}
