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

#include <Scripting/Language/SIRLangSemantic.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static constexpr uint32_t SIR_LANG_TEST_NO_NODE = UINT32_MAX;

struct SIRLangSemanticFixture
{
	char szSource[4096];
	SIRLangToken szTokens[256];
	SIRLangSyntaxNode szNodes[256];
	SIRLangParseDiagnostic szParseDiagnostics[16];
	SIRLangSemanticSymbol szSymbols[256];
	SIRLangSemanticDiagnostic szDiagnostics[128];
	SIRLangResolvedReference szReferences[256];
	SIRLangSyntaxTree tree;
	SIRLangSemanticOutput output;
	uint32_t nSourceBytes;
};
static void initializeFixture( SIRLangSemanticFixture *pFixture ) noexcept
{
	memset( pFixture, 0, sizeof( *pFixture ) );
	pFixture->tree.source = { ( const uint8_t * )pFixture->szSource, 0 };
	pFixture->tree.pTokens = pFixture->szTokens;
	pFixture->tree.nTokenCapacity = 256;
	pFixture->tree.pNodes = pFixture->szNodes;
	pFixture->tree.nNodeCapacity = 256;
	pFixture->tree.pDiagnostics = pFixture->szParseDiagnostics;
	pFixture->tree.nDiagnosticCapacity = 16;
	pFixture->output.pReferences = pFixture->szReferences;
	pFixture->output.nReferenceCapacity = 256;
	pFixture->output.pSymbols = pFixture->szSymbols;
	pFixture->output.nSymbolCapacity = 256;
	pFixture->output.pDiagnostics = pFixture->szDiagnostics;
	pFixture->output.nDiagnosticCapacity = 128;
}

static uint32_t addToken( SIRLangSemanticFixture *pFixture, const char *pszText ) noexcept
{
	const uint32_t iToken = pFixture->tree.nTokenCount++;
	const uint32_t nLength = ( uint32_t )strlen( pszText );
	assert( iToken < 256 && pFixture->nSourceBytes + nLength + 2 < sizeof( pFixture->szSource ) );
	const uint32_t nOffset = pFixture->nSourceBytes;
	memcpy( pFixture->szSource + nOffset, pszText, nLength );
	pFixture->nSourceBytes += nLength;
	pFixture->szSource[pFixture->nSourceBytes++] = ' ';
	pFixture->tree.source.nBytes = pFixture->nSourceBytes;
	sirLangTokenKind_t eKind = LangTokenIdentifier;
	if ( pszText[0] >= '0' && pszText[0] <= '9' ) {
		eKind = LangTokenNumber;
	}
	pFixture->szTokens[iToken] = { eKind, LangLexOk, nOffset, nLength, 1, nOffset + 1 };
	return iToken;
}

static void addTokens( SIRLangSemanticFixture *pFixture, const char *const *pszTokens, uint32_t nCount ) noexcept
{
	for ( uint32_t iToken = 0; iToken < nCount; ++iToken ) {
		addToken( pFixture, pszTokens[iToken] );
	}
}

static uint32_t newNode( SIRLangSemanticFixture *pFixture, sirLangSyntaxKind_t eKind, uint32_t iStart, uint32_t iEnd ) noexcept
{
	const uint32_t iNode = pFixture->tree.nNodeCount++;
	assert( iNode < 256 );
	pFixture->szNodes[iNode] = { eKind, iStart, iEnd, SIR_LANG_TEST_NO_NODE, SIR_LANG_TEST_NO_NODE, SIR_LANG_TEST_NO_NODE };
	return iNode;
}

static void appendChild( SIRLangSemanticFixture *pFixture, uint32_t iParent, uint32_t iChild ) noexcept
{
	assert( iParent < pFixture->tree.nNodeCount && iChild < pFixture->tree.nNodeCount );
	SIRLangSyntaxNode& parent = pFixture->szNodes[iParent];
	if ( parent.nFirstChild == SIR_LANG_TEST_NO_NODE ) {
		parent.nFirstChild = iChild;
	} else {
		pFixture->szNodes[parent.nLastChild].nNextSibling = iChild;
	}
	parent.nLastChild = iChild;
}

static sirLangSemanticError_t analyzeFixture( SIRLangSemanticFixture *pFixture ) noexcept
{
	return SIRLangAnalyze( &pFixture->tree, &pFixture->output );
}

static bool hasDiagnostic( const SIRLangSemanticFixture *pFixture, sirLangSemanticError_t eError ) noexcept
{
	for ( uint32_t iDiag = 0; iDiag < pFixture->output.nDiagnosticCount; ++iDiag ) {
		if ( pFixture->szDiagnostics[iDiag].eError == eError ) {
			return true;
		}
	}
	return false;
}

