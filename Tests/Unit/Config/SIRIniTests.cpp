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

#include <Core/Platform/Shared/File/SIRPlatformFileSystem.h>
#include <Core/Config/Formats/INI/SIRIni.h>
#include <Core/Config/SIRConfigAtomicFile.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

struct SIRIniTestSink
{
	char szText[2048];
	uint32_t nWritten;
	uint32_t nFailAfter;
};
static sirConfigResult_t sirIniTestWrite( void *pContext, const uint8_t *pBytes, uint64_t nBytes ) noexcept
{
	SIRIniTestSink *pSink = ( SIRIniTestSink * )pContext;
	if ( pSink->nWritten + nBytes >= sizeof( pSink->szText ) ||
	     ( pSink->nFailAfter != 0 && pSink->nWritten + nBytes > pSink->nFailAfter ) ) {
		return ConfigIoError;
	}
	memcpy( pSink->szText + pSink->nWritten, pBytes, ( size_t )nBytes );
	pSink->nWritten += ( uint32_t )nBytes;
	pSink->szText[pSink->nWritten] = 0;
	return ConfigOk;
}

static sirConfigResult_t sirIniTestParse( const char *pszText, const SIRConfigLimits& limits, const SIRIniStorage& storage,
                                          SIRIniParseResult *pResult ) noexcept
{
	const SIRConfigInput input = { ( const uint8_t * )pszText, strlen( pszText ), {} };
	return SIRIniCodec::parse( input, limits, storage, pResult );
}

int main( void )
{
	SIRIniEntry szEntries[6] = {};
	char szValues[6 * 128] = {};
	SIRIniStorage storage = { szEntries, 6, szValues, 128, sizeof( szValues ) };
	SIRConfigLimits limits = {};
	limits.nMaxInputBytes = 1024;
	limits.nMaxScalarBytes = 127;
	limits.nMaxRowBytes = 256;
	limits.nMaxNodes = 6;
	SIRIniParseResult result = {};
	const char *pszInput = "; Comment\r\n[CVars]\r\nr.alpha = \"a\\n\\t\\\"b\\\\c\" ; comment\r\nr.gamma = 12.5\n";
	assert( sirIniTestParse( pszInput, limits, storage, &result ) == ConfigOk );
	assert( result.nCount == 2 );
	assert( strcmp( szEntries[0].szSection, "CVars" ) == 0 && strcmp( szEntries[0].szKey, "r.alpha" ) == 0 );
	assert( szEntries[0].nValueBytes == 7 && memcmp( szEntries[0].pszValue, "a\n\t\"b\\c", 7 ) == 0 );
	assert( strcmp( szEntries[1].pszValue, "12.5" ) == 0 );
	SIRIniTestSink sink = {};
	const SIRConfigSink writer = { &sink, sirIniTestWrite };
	assert( SIRIniCodec::write( szEntries, result.nCount, writer, sizeof( sink.szText ) - 1 ) == ConfigOk );
	assert( strcmp( sink.szText, "[CVars]\nr.alpha = \"a\\n\\t\\\"b\\\\c\"\nr.gamma = \"12.5\"\n" ) == 0 );
	assert( sirIniTestParse( sink.szText, limits, storage, &result ) == ConfigOk );
	assert( result.nCount == 2 && szEntries[0].nValueBytes == 7 );

	assert( sirIniTestParse( "[CVars]\nr.foo=1\nR.FOO=2\n", limits, storage, &result ) == ConfigDuplicateKey );
	assert( result.diagnostic.nLine == 3 );
	assert( sirIniTestParse( "[CVars]\nr.foo=\"unclosed\n", limits, storage, &result ) == ConfigSyntaxError );
	assert( sirIniTestParse( "[CVars]\nr.foo=\"bad\\q\"\n", limits, storage, &result ) == ConfigSyntaxError );
	assert( sirIniTestParse( "[CVars]\nr.foo=\"x\"extra\n", limits, storage, &result ) == ConfigSyntaxError );
	assert( sirIniTestParse( "[CVars]\nr.foo=2\r\n[]\n", limits, storage, &result ) == ConfigSyntaxError );
	assert( sirIniTestParse( "broken", limits, storage, &result ) == ConfigSyntaxError );
	const uint8_t szInvalidUtf8[] = { '[', 'C', 'V', 'a', 'r', 's', ']', '\n', 'x', '=', 0xc0, 0xaf, '\n' };
	assert( SIRIniCodec::parse( { szInvalidUtf8, sizeof( szInvalidUtf8 ), {} }, limits, storage, &result ) == ConfigInvalidEncoding );
	const uint8_t szNul[] = { 'x', '=', '1', 0, '\n' };
	assert( SIRIniCodec::parse( { szNul, sizeof( szNul ), {} }, limits, storage, &result ) == ConfigInvalidEncoding );
	limits.nMaxInputBytes = 4;
	assert( sirIniTestParse( "[CVars]", limits, storage, &result ) == ConfigLimitExceeded );
	limits.nMaxInputBytes = 1024;
	assert( SIRIniCodec::write( szEntries, 2, writer, 3 ) == ConfigLimitExceeded );

	const char *pszTarget = "sir-p5-archive-unit.ini";
	const char *pszTemporary = "sir-p5-archive-unit.tmp";
	SIRPlatformFileSystem::removeFile( pszTemporary );
	SIRPlatformFileSystem::removeFile( pszTarget );
	SIRConfigAtomicFile atomic;
	assert( atomic.open( pszTarget, pszTemporary, 1024 ) == ConfigOk );
	const char *pszOld = "[CVars]\nr.alpha = \"old\"\n";
	const SIRConfigSink fileSink = atomic.getSink();
	assert( fileSink.pfnWrite( fileSink.pContext, ( const uint8_t * )pszOld, strlen( pszOld ) ) == ConfigOk );
	assert( atomic.commit() == ConfigOk );
	uint8_t szFile[256] = {};
	uint32_t nRead = 0;
	assert( SIRConfigAtomicFile::read( pszTarget, szFile, sizeof( szFile ), &nRead ) == ConfigOk );
	assert( nRead == strlen( pszOld ) && memcmp( szFile, pszOld, nRead ) == 0 );
	assert( atomic.open( pszTarget, pszTemporary, 3 ) == ConfigOk );
	assert( fileSink.pfnWrite( fileSink.pContext, ( const uint8_t * )pszOld, strlen( pszOld ) ) == ConfigLimitExceeded );
	assert( atomic.commit() == ConfigIoError );
	memset( szFile, 0, sizeof( szFile ) );
	assert( SIRConfigAtomicFile::read( pszTarget, szFile, sizeof( szFile ), &nRead ) == ConfigOk );
	assert( nRead == strlen( pszOld ) && memcmp( szFile, pszOld, nRead ) == 0 );
	assert( atomic.open( pszTarget, pszTemporary, 1024 ) == ConfigOk );
	SIRConfigAtomicFile denied;
	assert( denied.open( pszTarget, pszTemporary, 1024 ) == ConfigIoError );
	atomic.cancel();
	assert( SIRPlatformFileSystem::removeFile( pszTarget ) == FileOk );
	return 0;
}
