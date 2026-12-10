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

#include <Core/VFS/SIRVFSPath.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static void sirVFSRequire( bool bResult )
{
	if ( !bResult ) {
		abort();
	}
}

static void sirVFSTestOk( const char *pszInput, const char *pszExpected )
{
	SIRVFSPathData path = {};
	sirVFSRequire( SIRVFSPath::normalize( pszInput, ( uint32_t )strlen( pszInput ), &path ) == VfsPathOk );
	sirVFSRequire( strcmp( path.szPath, pszExpected ) == 0 );
	sirVFSRequire( path.nLength == strlen( pszExpected ) );
}

static void sirVFSTestFailure( const char *pszInput, uint32_t nInputBytes, sirVFSPathResult_t eExpected )
{
	SIRVFSPathData path = {};
	strcpy( path.szPath, "unchanged" );
	const sirVFSPathResult_t actual = SIRVFSPath::normalize( pszInput, nInputBytes, &path );
	if ( actual != eExpected ) {
		fprintf( stderr, "Failed: %s got %u expected %u\n", pszInput, ( unsigned )actual, ( unsigned )eExpected );
	}
	sirVFSRequire( actual == eExpected );
	sirVFSRequire( strcmp( path.szPath, "unchanged" ) == 0 );
}

int main( void )
{
	sirVFSTestOk( "game:/foo/bar", "game:/foo/bar" );
	sirVFSTestOk( "GAME:/foo//./bar/", "game:/foo/bar" );
	sirVFSTestOk( "user:/save\\slot1", "user:/save/slot1" );
	sirVFSTestOk( "project:/a/b/../c", "project:/a/c" );
	sirVFSTestOk( "engine:/", "engine:/" );
	sirVFSTestOk( "mods:/textures/\xc3\xa9", "mods:/textures/\xc3\xa9" );
	sirVFSTestOk( "user:/a/..", "user:/" );
	sirVFSTestFailure( "game:/../../escape", ( uint32_t )strlen( "game:/../../escape" ), VfsPathForbidden );
	sirVFSTestFailure( "user:/../secret", ( uint32_t )strlen( "user:/../secret" ), VfsPathForbidden );
	sirVFSTestFailure( "C:\\Windows", ( uint32_t )strlen( "C:\\Windows" ), VfsPathInvalidNamespace );
	sirVFSTestFailure( "//server/share", ( uint32_t )strlen( "//server/share" ), VfsPathInvalidNamespace );
	sirVFSTestFailure( "game:/CON.txt", ( uint32_t )strlen( "game:/CON.txt" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/COM1", ( uint32_t )strlen( "game:/COM1" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/COM\xc2\xb9", ( uint32_t )strlen( "game:/COM\xc2\xb9" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/com\xc2\xb2.txt", ( uint32_t )strlen( "game:/com\xc2\xb2.txt" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/COM\xc2\xb3", ( uint32_t )strlen( "game:/COM\xc2\xb3" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/LPT\xc2\xb9", ( uint32_t )strlen( "game:/LPT\xc2\xb9" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/lpt\xc2\xb2.txt", ( uint32_t )strlen( "game:/lpt\xc2\xb2.txt" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/LPT\xc2\xb3", ( uint32_t )strlen( "game:/LPT\xc2\xb3" ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/foo.", ( uint32_t )strlen( "game:/foo." ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/foo ", ( uint32_t )strlen( "game:/foo " ), VfsPathInvalidSegment );
	sirVFSTestFailure( "game:/a:b", ( uint32_t )strlen( "game:/a:b" ), VfsPathForbidden );
	sirVFSTestFailure( "game:/%2e%2e", ( uint32_t )strlen( "game:/%2e%2e" ), VfsPathForbidden );
	sirVFSTestFailure( "game://bad?", ( uint32_t )strlen( "game://bad?" ), VfsPathForbidden );
	const char szEmbeddedNul[] = { 'g', 'a', 'm', 'e', ':', '/', 'a', '\0', 'b' };
	sirVFSTestFailure( szEmbeddedNul, sizeof( szEmbeddedNul ), VfsPathInvalidEncoding );
	const char szOverlong[] = { 'g', 'a', 'm', 'e', ':', '/', ( char )0xc0, ( char )0xaf };
	sirVFSTestFailure( szOverlong, sizeof( szOverlong ), VfsPathInvalidEncoding );
	const char szSurrogate[] = { 'g', 'a', 'm', 'e', ':', '/', ( char )0xed, ( char )0xa0, ( char )0x80 };
	sirVFSTestFailure( szSurrogate, sizeof( szSurrogate ), VfsPathInvalidEncoding );
	const char szTooLong[SIR_VFS_MAX_PATH_BYTES] = {};
	sirVFSTestFailure( szTooLong, sizeof( szTooLong ), VfsPathTooLong );
	SIRVFSPathData path = {};
	sirVFSRequire( SIRVFSPath::normalize( nullptr, 3, &path ) == VfsPathInvalidArgument );
	sirVFSRequire( SIRVFSPath::normalize( "game:/a", 7, nullptr ) == VfsPathInvalidArgument );
	return 0;
}