// Test ASTs use the exact indexed child-link, source-span and token contracts
// emitted by SIRLangParse; no private semantic analyzer internals are exposed.
static void buildBehaviorFixture( SIRLangSemanticFixture *pFixture ) noexcept
{
	initializeFixture( pFixture );
	static constexpr const char *s_pszWords[] = {
	    "schema", "GuardState", ":", "Health", ":",    "u16", "Alerted", ":", "bool",   "behavior", "SIRGuard",
	    "uses",   "GuardState", ":", "fn",     "get",  "(",   "amount",  ":", "u16",    ")",        "-",
	    ">",      "u16",        ":", "let",    "next", ":",   "u16",     "=", "amount", "return",   "next" };
	addTokens( pFixture, s_pszWords, sizeof( s_pszWords ) / sizeof( s_pszWords[0] ) );
	const uint32_t iRoot = newNode( pFixture, LangSyntaxModule, 0, 33 );
	const uint32_t iSchema = newNode( pFixture, LangSyntaxSchema, 0, 9 );
	const uint32_t iSchemaBlock = newNode( pFixture, LangSyntaxBlock, 2, 9 );
	const uint32_t iHealth = newNode( pFixture, LangSyntaxField, 3, 6 );
	const uint32_t iHealthType = newNode( pFixture, LangSyntaxType, 5, 6 );
	const uint32_t iAlerted = newNode( pFixture, LangSyntaxField, 6, 9 );
	const uint32_t iAlertedType = newNode( pFixture, LangSyntaxType, 8, 9 );
	const uint32_t iBehavior = newNode( pFixture, LangSyntaxBehavior, 9, 33 );
	const uint32_t iUses = newNode( pFixture, LangSyntaxType, 12, 13 );
	const uint32_t iBehaviorBlock = newNode( pFixture, LangSyntaxBlock, 13, 33 );
	const uint32_t iFunction = newNode( pFixture, LangSyntaxFunction, 14, 33 );
	const uint32_t iParameter = newNode( pFixture, LangSyntaxParameter, 17, 20 );
	const uint32_t iParameterType = newNode( pFixture, LangSyntaxType, 19, 20 );
	const uint32_t iReturnType = newNode( pFixture, LangSyntaxType, 23, 24 );
	const uint32_t iFunctionBlock = newNode( pFixture, LangSyntaxBlock, 24, 33 );
	const uint32_t iLet = newNode( pFixture, LangSyntaxLet, 25, 31 );
	const uint32_t iLocalType = newNode( pFixture, LangSyntaxType, 28, 29 );
	const uint32_t iParameterUse = newNode( pFixture, LangSyntaxName, 30, 31 );
	const uint32_t iReturn = newNode( pFixture, LangSyntaxReturn, 31, 33 );
	const uint32_t iLocalUse = newNode( pFixture, LangSyntaxName, 32, 33 );
	appendChild( pFixture, iRoot, iSchema );
	appendChild( pFixture, iRoot, iBehavior );
	appendChild( pFixture, iSchema, iSchemaBlock );
	appendChild( pFixture, iSchemaBlock, iHealth );
	appendChild( pFixture, iSchemaBlock, iAlerted );
	appendChild( pFixture, iHealth, iHealthType );
	appendChild( pFixture, iAlerted, iAlertedType );
	appendChild( pFixture, iBehavior, iUses );
	appendChild( pFixture, iBehavior, iBehaviorBlock );
	appendChild( pFixture, iBehaviorBlock, iFunction );
	appendChild( pFixture, iFunction, iParameter );
	appendChild( pFixture, iFunction, iReturnType );
	appendChild( pFixture, iFunction, iFunctionBlock );
	appendChild( pFixture, iParameter, iParameterType );
	appendChild( pFixture, iFunctionBlock, iLet );
	appendChild( pFixture, iFunctionBlock, iReturn );
	appendChild( pFixture, iLet, iLocalType );
	appendChild( pFixture, iLet, iParameterUse );
	appendChild( pFixture, iReturn, iLocalUse );
	pFixture->tree.nRoot = iRoot;
}

static void testLocalScopesAndTypes( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	assert( analyzeFixture( &fixture ) == LangSemanticOk );
	assert( fixture.output.nDiagnosticCount == 0 );
	assert( fixture.output.nSymbolCount == 7 );
	assert( fixture.output.nResolvedReferences >= 2 );
	assert( fixture.output.nReferenceCount == fixture.output.nResolvedReferences );
	bool bParameterBound = false;
	for ( uint32_t iRef = 0; iRef < fixture.output.nReferenceCount; ++iRef ) {
		const SIRLangResolvedReference& ref = fixture.output.pReferences[iRef];
		if ( ref.iUseNode == 17 && ref.iDeclarationNode == 11 && ref.eValue == LangValueU16 ) {
			bParameterBound = true;
		}
	}
	assert( bParameterBound );
	assert( !fixture.output.bTruncated );
}

