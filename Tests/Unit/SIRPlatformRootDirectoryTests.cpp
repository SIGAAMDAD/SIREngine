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

#include <Core/Platform/Shared/File/SIRPlatformRootDirectory.h>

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

static void sirRootRequire( bool bOk, const char *pszReason )
{
	if ( !bOk ) {
		fprintf( stderr, "rooted directory test failed: %s\n", pszReason );
		abort();
	}
}

static void sirRootWriteFile( const char *pszPath, const char *pszBytes )
{
	FILE *pFile = fopen( pszPath, "wb" );
	sirRootRequire( pFile != nullptr, "fixture create file" );
	sirRootRequire( fwrite( pszBytes, 1, strlen( pszBytes ), pFile ) == strlen( pszBytes ), "fixture write file" );
	sirRootRequire( fclose( pFile ) == 0, "fixture close file" );
}

struct sirRootSymlinkEnumeration
{
	bool bFound;
	bool bSymlink;
};

static bool sirRootFindSymlink( SIRStringView name, const SIRFileInfo *pInfo, void *pContext ) noexcept
{
	auto *pResult = static_cast<sirRootSymlinkEnumeration *>( pContext );
	if ( name.equals( "link.bin" ) ) {
		pResult->bFound = true;
		pResult->bSymlink = pInfo && pInfo->bSymlink;
	}
	return true;
}

struct sirRootFoundEntry
{
	bool bFound;
};

static bool sirRootFindFile( SIRStringView name, const SIRFileInfo *, void *pContext ) noexcept
{
	auto *pResult = static_cast<sirRootFoundEntry *>( pContext );
	pResult->bFound = pResult->bFound || name.equals( "file.bin" );
	return true;
}

