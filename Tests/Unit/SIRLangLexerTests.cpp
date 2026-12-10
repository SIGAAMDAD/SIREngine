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

#include <Scripting/Language/SIRLangLexer.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static SIRLangSourceView sourceFromCString( const char *pszSource ) noexcept
{
	return { ( const uint8_t * )pszSource, ( uint32_t )strlen( pszSource ) };
}

static SIRLangToken expectToken( SIRLangLexer *pLexer, sirLangTokenKind_t eExpected, const char *pszText ) noexcept
{
	const SIRLangToken token = SIRLangLexerNext( pLexer );
	if ( token.eKind != eExpected ) {
		fprintf( stderr, "kind mismatch at %u:%u: expected %u, got %u (error %u)\n", token.nLine, token.nColumn, ( unsigned )eExpected,
		         ( unsigned )token.eKind, ( unsigned )token.eError );
		assert( token.eKind == eExpected );
	}
	if ( pszText != nullptr ) {
		const uint32_t nExpectedBytes = ( uint32_t )strlen( pszText );
		assert( token.nLength == nExpectedBytes );
		assert( memcmp( pLexer->source.pBytes + token.nOffset, pszText, nExpectedBytes ) == 0 );
	}
	return token;
}

static void testModernTokens( void ) noexcept
{
	static constexpr char szSource[] = "schema PlayerState {\n"
	                                   "    condition bank Flags : u32 { Dead; Sprinting; }\n"
	                                   "    field u16 Health;\n"
	                                   "}\n"
	                                   "behavior Player uses PlayerState {\n"
	                                   "    on event DamageTaken(u16 amount) returns void {\n"
	                                   "        var next = amount;\n"
	                                   "        if (next == 0u16) { this.Dead = ON; }\n"
	                                   "        switch (next) { case 1u16: { break; } default: { break; } }\n"
	                                   "    }\n"
	                                   "}\n";
	SIRLangLexer lexer = {};
	SIRLangLexerInit( &lexer, sourceFromCString( szSource ) );
	expectToken( &lexer, LangTokenKeyword, "schema" );
	expectToken( &lexer, LangTokenIdentifier, "PlayerState" );
	expectToken( &lexer, LangTokenPunctuation, "{" );
	expectToken( &lexer, LangTokenKeyword, "condition" );
	expectToken( &lexer, LangTokenKeyword, "bank" );
	bool bSawReturns = false;
	bool bSawEvent = false;
	bool bSawSwitch = false;
	bool bSawThis = false;
	uint32_t nBlocks = 1;
	for ( uint32_t i = 0; i < 256; ++i ) {
		const SIRLangToken token = SIRLangLexerNext( &lexer );
		assert( token.eKind != LangTokenIndent && token.eKind != LangTokenDedent && token.eKind != LangTokenNewline &&
		        token.eKind != LangTokenError );
		if ( token.eKind == LangTokenEnd ) {
			break;
		}
		if ( token.eKind == LangTokenPunctuation && token.nLength == 1 && lexer.source.pBytes[token.nOffset] == '{' ) {
			++nBlocks;
		}
		if ( token.eKind == LangTokenKeyword ) {
			const char *pszStart = ( const char * )lexer.source.pBytes + token.nOffset;
			bSawReturns |= token.nLength == 7 && memcmp( pszStart, "returns", 7 ) == 0;
			bSawEvent |= token.nLength == 5 && memcmp( pszStart, "event", 5 ) == 0;
			bSawSwitch |= token.nLength == 6 && memcmp( pszStart, "switch", 6 ) == 0;
			bSawThis |= token.nLength == 4 && memcmp( pszStart, "this", 4 ) == 0;
		}
	}
	assert( bSawReturns && bSawEvent && bSawSwitch && bSawThis );
	assert( nBlocks == 8 );
	assert( SIRLangLexerNext( &lexer ).eKind == LangTokenEnd );
	assert( SIRLangIsKeyword( ( const uint8_t * )"function", 8 ) );
	assert( !SIRLangIsKeyword( ( const uint8_t * )"fn", 2 ) );
	assert( !SIRLangIsKeyword( ( const uint8_t * )"self", 4 ) );
}

static void testStringsAndComments( void ) noexcept
{
	static constexpr char pszSource[] = "# header\r\nnum 0xFF 1.5e-2f32 5u16 // inline\r\n"
	                                    "\ttext \"escaped \\\"quote\\\"\"\r\n";
	SIRLangLexer lexer = {};
	SIRLangLexerInit( &lexer, sourceFromCString( pszSource ) );
	const SIRLangToken first = expectToken( &lexer, LangTokenIdentifier, "num" );
	assert( first.nLine == 2 && first.nColumn == 1 );
	expectToken( &lexer, LangTokenNumber, "0xFF" );
	expectToken( &lexer, LangTokenNumber, "1.5e-2f32" );
	expectToken( &lexer, LangTokenNumber, "5u16" );
	const SIRLangToken text = expectToken( &lexer, LangTokenIdentifier, "text" );
	assert( text.nLine == 3 && text.nColumn == 2 );
	expectToken( &lexer, LangTokenString, "\"escaped \\\"quote\\\"\"" );
	expectToken( &lexer, LangTokenEnd, "" );
}

static void testUTF8AndInvalidSource( void ) noexcept
{
	const uint8_t szValid[] = { 'a', 0xc3, 0xa9, '\r', '\n' };
	SIRLangLexer lexer = {};
	SIRLangLexerInit( &lexer, { szValid, sizeof( szValid ) } );
	const SIRLangToken unicode = expectToken( &lexer, LangTokenIdentifier, "a\xc3\xa9" );
	assert( unicode.nLength == 3 && unicode.nColumn == 1 );
	const SIRLangToken end = expectToken( &lexer, LangTokenEnd, "" );
	assert( end.nLine == 2 && end.nColumn == 1 );
	const uint8_t szInvalid[] = { 0xed, 0xa0, 0x80 };
	SIRLangLexerInit( &lexer, { szInvalid, sizeof( szInvalid ) } );
	const SIRLangToken bad = SIRLangLexerNext( &lexer );
	assert( bad.eKind == LangTokenError && bad.eError == LangLexInvalidUtf8 );
	SIRLangLexerInit( &lexer, { nullptr, 1 } );
	const SIRLangToken nullSource = SIRLangLexerNext( &lexer );
	assert( nullSource.eKind == LangTokenError && nullSource.eError == LangLexInvalidSource );
	assert( SIRLangLexerNext( &lexer ).eKind == LangTokenEnd );
	SIRLangLexerInit( &lexer, sourceFromCString( "\"unterminated\n" ) );
	const SIRLangToken unclosed = SIRLangLexerNext( &lexer );
	assert( unclosed.eKind == LangTokenError && unclosed.eError == LangLexUnterminatedString );
	assert( SIRLangLexerNext( &lexer ).eKind == LangTokenEnd );
}

int main( void )
{
	testModernTokens();
	testStringsAndComments();
	testUTF8AndInvalidSource();
	puts( "SIRLang modern lexer: PASS" );
	return 0;
}