static void testUseBeforeDeclaration( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	// Make the initializer refer to next, before next is entered in scope.
	fixture.szTokens[30].nOffset = fixture.szTokens[32].nOffset;
	fixture.szTokens[30].nLength = fixture.szTokens[32].nLength;
	assert( analyzeFixture( &fixture ) == LangSemanticUnknownSymbol );
	assert( hasDiagnostic( &fixture, LangSemanticUnknownSymbol ) );
}

static void testUnknownReturnType( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	// Swap the declared return type from u16 to an unregistered name.
	fixture.szTokens[23].nOffset = fixture.szTokens[12].nOffset;
	fixture.szTokens[23].nLength = fixture.szTokens[12].nLength;
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidReturn );
	// GuardState is a valid nominal type but a u16 return is incompatible.
	assert( hasDiagnostic( &fixture, LangSemanticInvalidReturn ) );
}

static void testUnknownLocalType( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	fixture.szTokens[28].nOffset = fixture.szTokens[26].nOffset;
	fixture.szTokens[28].nLength = fixture.szTokens[26].nLength;
	assert( analyzeFixture( &fixture ) == LangSemanticUnknownType );
	assert( hasDiagnostic( &fixture, LangSemanticUnknownType ) );
}

static void testDuplicateDeclaration( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	const uint32_t iSchemaBlock = fixture.szNodes[1].nFirstChild;
	const uint32_t iDuplicate = newNode( &fixture, LangSyntaxField, 3, 6 );
	appendChild( &fixture, iSchemaBlock, iDuplicate );
	assert( analyzeFixture( &fixture ) == LangSemanticDuplicateSymbol );
}

static void testWrongAssignmentType( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	const uint32_t iFnBlock = fixture.szNodes[10].nLastChild;
	const uint32_t iAssignment = newNode( &fixture, LangSyntaxAssignment, 31, 33 );
	const uint32_t iName = newNode( &fixture, LangSyntaxName, 32, 33 );
	const uint32_t iLiteral = newNode( &fixture, LangSyntaxLiteral, 8, 9 );
	// bool is a type keyword and not a literal; use a numeric token with a
	// different width by substituting the token for the expression.
	const uint32_t iNumber = addToken( &fixture, "12u8" );
	fixture.szNodes[iLiteral].nStartToken = iNumber;
	fixture.szNodes[iLiteral].nEndToken = iNumber + 1;
	appendChild( &fixture, iAssignment, iName );
	appendChild( &fixture, iAssignment, iLiteral );
	appendChild( &fixture, iFnBlock, iAssignment );
	assert( analyzeFixture( &fixture ) == LangSemanticTypeMismatch );
	assert( hasDiagnostic( &fixture, LangSemanticTypeMismatch ) );
}

static void testIntegerWidthAndSuffix( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	initializeFixture( &fixture );
	static constexpr const char *s_pszWords[] = { "fn",  "f", "(", ")",  "-", ">",     "u8",     ":",
	                                              "let", "x", ":", "u8", "=", "256u8", "return", "x" };
	addTokens( &fixture, s_pszWords, sizeof( s_pszWords ) / sizeof( s_pszWords[0] ) );
	const uint32_t iModule = newNode( &fixture, LangSyntaxModule, 0, 16 );
	const uint32_t iFn = newNode( &fixture, LangSyntaxFunction, 0, 16 );
	const uint32_t iReturnType = newNode( &fixture, LangSyntaxType, 6, 7 );
	const uint32_t iBlock = newNode( &fixture, LangSyntaxBlock, 7, 16 );
	const uint32_t iLet = newNode( &fixture, LangSyntaxLet, 8, 14 );
	const uint32_t iLocalType = newNode( &fixture, LangSyntaxType, 11, 12 );
	const uint32_t iNumber = newNode( &fixture, LangSyntaxLiteral, 13, 14 );
	const uint32_t iReturn = newNode( &fixture, LangSyntaxReturn, 14, 16 );
	const uint32_t iName = newNode( &fixture, LangSyntaxName, 15, 16 );
	appendChild( &fixture, iModule, iFn );
	appendChild( &fixture, iFn, iReturnType );
	appendChild( &fixture, iFn, iBlock );
	appendChild( &fixture, iBlock, iLet );
	appendChild( &fixture, iBlock, iReturn );
	appendChild( &fixture, iLet, iLocalType );
	appendChild( &fixture, iLet, iNumber );
	appendChild( &fixture, iReturn, iName );
	fixture.tree.nRoot = iModule;
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidLiteral );

	uint8_t *pValue = ( uint8_t * )fixture.tree.source.pBytes + fixture.szTokens[13].nOffset;
	memcpy( pValue, "255u8", 5 );
	assert( analyzeFixture( &fixture ) == LangSemanticOk );
	assert( fixture.output.nDiagnosticCount == 0 );
	memcpy( pValue, "254i8", 5 );
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidLiteral );
	memcpy( pValue, "127i8", 5 );
	assert( analyzeFixture( &fixture ) == LangSemanticTypeMismatch );
}