int main( void )
{
	char szTemp[512] = {};
#if defined( _WIN32 )
	const DWORD nTempBytes = GetTempPathA( sizeof( szTemp ), szTemp );
	sirRootRequire( nTempBytes > 0 && nTempBytes < sizeof( szTemp ), "get temp" );
	char szBase[640] = {};
	snprintf( szBase, sizeof( szBase ), "%ssir_vfs_root_%lu", szTemp, ( unsigned long )GetCurrentProcessId() );
	sirRootRequire( CreateDirectoryA( szBase, nullptr ), "fixture directory" );
#else
	strcpy( szTemp, "/tmp/sir_vfs_root_XXXXXX" );
	char *pszTemp = mkdtemp( szTemp );
	sirRootRequire( pszTemp != nullptr, "mkdtemp" );
	const char *szBase = szTemp;
#endif
	char szNested[768] = {};
	char szFile[768] = {};
	char szOutside[768] = {};
	char szLink[768] = {};
	char szTargetLink[768] = {};
	char szRelativeLink[768] = {};
	char szBrokenLink[768] = {};
	char szBrokenBeforeLink[768] = {};
	char szFileBeforeLink[768] = {};
	char szAbsoluteBeforeLink[768] = {};
	char szCycleBeforeLink[768] = {};
	char szValidParentLink[768] = {};
	char szCycleA[768] = {};
	char szCycleB[768] = {};
	char szChainA[768] = {};
	char szChainB[768] = {};
	char szAncestorCycle[768] = {};
	char szEscapeLink[768] = {};
	char szPrivateLink[768] = {};
	char szOwnerLink[768] = {};
	char szCapacityLink[768] = {};
	char szTrailingFileLink[768] = {};
	char szLongDirectoryAlias[768] = {};
	char szPrivateDir[768] = {};
	char szPrivateFile[768] = {};
	char szUpperPrivateDir[768] = {};
	char szUpperPrivateFile[768] = {};
	char szOwnerFile[768] = {};
	char szRelativeDirLink[768] = {};
	char szOtherFile[768] = {};
	char szAlternateDir[768] = {};
	char szAlternateFile[768] = {};
	char szLinkDir[768] = {};
	char szBaseLink[768] = {};
	snprintf( szNested, sizeof( szNested ), "%s/nested", szBase );
	snprintf( szFile, sizeof( szFile ), "%s/nested/file.bin", szBase );
	snprintf( szOutside, sizeof( szOutside ), "%s_outside.bin", szBase );
	snprintf( szLink, sizeof( szLink ), "%s/nested/link.bin", szBase );
	snprintf( szTargetLink, sizeof( szTargetLink ), "%s/nested/target-link.bin", szBase );
	snprintf( szRelativeLink, sizeof( szRelativeLink ), "%s/nested/relative-link.bin", szBase );
	snprintf( szBrokenLink, sizeof( szBrokenLink ), "%s/nested/broken-link.bin", szBase );
	snprintf( szBrokenBeforeLink, sizeof( szBrokenBeforeLink ), "%s/nested/broken-before-parent", szBase );
	snprintf( szFileBeforeLink, sizeof( szFileBeforeLink ), "%s/nested/file-before-parent", szBase );
	snprintf( szAbsoluteBeforeLink, sizeof( szAbsoluteBeforeLink ), "%s/nested/absolute-before-parent", szBase );
	snprintf( szCycleBeforeLink, sizeof( szCycleBeforeLink ), "%s/nested/cycle-before-parent", szBase );
	snprintf( szValidParentLink, sizeof( szValidParentLink ), "%s/valid-parent-link", szBase );
	snprintf( szCycleA, sizeof( szCycleA ), "%s/nested/cycle-a", szBase );
	snprintf( szCycleB, sizeof( szCycleB ), "%s/nested/cycle-b", szBase );
	snprintf( szChainA, sizeof( szChainA ), "%s/nested/chain-a", szBase );
	snprintf( szChainB, sizeof( szChainB ), "%s/nested/chain-b", szBase );
	snprintf( szAncestorCycle, sizeof( szAncestorCycle ), "%s/nested/ancestor-cycle", szBase );
	snprintf( szEscapeLink, sizeof( szEscapeLink ), "%s/nested/escape-link", szBase );
	snprintf( szPrivateLink, sizeof( szPrivateLink ), "%s/private-link", szBase );
	snprintf( szOwnerLink, sizeof( szOwnerLink ), "%s/owner-link", szBase );
	snprintf( szCapacityLink, sizeof( szCapacityLink ), "%s/capacity-link", szBase );
	snprintf( szTrailingFileLink, sizeof( szTrailingFileLink ), "%s/nested/trailing-file-link", szBase );
	snprintf( szLongDirectoryAlias, sizeof( szLongDirectoryAlias ), "%s/nested/long-directory-alias", szBase );
	snprintf( szPrivateDir, sizeof( szPrivateDir ), "%s/.sir", szBase );
	snprintf( szPrivateFile, sizeof( szPrivateFile ), "%s/.sir/private.bin", szBase );
	snprintf( szUpperPrivateDir, sizeof( szUpperPrivateDir ), "%s/.SIR", szBase );
	snprintf( szUpperPrivateFile, sizeof( szUpperPrivateFile ), "%s/.SIR/private.bin", szBase );
	snprintf( szOwnerFile, sizeof( szOwnerFile ), "%s/.OWNER.LOCK", szBase );
	snprintf( szRelativeDirLink, sizeof( szRelativeDirLink ), "%s/relative-junction", szBase );
	snprintf( szOtherFile, sizeof( szOtherFile ), "%s/nested/other.bin", szBase );
	snprintf( szAlternateDir, sizeof( szAlternateDir ), "%s/alternate", szBase );
	snprintf( szAlternateFile, sizeof( szAlternateFile ), "%s/alternate/cross.bin", szBase );
	snprintf( szLinkDir, sizeof( szLinkDir ), "%s/junction", szBase );
	snprintf( szBaseLink, sizeof( szBaseLink ), "%s_link", szBase );
#if defined( _WIN32 )
	sirRootRequire( CreateDirectoryA( szNested, nullptr ), "mkdir nested" );
	sirRootRequire( CreateDirectoryA( szAlternateDir, nullptr ), "mkdir alternate" );
#else
	sirRootRequire( mkdir( szNested, 0700 ) == 0, "mkdir nested" );
	sirRootRequire( mkdir( szAlternateDir, 0700 ) == 0, "mkdir alternate" );
#endif
	sirRootWriteFile( szFile, "ROOTED" );
	sirRootWriteFile( szOtherFile, "OTHER!" );
	sirRootWriteFile( szAlternateFile, "ALT" );
	sirRootWriteFile( szOutside, "OUTSIDE" );

	SIRPlatformRootDirectory root;
	SIRPlatformFile file;
	sirRootRequire( !root.isOpen(), "initially closed" );
	sirRootRequire( root.openRead( "nested/file.bin", &file ) == SIRFileResult::FileClosed, "read before root open" );
	sirRootRequire( root.openRoot( szBase ) == SIRFileResult::FileOk, "root open" );
	sirRootRequire( root.isOpen(), "open state" );
	sirRootRequire( root.openRoot( szBase ) == SIRFileResult::FileInvalidArgument, "double root open" );
	sirRootRequire( root.openRead( "nested/file.bin", &file ) == SIRFileResult::FileOk, "nested rooted file" );
	sirRootRequire( file.isOpen(), "file opened" );
	sirRootRequire( root.openRead( "nested/file.bin", &file ) == SIRFileResult::FileInvalidArgument, "target already open" );
	uint64_t nBytes = 0;
	sirRootRequire( file.getSize( &nBytes ) == SIRFileResult::FileOk && nBytes == 6, "file size" );
	char szData[7] = {};
	sirRootRequire( file.readAt( 0, szData, 6, &nBytes ) == SIRFileResult::FileOk && nBytes == 6, "read retained handle" );
	sirRootRequire( strcmp( szData, "ROOTED" ) == 0, "expected bytes" );

	const char *szDenied[] = { "",
	                           "/etc/passwd",
	                           "../escape",
	                           "nested/../outside",
	                           "nested/./file.bin",
	                           "nested//file.bin",
	                           "nested/file.bin/",
	                           "nested\\file.bin",
	                           "nested/file.bin:stream",
	                           "nested/file.bin.",
	                           "CON.txt",
	                           "nul.txt",
	                           "COM\xc2\xb9",
	                           "com\xc2\xb2.txt",
	                           "COM\xc2\xb3",
	                           "LPT\xc2\xb9",
	                           "lpt\xc2\xb2.txt",
	                           "LPT\xc2\xb3",
	                           "nested/%2e%2e",
	                           "nested/file.bin ",
	                           "nested/?",
	                           "C:/Windows" };
	SIRPlatformFile rejected;
	for ( uint32_t i = 0; i < sizeof( szDenied ) / sizeof( szDenied[0] ); ++i ) {
		sirRootRequire( root.openRead( szDenied[i], &rejected ) == SIRFileResult::FileInvalidArgument, "deny malformed relative path" );
		sirRootRequire( !rejected.isOpen(), "denied leaves destination closed" );
	}
	char szTooLong[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES + 1] = {};
	memset( szTooLong, 'a', SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES );
	sirRootRequire( root.openRead( szTooLong, &rejected ) == SIRFileResult::FileInvalidArgument, "deny overlong relative path" );
	sirRootRequire( root.openRead( "nested", &rejected ) == SIRFileResult::FileAccessDenied, "deny directory target" );
	sirRootRequire( root.openRead( "missing/file.bin", &rejected ) == SIRFileResult::FileNotFound, "missing intermediate" );
	sirRootRequire( root.openRead( "nested/missing.bin", &rejected ) == SIRFileResult::FileNotFound, "missing final" );

#if defined( _WIN32 )
	const bool bFileLink = CreateSymbolicLinkA( szLink, szOutside, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
	const bool bTargetLink = CreateSymbolicLinkA( szTargetLink, szFile, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
	const bool bDirLink =
	    CreateSymbolicLinkA( szLinkDir, szNested, SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
	const bool bRootLink =
	    CreateSymbolicLinkA( szBaseLink, szBase, SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE ) != 0;
#else
	const bool bFileLink = symlink( szOutside, szLink ) == 0;
	const bool bTargetLink = symlink( szFile, szTargetLink ) == 0;
	const bool bDirLink = symlink( szNested, szLinkDir ) == 0;
	const bool bRootLink = symlink( szBase, szBaseLink ) == 0;
#endif
#if defined( _WIN32 )
	// Hosted Windows agents may lack SeCreateSymbolicLinkPrivilege and Developer
	// Mode. The symlink tests run when the fixtures can be constructed.
	if ( !bFileLink || !bTargetLink || !bDirLink || !bRootLink ) {
		fprintf( stderr, "rooted directory: Windows symlink fixtures unavailable; reparse checks skipped\n" );
	}
#else
	sirRootRequire( bFileLink && bTargetLink && bDirLink && bRootLink, "symlink fixtures created" );
#endif
#if defined( _WIN32 )
	char szUnsupportedTarget[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nUnsupportedBytes = 0;
	uint64_t nUnsupportedDevice = 0, nUnsupportedFileId = 0;
	bool bUnsupportedDirectory = false, bUnsupportedLink = false;
	sirRootRequire( root.resolveRead( "nested/link.bin", false, szUnsupportedTarget, sizeof( szUnsupportedTarget ), &nUnsupportedBytes,
									 &nUnsupportedDevice, &nUnsupportedFileId, &bUnsupportedDirectory, &bUnsupportedLink ) == SIRFileResult::FileUnsupported,
					"Windows target resolution remains explicitly unsupported" );
	SIRPlatformFile unsupportedFile;
	sirRootRequire( root.openReadResolved( "nested/link.bin", "nested/file.bin", false, 0, 0, &unsupportedFile ) == SIRFileResult::FileUnsupported,
					"Windows resolved open remains explicitly unsupported" );
	sirRootFoundEntry unsupportedFound{};
	sirRootRequire( root.enumerateResolved( "junction", "nested", false, 0, 0, sirRootFindFile, &unsupportedFound ) == SIRFileResult::FileUnsupported,
					"Windows resolved enumeration remains explicitly unsupported" );
#else
	sirRootRequire( symlink( "file.bin", szRelativeLink ) == 0, "create relative internal file link" );
	sirRootRequire( symlink( "missing.bin", szBrokenLink ) == 0, "create broken link" );
	sirRootRequire( symlink( "missing/../file.bin", szBrokenBeforeLink ) == 0, "create broken component before parent traversal" );
	sirRootRequire( symlink( "file.bin/../other.bin", szFileBeforeLink ) == 0, "create file component before parent traversal" );
	sirRootRequire( symlink( "/tmp/absolute-link/../file.bin", szAbsoluteBeforeLink ) == 0, "create absolute link before parent traversal" );
	sirRootRequire( symlink( "cycle-b", szCycleA ) == 0 && symlink( "cycle-a", szCycleB ) == 0, "create cycle links" );
	sirRootRequire( symlink( "cycle-a/../file.bin", szCycleBeforeLink ) == 0, "create cyclic component before parent traversal" );
	sirRootRequire( symlink( "chain-b", szChainA ) == 0 && symlink( "file.bin", szChainB ) == 0, "create internal link chain" );
	sirRootRequire( symlink( ".", szAncestorCycle ) == 0, "create directory ancestor cycle" );
	sirRootRequire( symlink( "../../outside.bin", szEscapeLink ) == 0, "create relative outside link" );
	sirRootRequire( symlink( "nested", szRelativeDirLink ) == 0, "create relative internal directory link" );
	sirRootRequire( symlink( "nested/../nested/file.bin", szValidParentLink ) == 0, "create valid in-root parent traversal" );
	sirRootRequire( mkdir( szPrivateDir, 0700 ) == 0, "create hidden project directory" );
	sirRootWriteFile( szPrivateFile, "PRIVATE" );
	sirRootRequire( mkdir( szUpperPrivateDir, 0700 ) == 0, "create case-variant private project directory" );
	sirRootWriteFile( szUpperPrivateFile, "PRIVATE" );
	sirRootWriteFile( szOwnerFile, "OWNER" );
	sirRootRequire( symlink( ".SIR/private.bin", szPrivateLink ) == 0, "create case-variant private namespace link" );
	sirRootRequire( symlink( ".OWNER.LOCK", szOwnerLink ) == 0, "create case-variant owner-lock link" );
	sirRootRequire( symlink( "alternate/cross.bin", szCapacityLink ) == 0, "create link longer than output capacity" );
	sirRootRequire( symlink( "file.bin/", szTrailingFileLink ) == 0, "create link with regular file and trailing slash" );
	sirRootRequire( symlink( ".", szLongDirectoryAlias ) == 0, "create long logical alias to short directory target" );
	char szResolved[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nResolved = 0;
	uint64_t nDevice = 0, nFileId = 0;
	bool bDirectory = false, bEncounteredLink = false;
	sirRootRequire( root.resolveRead( "nested/relative-link.bin", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk &&
						bEncounteredLink && !bDirectory && SIRStringView( szResolved, nResolved ).equals( "nested/file.bin" ),
					"resolve relative internal file link" );
	sirRootRequire( root.resolveRead( "nested/chain-a", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk &&
						bEncounteredLink && SIRStringView( szResolved, nResolved ).equals( "nested/file.bin" ),
					"resolve bounded internal link chain" );
	sirRootRequire( root.resolveRead( "relative-junction/file.bin", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk &&
						bEncounteredLink && SIRStringView( szResolved, nResolved ).equals( "nested/file.bin" ),
					"resolve directory link with remaining path components" );
	SIRPlatformFile resolvedFile;
	sirRootRequire( root.openReadResolved( "nested/relative-link.bin", SIRStringView( szResolved, nResolved ), false, nDevice, nFileId, &resolvedFile ) ==
					SIRFileResult::FileUnsupported,
					"resolved open remains unavailable without pinned identity" );
	sirRootRequire( root.resolveRead( "nested/broken-link.bin", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileNotFound,
					"broken target fails closed" );
	sirRootRequire( root.resolveRead( "nested/broken-before-parent", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId,
								 &bDirectory, &bEncounteredLink ) == SIRFileResult::FileNotFound,
					"broken component cannot disappear before dotdot" );
	sirRootRequire( root.resolveRead( "nested/file-before-parent", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId,
								 &bDirectory, &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"file component cannot disappear before dotdot" );
	sirRootRequire( root.resolveRead( "nested/absolute-before-parent", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId,
								 &bDirectory, &bEncounteredLink ) == SIRFileResult::FileUnsupported,
					"absolute link cannot disappear before dotdot" );
	sirRootRequire( root.resolveRead( "nested/cycle-a", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"cycle is bounded and rejected" );
	sirRootRequire( root.resolveRead( "nested/cycle-before-parent", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"cycle cannot disappear before dotdot" );
	sirRootRequire( root.resolveRead( "nested/ancestor-cycle/ancestor-cycle/file.bin", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId,
								 &bDirectory, &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"directory ancestor cycle is rejected" );
	sirRootRequire( root.resolveRead( "nested/escape-link", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"outside-root relative target is rejected" );
	sirRootRequire( root.resolveRead( "valid-parent-link", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk &&
						SIRStringView( szResolved, nResolved ).equals( "nested/file.bin" ),
					"legitimate in-root directory dotdot is supported" );
	sirRootRequire( root.resolveRead( "nested/trailing-file-link", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId,
								 &bDirectory, &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"trailing slash in link payload requires a directory target" );
	char szAliasOutput[7]{};
	uint32_t nAliasBytes = 0;
	uint64_t nAliasDevice = 0, nAliasFileId = 0;
	bool bAliasDirectory = false, bAliasLink = false;
	sirRootRequire( root.resolveRead( "nested/long-directory-alias", false, szAliasOutput, sizeof( szAliasOutput ), &nAliasBytes, &nAliasDevice,
								 &nAliasFileId, &bAliasDirectory, &bAliasLink ) == SIRFileResult::FileOk &&
					SIRStringView( szAliasOutput, nAliasBytes ).equals( "nested" ) && bAliasDirectory && bAliasLink,
				"longer logical alias resolves into smaller output buffer" );
	char szSmallOutput[16] = "KEEP123";
	uint32_t nSmallBytes = 17;
	uint64_t nSmallDevice = 29, nSmallFileId = 31;
	bool bSmallDirectory = true, bSmallLink = false;
	sirRootRequire( root.resolveRead( "capacity-link", false, szSmallOutput, sizeof( szSmallOutput ), &nSmallBytes, &nSmallDevice, &nSmallFileId,
								 &bSmallDirectory, &bSmallLink ) == SIRFileResult::FileInvalidArgument,
					"expanded path exceeding output capacity is rejected" );
	sirRootRequire( strcmp( szSmallOutput, "KEEP123" ) == 0 && nSmallBytes == 17 && nSmallDevice == 29 && nSmallFileId == 31 && bSmallDirectory &&
					!bSmallLink,
					"capacity error leaves path and identity outputs unchanged" );
	char szDeepDirectory[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nDeepDirectoryBytes = 0;
	for ( uint32_t i = 0; i < 350; ++i ) {
		if ( i ) {
			szDeepDirectory[nDeepDirectoryBytes++] = '/';
		}
		szDeepDirectory[nDeepDirectoryBytes++] = 'a';
	}
	sirRootRequire( root.createDirectory( SIRStringView( szDeepDirectory, nDeepDirectoryBytes ), true ) == SIRFileResult::FileOk,
	                "create deep destination for resolver-size limit" );
	char szDeepLink[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	memcpy( szDeepLink, szDeepDirectory, nDeepDirectoryBytes );
	memcpy( szDeepLink + nDeepDirectoryBytes, "/link", 5 );
	const uint32_t nDeepLinkBytes = nDeepDirectoryBytes + 5;
	sirRootRequire( root.createLink( SIRStringView( szDeepLink, nDeepLinkBytes ), "nested/file.bin" ) == SIRFileResult::FileInvalidArgument,
	                "link creation rejects relative payload larger than resolver limit" );
	for ( uint32_t nEnd = nDeepDirectoryBytes; nEnd; ) {
		sirRootRequire( root.remove( SIRStringView( szDeepDirectory, nEnd ) ) == SIRFileResult::FileOk,
		                "remove deep resolver-size fixture directory" );
		while ( nEnd && szDeepDirectory[nEnd - 1] != '/' ) {
			--nEnd;
		}
		if ( nEnd ) {
			--nEnd;
		}
	}
	char szMaxDirectory[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nMaxDirectoryBytes = 0;
	for ( uint32_t i = 0; i < 512; ++i ) {
		if ( i ) {
			szMaxDirectory[nMaxDirectoryBytes++] = '/';
		}
		szMaxDirectory[nMaxDirectoryBytes++] = 'b';
	}
	sirRootRequire( nMaxDirectoryBytes == SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES - 1 &&
				root.createDirectory( SIRStringView( szMaxDirectory, nMaxDirectoryBytes ), true ) == SIRFileResult::FileOk,
				"create maximum-length intermediate directory" );
	char szMaxDirectoryLink[768]{};
	snprintf( szMaxDirectoryLink, sizeof( szMaxDirectoryLink ), "%s/max-path-link", szBase );
	sirRootRequire( symlink( szMaxDirectory, szMaxDirectoryLink ) == 0, "create link to maximum-length directory" );
	char szBoundsOutput[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES] = "UNCHANGED";
	uint32_t nBoundsBytes = 71;
	uint64_t nBoundsDevice = 73, nBoundsFileId = 79;
	bool bBoundsDirectory = true, bBoundsLink = false;
	sirRootRequire( root.resolveRead( "max-path-link/file", false, szBoundsOutput, sizeof( szBoundsOutput ), &nBoundsBytes, &nBoundsDevice,
								 &nBoundsFileId, &bBoundsDirectory, &bBoundsLink ) == SIRFileResult::FileInvalidArgument,
				"reject candidate exceeding maximum intermediate path capacity" );
	sirRootRequire( strcmp( szBoundsOutput, "UNCHANGED" ) == 0 && nBoundsBytes == 71 && nBoundsDevice == 73 && nBoundsFileId == 79 &&
					bBoundsDirectory && !bBoundsLink,
				"intermediate capacity error leaves outputs unchanged" );
	unlink( szMaxDirectoryLink );
	for ( uint32_t nEnd = nMaxDirectoryBytes; nEnd; ) {
		sirRootRequire( root.remove( SIRStringView( szMaxDirectory, nEnd ) ) == SIRFileResult::FileOk,
				"remove maximum-length path fixture directory" );
		while ( nEnd && szMaxDirectory[nEnd - 1] != '/' ) {
			--nEnd;
		}
		if ( nEnd ) {
			--nEnd;
		}
	}
	sirRootRequire( root.resolveRead( "nested/link.bin", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileUnsupported,
					"absolute target is explicitly unsupported" );
	sirRootRequire( root.resolveRead( "private-link", true, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileAccessDenied,
					"private namespace alias is rejected before target access" );
	sirRootRequire( root.resolveRead( "owner-link", true, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk && SIRStringView( szResolved, nResolved ).equals( ".OWNER.LOCK" ),
					"project-private policy permits temp owner-lock name" );
	sirRootRequire( root.resolveRead( "owner-link", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink, true ) == SIRFileResult::FileAccessDenied,
					"owner-lock policy hides case-insensitive temp owner-lock name" );
	sirRootRequire( root.resolveRead( "private-link", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink, true ) == SIRFileResult::FileOk && SIRStringView( szResolved, nResolved ).equals( ".SIR/private.bin" ),
					"owner-lock policy permits project-private directory name" );
	sirRootRequire( root.resolveRead( "relative-junction", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk &&
						bDirectory && SIRStringView( szResolved, nResolved ).equals( "nested" ),
					"resolve relative internal directory link" );
	sirRootFoundEntry found{};
	sirRootRequire( root.enumerateResolved( "relative-junction", SIRStringView( szResolved, nResolved ), false, nDevice, nFileId, sirRootFindFile, &found ) ==
					SIRFileResult::FileUnsupported,
					"resolved enumeration remains unavailable without pinned identity" );
	sirRootRequire( root.resolveRead( "nested/relative-link.bin", false, szResolved, sizeof( szResolved ), &nResolved, &nDevice, &nFileId, &bDirectory,
								 &bEncounteredLink ) == SIRFileResult::FileOk,
					"resolve before replacing link" );
	sirRootRequire( unlink( szRelativeLink ) == 0 && symlink( "other.bin", szRelativeLink ) == 0, "replace link with a different target" );
	sirRootRequire( root.openReadResolved( "nested/relative-link.bin", SIRStringView( szResolved, nResolved ), false, nDevice, nFileId, &resolvedFile ) ==
					SIRFileResult::FileUnsupported,
					"resolved open remains unavailable after link replacement" );
	sirRootRequire( root.openRead( "nested/relative-link.bin", &resolvedFile ) == SIRFileResult::FileAccessDenied, "legacy open remains nofollow" );
#endif
	if ( bFileLink ) {
		sirRootRequire( root.openRead( "nested/link.bin", &rejected ) == SIRFileResult::FileAccessDenied, "deny final symlink" );
		sirRootSymlinkEnumeration enumeration{};
		sirRootRequire( root.enumerate( "nested", sirRootFindSymlink, &enumeration ) == SIRFileResult::FileOk, "enumerate symlink metadata" );
		sirRootRequire( enumeration.bFound && enumeration.bSymlink, "enumeration identifies symlink without following it" );
	}
	if ( bTargetLink ) {
		sirRootRequire( root.removeLink( "nested/target-link.bin" ) == SIRFileResult::FileOk, "unlink symlink itself" );
		SIRFileInfo targetInfo{};
		sirRootRequire( root.query( "nested/file.bin", &targetInfo ) == SIRFileResult::FileOk, "target remains available after unlink" );
	}
#if defined( _WIN32 )
	sirRootRequire( root.createLink( "nested/generated.bin", "nested/file.bin" ) == SIRFileResult::FileUnsupported, "link creation explicitly unsupported on Windows" );
#else
	sirRootRequire( root.createLink( "nested/generated.bin", "nested/file.bin" ) == SIRFileResult::FileOk, "create rooted internal link" );
	sirRootRequire( root.openRead( "nested/generated.bin", &rejected ) == SIRFileResult::FileAccessDenied, "new link stays blocked by nofollow open" );
	sirRootRequire( root.removeLink( "nested/generated.bin" ) == SIRFileResult::FileOk, "remove generated link without following it" );
	sirRootRequire( root.createLink( "nested/cross-link", "alternate/cross.bin" ) == SIRFileResult::FileOk,
					"create relative link across sibling directories" );
	char szCrossResolved[SIR_PLATFORM_ROOTED_MAX_RELATIVE_BYTES]{};
	uint32_t nCrossBytes = 0;
	uint64_t nCrossDevice = 0, nCrossFileId = 0;
	bool bCrossDirectory = false, bCrossLink = false;
	sirRootRequire( root.resolveRead( "nested/cross-link", false, szCrossResolved, sizeof( szCrossResolved ), &nCrossBytes, &nCrossDevice,
								 &nCrossFileId, &bCrossDirectory, &bCrossLink ) == SIRFileResult::FileOk &&
						SIRStringView( szCrossResolved, nCrossBytes ).equals( "alternate/cross.bin" ),
					"resolve generated sibling-directory link" );
	sirRootRequire( root.removeLink( "nested/cross-link" ) == SIRFileResult::FileOk, "remove generated sibling link" );
#endif
	if ( bDirLink ) {
		sirRootRequire( root.openRead( "junction/file.bin", &rejected ) == SIRFileResult::FileAccessDenied, "deny symlink directory" );
	}
	if ( bRootLink ) {
		SIRPlatformRootDirectory linkedRoot;
		sirRootRequire( linkedRoot.openRoot( szBaseLink ) == SIRFileResult::FileAccessDenied, "deny linked root" );
	}

	sirRootRequire( root.close() == SIRFileResult::FileOk, "close root" );
	sirRootRequire( root.close() == SIRFileResult::FileOk, "double close root" );
	sirRootRequire( file.isOpen(), "file survives root close" );
	memset( szData, 0, sizeof( szData ) );
	sirRootRequire( file.readAt( 0, szData, 6, &nBytes ) == SIRFileResult::FileOk && strcmp( szData, "ROOTED" ) == 0,
	                "open file retains independent native handle" );
	sirRootRequire( file.close() == SIRFileResult::FileOk, "close file" );

#if defined( _WIN32 )
	if ( bFileLink ) {
		DeleteFileA( szLink );
	}
	if ( bTargetLink ) {
		DeleteFileA( szTargetLink );
	}
	if ( bDirLink ) {
		RemoveDirectoryA( szLinkDir );
	}
	if ( bRootLink ) {
		RemoveDirectoryA( szBaseLink );
	}
	DeleteFileA( szFile );
	DeleteFileA( szOtherFile );
	DeleteFileA( szAlternateFile );
	DeleteFileA( szOutside );
	RemoveDirectoryA( szNested );
	RemoveDirectoryA( szAlternateDir );
	RemoveDirectoryA( szBase );
#else
	unlink( szLink );
	unlink( szTargetLink );
	unlink( szRelativeLink );
	unlink( szBrokenLink );
	unlink( szBrokenBeforeLink );
	unlink( szFileBeforeLink );
	unlink( szAbsoluteBeforeLink );
	unlink( szCycleBeforeLink );
	unlink( szValidParentLink );
	unlink( szCycleA );
	unlink( szCycleB );
	unlink( szChainA );
	unlink( szChainB );
	unlink( szAncestorCycle );
	unlink( szEscapeLink );
	unlink( szPrivateLink );
	unlink( szOwnerLink );
	unlink( szCapacityLink );
	unlink( szTrailingFileLink );
	unlink( szLongDirectoryAlias );
	unlink( szRelativeDirLink );
	unlink( szLinkDir );
	unlink( szBaseLink );
	unlink( szFile );
	unlink( szOtherFile );
	unlink( szAlternateFile );
	unlink( szPrivateFile );
	unlink( szUpperPrivateFile );
	unlink( szOwnerFile );
	rmdir( szPrivateDir );
	rmdir( szUpperPrivateDir );
	unlink( szOutside );
	rmdir( szNested );
	rmdir( szAlternateDir );
	rmdir( szBase );
#endif
	return 0;
}