static void testForwardSchemaFlags( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	initializeFixture( &fixture );
	static constexpr const char *s_pszWords[] = {
	    "behavior", "SIRGuard", "uses",   "FlagsSchema", ":",           "fn", "run",       "(",    ")",     ":", "when", "this",   ".",
	    "Alerted",  ":",     "return", "schema",      "FlagsSchema", ":",  "condition", "bank", "Flags", ":", "u16",  "Alerted" };
	addTokens( &fixture, s_pszWords, sizeof( s_pszWords ) / sizeof( s_pszWords[0] ) );
	const uint32_t iRoot = newNode( &fixture, LangSyntaxModule, 0, 25 );
	const uint32_t iBehavior = newNode( &fixture, LangSyntaxBehavior, 0, 16 );
	const uint32_t iUses = newNode( &fixture, LangSyntaxType, 3, 4 );
	const uint32_t iBehaviorBlock = newNode( &fixture, LangSyntaxBlock, 4, 16 );
	const uint32_t iFn = newNode( &fixture, LangSyntaxFunction, 5, 16 );
	const uint32_t iFnBlock = newNode( &fixture, LangSyntaxBlock, 9, 16 );
	const uint32_t iWhen = newNode( &fixture, LangSyntaxWhen, 10, 16 );
	const uint32_t iMember = newNode( &fixture, LangSyntaxMember, 11, 14 );
	const uint32_t iSelf = newNode( &fixture, LangSyntaxName, 11, 12 );
	const uint32_t iWhenBlock = newNode( &fixture, LangSyntaxBlock, 14, 16 );
	const uint32_t iReturn = newNode( &fixture, LangSyntaxReturn, 15, 16 );
	const uint32_t iSchema = newNode( &fixture, LangSyntaxSchema, 16, 25 );
	const uint32_t iSchemaBlock = newNode( &fixture, LangSyntaxBlock, 18, 25 );
	const uint32_t iBank = newNode( &fixture, LangSyntaxConditionBank, 19, 25 );
	const uint32_t iBankType = newNode( &fixture, LangSyntaxType, 23, 24 );
	const uint32_t iFlag = newNode( &fixture, LangSyntaxField, 24, 25 );
	appendChild( &fixture, iRoot, iBehavior );
	appendChild( &fixture, iRoot, iSchema );
	appendChild( &fixture, iBehavior, iUses );
	appendChild( &fixture, iBehavior, iBehaviorBlock );
	appendChild( &fixture, iBehaviorBlock, iFn );
	appendChild( &fixture, iFn, iFnBlock );
	appendChild( &fixture, iFnBlock, iWhen );
	appendChild( &fixture, iWhen, iMember );
	appendChild( &fixture, iWhen, iWhenBlock );
	appendChild( &fixture, iMember, iSelf );
	appendChild( &fixture, iWhenBlock, iReturn );
	appendChild( &fixture, iSchema, iSchemaBlock );
	appendChild( &fixture, iSchemaBlock, iBank );
	appendChild( &fixture, iBank, iBankType );
	appendChild( &fixture, iBank, iFlag );
	fixture.tree.nRoot = iRoot;
	assert( analyzeFixture( &fixture ) == LangSemanticOk );
	assert( fixture.output.nDiagnosticCount == 0 );
	bool bResolvedFlag = false;
	for ( uint32_t iRef = 0; iRef < fixture.output.nReferenceCount; ++iRef ) {
		const SIRLangResolvedReference& ref = fixture.output.pReferences[iRef];
		if ( ref.iUseNode == iMember && ref.iDeclarationNode == iFlag && ref.eValue == LangValueBool ) {
			bResolvedFlag = true;
		}
	}
	assert( bResolvedFlag );
}

static void testExternalTypeRegistry( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	initializeFixture( &fixture );
	static constexpr const char *s_pszWords[] = { "fn", "process", "(", "item", ":", "EntityID", ")", ":", "return" };
	addTokens( &fixture, s_pszWords, sizeof( s_pszWords ) / sizeof( s_pszWords[0] ) );
	const uint32_t iRoot = newNode( &fixture, LangSyntaxModule, 0, 9 );
	const uint32_t iFunction = newNode( &fixture, LangSyntaxFunction, 0, 9 );
	const uint32_t iParameter = newNode( &fixture, LangSyntaxParameter, 3, 6 );
	const uint32_t iParameterType = newNode( &fixture, LangSyntaxType, 5, 6 );
	const uint32_t iBlock = newNode( &fixture, LangSyntaxBlock, 7, 9 );
	const uint32_t iReturn = newNode( &fixture, LangSyntaxReturn, 8, 9 );
	appendChild( &fixture, iRoot, iFunction );
	appendChild( &fixture, iFunction, iParameter );
	appendChild( &fixture, iFunction, iBlock );
	appendChild( &fixture, iParameter, iParameterType );
	appendChild( &fixture, iBlock, iReturn );
	fixture.tree.nRoot = iRoot;
	assert( analyzeFixture( &fixture ) == LangSemanticUnknownType );
	const SIRLangExternalSymbol szExternals[] = { { "EntityID", LangSymbolType, LangValueOther } };
	fixture.output.pExternals = szExternals;
	fixture.output.nExternalCount = 1;
	assert( analyzeFixture( &fixture ) == LangSemanticOk );
	assert( fixture.output.nReferenceCount == 1 );
	assert( fixture.output.pReferences[0].iUseNode == iParameterType );
	assert( fixture.output.pReferences[0].iDeclarationNode == SIR_LANG_INVALID_INDEX );
}

static void testInvalidGlobalState( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	initializeFixture( &fixture );
	static constexpr const char *s_pszWords[] = { "let", "value", ":", "i32", "=", "4i32" };
	addTokens( &fixture, s_pszWords, sizeof( s_pszWords ) / sizeof( s_pszWords[0] ) );
	const uint32_t iRoot = newNode( &fixture, LangSyntaxModule, 0, 6 );
	const uint32_t iLet = newNode( &fixture, LangSyntaxLet, 0, 6 );
	const uint32_t iType = newNode( &fixture, LangSyntaxType, 3, 4 );
	const uint32_t iLiteral = newNode( &fixture, LangSyntaxLiteral, 5, 6 );
	appendChild( &fixture, iRoot, iLet );
	appendChild( &fixture, iLet, iType );
	appendChild( &fixture, iLet, iLiteral );
	fixture.tree.nRoot = iRoot;
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidGlobal );
}

static void testDuplicateParameterAndReferenceBudget( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	const uint32_t iDuplicatedParameter = newNode( &fixture, LangSyntaxParameter, 17, 20 );
	const uint32_t iFn = 10;
	appendChild( &fixture, iFn, iDuplicatedParameter );
	assert( analyzeFixture( &fixture ) == LangSemanticDuplicateSymbol );

	buildBehaviorFixture( &fixture );
	fixture.output.nReferenceCapacity = 1;
	assert( analyzeFixture( &fixture ) == LangSemanticCapacity );
	assert( fixture.output.bTruncated );
}

static void testCapacityAndBadTree( void ) noexcept
{
	SIRLangSemanticFixture fixture = {};
	buildBehaviorFixture( &fixture );
	fixture.output.nSymbolCapacity = 2;
	assert( analyzeFixture( &fixture ) == LangSemanticCapacity );
	assert( fixture.output.bTruncated );
	buildBehaviorFixture( &fixture );
	fixture.szNodes[0].nFirstChild = UINT32_MAX - 1;
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidTree );
	buildBehaviorFixture( &fixture );
	fixture.tree.nDiagnosticCount = 1;
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidInput );
	buildBehaviorFixture( &fixture );
	fixture.szNodes[1].nNextSibling = 1;
	assert( analyzeFixture( &fixture ) == LangSemanticInvalidTree );
}

int main( void )
{
	testLocalScopesAndTypes();
	testUseBeforeDeclaration();
	testUnknownReturnType();
	testUnknownLocalType();
	testDuplicateDeclaration();
	testWrongAssignmentType();
	testIntegerWidthAndSuffix();
	testForwardSchemaFlags();
	testExternalTypeRegistry();
	testInvalidGlobalState();
	testDuplicateParameterAndReferenceBudget();
	testCapacityAndBadTree();
	puts( "SIR-Lang semantic regression tests passed" );
	return 0;
}
