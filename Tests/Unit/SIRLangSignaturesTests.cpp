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

#include <Scripting/Language/SIRLangSignatures.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct SIRLangSignatureFixture
{
	char szSource[8192];
	SIRLangToken szTokens[128];
	SIRLangSyntaxNode szNodes[128];
	SIRLangParseDiagnostic szParseDiagnostics[16];
	SIRLangSemanticSymbol szSymbols[128];
	SIRLangResolvedReference szReferences[128];
	SIRLangSemanticDiagnostic szSemanticDiagnostics[64];
	SIRLangFunctionSignature szFunctions[32];
	SIRLangSignatureParameter szParameters[64];
	SIRLangResolvedCall szCalls[32];
	SIRLangTypeIdentity szTypes[128];
	SIRLangSignatureDiagnostic szSignatureDiagnostics[64];
	SIRLangSyntaxTree tree;
	SIRLangSemanticOutput semantic;
	SIRLangSignatureOutput signatures;
	uint32_t nSourceBytes;
	uint32_t iCall;
	uint32_t iCallee;
	uint32_t iArgument;
	uint32_t iCallerReturnType;
};
static void sirLangInitFixture( SIRLangSignatureFixture *pFixture ) noexcept
{
	memset( pFixture, 0, sizeof( *pFixture ) );
	pFixture->tree.pTokens = pFixture->szTokens;
	pFixture->tree.nTokenCapacity = 128;
	pFixture->tree.pNodes = pFixture->szNodes;
	pFixture->tree.nNodeCapacity = 128;
	pFixture->tree.pDiagnostics = pFixture->szParseDiagnostics;
	pFixture->tree.nDiagnosticCapacity = 16;
	pFixture->semantic.pSymbols = pFixture->szSymbols;
	pFixture->semantic.nSymbolCapacity = 128;
	pFixture->semantic.pReferences = pFixture->szReferences;
	pFixture->semantic.nReferenceCapacity = 128;
	pFixture->semantic.pDiagnostics = pFixture->szSemanticDiagnostics;
	pFixture->semantic.nDiagnosticCapacity = 64;
	pFixture->signatures.pFunctions = pFixture->szFunctions;
	pFixture->signatures.nFunctionCapacity = 32;
	pFixture->signatures.pParameters = pFixture->szParameters;
	pFixture->signatures.nParameterCapacity = 64;
	pFixture->signatures.pCalls = pFixture->szCalls;
	pFixture->signatures.nCallCapacity = 32;
	pFixture->signatures.pNodeTypes = pFixture->szTypes;
	pFixture->signatures.nNodeTypeCapacity = 128;
	pFixture->signatures.pDiagnostics = pFixture->szSignatureDiagnostics;
	pFixture->signatures.nDiagnosticCapacity = 64;
}

static uint32_t sirLangAddToken( SIRLangSignatureFixture *pFixture, const char *pszText ) noexcept
{
	const size_t nLength = strlen( pszText );
	assert( pFixture->tree.nTokenCount < 128 );
	assert( pFixture->nSourceBytes + nLength + 2 < sizeof( pFixture->szSource ) );
	const uint32_t iToken = pFixture->tree.nTokenCount++;
	const uint32_t nOffset = pFixture->nSourceBytes;
	memcpy( pFixture->szSource + nOffset, pszText, nLength );
	pFixture->nSourceBytes += ( uint32_t )nLength;
	pFixture->szSource[pFixture->nSourceBytes++] = ' ';
	pFixture->tree.source = { ( const uint8_t * )pFixture->szSource, pFixture->nSourceBytes };
	sirLangTokenKind_t eKind = LangTokenIdentifier;
	if ( pszText[0] >= '0' && pszText[0] <= '9' ) {
		eKind = LangTokenNumber;
	}
	pFixture->szTokens[iToken] = { eKind, LangLexOk, nOffset, ( uint32_t )nLength, 1, nOffset + 1 };
	return iToken;
}

static uint32_t sirLangAddNode( SIRLangSignatureFixture *pFixture, sirLangSyntaxKind_t eKind, uint32_t iStart, uint32_t iEnd ) noexcept
{
	assert( pFixture->tree.nNodeCount < 128 );
	const uint32_t iNode = pFixture->tree.nNodeCount++;
	pFixture->szNodes[iNode] = { eKind, iStart, iEnd, UINT32_MAX, UINT32_MAX, UINT32_MAX };
	return iNode;
}

static void sirLangAppendChild( SIRLangSignatureFixture *pFixture, uint32_t iParent, uint32_t iChild ) noexcept
{
	SIRLangSyntaxNode& parent = pFixture->szNodes[iParent];
	if ( parent.nFirstChild == UINT32_MAX ) {
		parent.nFirstChild = iChild;
	} else {
		pFixture->szNodes[parent.nLastChild].nNextSibling = iChild;
	}
	parent.nLastChild = iChild;
}

static void sirLangBuildForwardCall( SIRLangSignatureFixture *pFixture ) noexcept
{
	sirLangInitFixture( pFixture );
	static constexpr const char *s_pszWords[] = { "fn", "caller", "(",     "x", ":", "u16", ")",  "-",      ">", "u16",
	                                              ":",  "return", "later", "(", "x", ")",   "fn", "later",  "(", "v",
	                                              ":",  "u16",    ")",     "-", ">", "u16", ":",  "return", "v" };
	for ( uint32_t iWord = 0; iWord < sizeof( s_pszWords ) / sizeof( s_pszWords[0] ); ++iWord ) {
		sirLangAddToken( pFixture, s_pszWords[iWord] );
	}
	const uint32_t iRoot = sirLangAddNode( pFixture, LangSyntaxModule, 0, 29 );
	const uint32_t iCaller = sirLangAddNode( pFixture, LangSyntaxFunction, 0, 16 );
	const uint32_t iCallerParam = sirLangAddNode( pFixture, LangSyntaxParameter, 3, 6 );
	const uint32_t iCallerParamType = sirLangAddNode( pFixture, LangSyntaxType, 5, 6 );
	pFixture->iCallerReturnType = sirLangAddNode( pFixture, LangSyntaxType, 9, 10 );
	const uint32_t iCallerBlock = sirLangAddNode( pFixture, LangSyntaxBlock, 11, 16 );
	const uint32_t iReturn = sirLangAddNode( pFixture, LangSyntaxReturn, 11, 16 );
	pFixture->iCall = sirLangAddNode( pFixture, LangSyntaxCall, 12, 16 );
	pFixture->iCallee = sirLangAddNode( pFixture, LangSyntaxName, 12, 13 );
	pFixture->iArgument = sirLangAddNode( pFixture, LangSyntaxName, 14, 15 );
	const uint32_t iLater = sirLangAddNode( pFixture, LangSyntaxFunction, 16, 29 );
	const uint32_t iLaterParam = sirLangAddNode( pFixture, LangSyntaxParameter, 19, 22 );
	const uint32_t iLaterParamType = sirLangAddNode( pFixture, LangSyntaxType, 21, 22 );
	const uint32_t iLaterReturnType = sirLangAddNode( pFixture, LangSyntaxType, 25, 26 );
	const uint32_t iLaterBlock = sirLangAddNode( pFixture, LangSyntaxBlock, 27, 29 );
	const uint32_t iLaterReturn = sirLangAddNode( pFixture, LangSyntaxReturn, 27, 29 );
	const uint32_t iLaterValue = sirLangAddNode( pFixture, LangSyntaxName, 28, 29 );
	sirLangAppendChild( pFixture, iRoot, iCaller );
	sirLangAppendChild( pFixture, iRoot, iLater );
	sirLangAppendChild( pFixture, iCaller, iCallerParam );
	sirLangAppendChild( pFixture, iCaller, pFixture->iCallerReturnType );
	sirLangAppendChild( pFixture, iCaller, iCallerBlock );
	sirLangAppendChild( pFixture, iCallerParam, iCallerParamType );
	sirLangAppendChild( pFixture, iCallerBlock, iReturn );
	sirLangAppendChild( pFixture, iReturn, pFixture->iCall );
	sirLangAppendChild( pFixture, pFixture->iCall, pFixture->iCallee );
	sirLangAppendChild( pFixture, pFixture->iCall, pFixture->iArgument );
	sirLangAppendChild( pFixture, iLater, iLaterParam );
	sirLangAppendChild( pFixture, iLater, iLaterReturnType );
	sirLangAppendChild( pFixture, iLater, iLaterBlock );
	sirLangAppendChild( pFixture, iLaterParam, iLaterParamType );
	sirLangAppendChild( pFixture, iLaterBlock, iLaterReturn );
	sirLangAppendChild( pFixture, iLaterReturn, iLaterValue );
	pFixture->tree.nRoot = iRoot;
}

static sirLangSignatureError_t sirLangRunFixture( SIRLangSignatureFixture *pFixture ) noexcept
{
	const sirLangSemanticError_t eSemantic = SIRLangAnalyze( &pFixture->tree, &pFixture->semantic );
	if ( eSemantic != LangSemanticOk ) {
		fprintf( stderr, "Semantic fixture failure: %u\n", ( unsigned )eSemantic );
	}
	assert( eSemantic == LangSemanticOk );
	return SIRLangResolveSignatures( &pFixture->tree, &pFixture->semantic, &pFixture->signatures );
}

static bool sirLangHasError( const SIRLangSignatureFixture *pFixture, sirLangSignatureError_t eError ) noexcept
{
	for ( uint32_t iDiag = 0; iDiag < pFixture->signatures.nDiagnosticCount; ++iDiag ) {
		if ( pFixture->szSignatureDiagnostics[iDiag].eError == eError ) {
			return true;
		}
	}
	return false;
}

static void sirLangReplaceToken( SIRLangSignatureFixture *pFixture, uint32_t iToken, const char *pszReplacement ) noexcept
{
	const uint32_t iSource = sirLangAddToken( pFixture, pszReplacement );
	pFixture->szTokens[iToken] = pFixture->szTokens[iSource];
}

static void sirLangTestForwardCalls( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.signatures.nFunctionCount == 2 );
	assert( fixture.signatures.nParameterCount == 2 );
	assert( fixture.signatures.nCallCount == 1 );
	assert( fixture.szCalls[0].iCallNode == fixture.iCall );
	assert( fixture.szCalls[0].iDeclarationNode == 10 );
	assert( fixture.szCalls[0].result.eValue == LangValueU16 );
	assert( fixture.szCalls[0].nSignatureFingerprint != 0 );
	assert( fixture.szTypes[fixture.iCall].eValue == LangValueU16 );
	const uint64_t nFirstHash = fixture.szFunctions[1].nFingerprint;
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.szFunctions[1].nFingerprint == nFirstHash );
}

static void sirLangTestBadArgumentType( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangReplaceToken( &fixture, 14, "7u8" );
	fixture.szNodes[fixture.iArgument].eKind = LangSyntaxLiteral;
	assert( sirLangRunFixture( &fixture ) == LangSignatureArgumentType );
	assert( sirLangHasError( &fixture, LangSignatureArgumentType ) );
}

static void sirLangTestMissingArgument( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	fixture.szNodes[fixture.iCallee].nNextSibling = UINT32_MAX;
	fixture.szNodes[fixture.iCall].nLastChild = fixture.iCallee;
	assert( sirLangRunFixture( &fixture ) == LangSignatureArgumentCount );
}

static void sirLangTestBadReturnType( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangReplaceToken( &fixture, 9, "u8" );
	assert( sirLangRunFixture( &fixture ) == LangSignatureReturnType );
}

static void sirLangTestNamedArgument( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iNameToken = sirLangAddToken( &fixture, "v" );
	const uint32_t iNamed = sirLangAddNode( &fixture, LangSyntaxNamedArgument, iNameToken, iNameToken + 1 );
	fixture.szNodes[fixture.iCallee].nNextSibling = iNamed;
	fixture.szNodes[fixture.iCall].nLastChild = iNamed;
	fixture.szNodes[fixture.iArgument].nNextSibling = UINT32_MAX;
	sirLangAppendChild( &fixture, iNamed, fixture.iArgument );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
}

static void sirLangTestUnknownNamedArgument( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iNameToken = sirLangAddToken( &fixture, "missing" );
	const uint32_t iNamed = sirLangAddNode( &fixture, LangSyntaxNamedArgument, iNameToken, iNameToken + 1 );
	fixture.szNodes[fixture.iCallee].nNextSibling = iNamed;
	fixture.szNodes[fixture.iCall].nLastChild = iNamed;
	sirLangAppendChild( &fixture, iNamed, fixture.iArgument );
	assert( sirLangRunFixture( &fixture ) == LangSignatureUnknownArgument );
}

static void sirLangTestTypedExternal( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangReplaceToken( &fixture, 12, "native_answer" );
	const SIRLangExternalSymbol externalSymbol = { "native_answer", LangSymbolFunction, LangValueFunction };
	static constexpr sirLangValueKind_t s_szNativeTypes[] = { LangValueU16 };
	static constexpr const char *s_pszNativeNames[] = { "arg" };
	const SIRLangExternalSignature externalSignature = { "native_answer", s_szNativeTypes, s_pszNativeNames, 1, LangValueU16,
	                                                       0x1234,          0x5678 };
	fixture.semantic.pExternals = &externalSymbol;
	fixture.semantic.nExternalCount = 1;
	fixture.signatures.pExternals = &externalSignature;
	fixture.signatures.nExternalCount = 1;
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.signatures.nCallCount == 1 );
	assert( fixture.szCalls[0].nFunctionId == 0x1234 );
	assert( fixture.szCalls[0].nSignatureFingerprint == 0x5678 );
	assert( fixture.szCalls[0].iDeclarationNode == UINT32_MAX );
}

static void sirLangTestUntypedExternalAndCapacity( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangReplaceToken( &fixture, 12, "abs" );
	assert( sirLangRunFixture( &fixture ) == LangSignatureUntypedCallee );

	sirLangBuildForwardCall( &fixture );
	fixture.signatures.nCallCapacity = 0;
	assert( sirLangRunFixture( &fixture ) == LangSignatureCapacity );
	assert( fixture.signatures.bTruncated );

	sirLangBuildForwardCall( &fixture );
	fixture.signatures.nNodeTypeCapacity = 1;
	const sirLangSemanticError_t eSemantic = SIRLangAnalyze( &fixture.tree, &fixture.semantic );
	assert( eSemantic == LangSemanticOk );
	assert( SIRLangResolveSignatures( &fixture.tree, &fixture.semantic, &fixture.signatures ) == LangSignatureInvalidInput );
}

static void sirLangTestHexLiteral( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangReplaceToken( &fixture, 14, "0xFEu16" );
	fixture.szNodes[fixture.iArgument].eKind = LangSyntaxLiteral;
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.szTypes[fixture.iArgument].eValue == LangValueU16 );
}

static void sirLangTestDuplicateNamedArgument( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iName = sirLangAddToken( &fixture, "v" );
	const uint32_t iFirst = sirLangAddNode( &fixture, LangSyntaxNamedArgument, iName, iName + 1 );
	const uint32_t iSecond = sirLangAddNode( &fixture, LangSyntaxNamedArgument, iName, iName + 1 );
	const uint32_t iAdditional = sirLangAddNode( &fixture, LangSyntaxName, 14, 15 );
	fixture.szNodes[fixture.iCallee].nNextSibling = iFirst;
	fixture.szNodes[fixture.iCall].nLastChild = iSecond;
	sirLangAppendChild( &fixture, iFirst, fixture.iArgument );
	sirLangAppendChild( &fixture, iSecond, iAdditional );
	fixture.szNodes[iFirst].nNextSibling = iSecond;
	assert( sirLangRunFixture( &fixture ) == LangSignatureDuplicateArgument );
}

static void sirLangTestPositionalAfterNamed( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iName = sirLangAddToken( &fixture, "v" );
	const uint32_t iNamed = sirLangAddNode( &fixture, LangSyntaxNamedArgument, iName, iName + 1 );
	const uint32_t iPositional = sirLangAddNode( &fixture, LangSyntaxName, 14, 15 );
	fixture.szNodes[fixture.iCallee].nNextSibling = iNamed;
	fixture.szNodes[fixture.iCall].nLastChild = iPositional;
	sirLangAppendChild( &fixture, iNamed, fixture.iArgument );
	fixture.szNodes[iNamed].nNextSibling = iPositional;
	assert( sirLangRunFixture( &fixture ) == LangSignaturePositionalAfterNamed );
}

static void sirLangSetCompositeType( SIRLangSignatureFixture *pFixture, uint32_t iType, const char *pszElement ) noexcept
{
	const uint32_t iStart = sirLangAddToken( pFixture, "option" );
	sirLangAddToken( pFixture, "<" );
	sirLangAddToken( pFixture, pszElement );
	sirLangAddToken( pFixture, ">" );
	pFixture->szNodes[iType].nStartToken = iStart;
	pFixture->szNodes[iType].nEndToken = iStart + 4;
}

static void sirLangTestCompositeTypeIdentity( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangSetCompositeType( &fixture, 3, "u16" );
	sirLangSetCompositeType( &fixture, fixture.iCallerReturnType, "u16" );
	sirLangSetCompositeType( &fixture, 12, "u16" );
	sirLangSetCompositeType( &fixture, 13, "u16" );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.szFunctions[0].result.eValue == LangValueOther );
	assert( fixture.szFunctions[0].result.nFingerprint == fixture.szFunctions[1].result.nFingerprint );
	const uint64_t nIdentity = fixture.szFunctions[0].result.nFingerprint;

	sirLangSetCompositeType( &fixture, 12, "u32" );
	assert( sirLangRunFixture( &fixture ) == LangSignatureArgumentType );
	assert( fixture.szFunctions[0].result.nFingerprint == nIdentity );
}

static void sirLangTestTypedCallResultInLet( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iBlock = fixture.szNodes[1].nLastChild;
	const uint32_t iLet = fixture.szNodes[iBlock].nFirstChild;
	const uint32_t iTypeToken = sirLangAddToken( &fixture, "u8" );
	const uint32_t iType = sirLangAddNode( &fixture, LangSyntaxType, iTypeToken, iTypeToken + 1 );
	assert( iLet < fixture.tree.nNodeCount );
	fixture.szNodes[iLet].eKind = LangSyntaxLet;
	sirLangReplaceToken( &fixture, 11, "let" );
	fixture.szNodes[iLet].nFirstChild = iType;
	fixture.szNodes[iLet].nLastChild = fixture.iCall;
	fixture.szNodes[iType].nNextSibling = fixture.iCall;
	assert( sirLangRunFixture( &fixture ) == LangSignatureArgumentType );
}

static void sirLangTestInvalidNativeSignature( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const SIRLangExternalSignature bad = { "later", nullptr, nullptr, 1, LangValueU16, 1, 2 };
	fixture.signatures.pExternals = &bad;
	fixture.signatures.nExternalCount = 1;
	assert( sirLangRunFixture( &fixture ) == LangSignatureInvalidSignature );
}

static void sirLangTestCompositeExpressions( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iStart = sirLangAddToken( &fixture, "x" );
	sirLangAddToken( &fixture, "+" );
	sirLangAddToken( &fixture, "x" );
	fixture.szNodes[fixture.iArgument].eKind = LangSyntaxBinary;
	fixture.szNodes[fixture.iArgument].nStartToken = iStart;
	fixture.szNodes[fixture.iArgument].nEndToken = iStart + 3;
	const uint32_t iLeft = sirLangAddNode( &fixture, LangSyntaxName, iStart, iStart + 1 );
	const uint32_t iRight = sirLangAddNode( &fixture, LangSyntaxName, iStart + 2, iStart + 3 );
	sirLangAppendChild( &fixture, fixture.iArgument, iLeft );
	sirLangAppendChild( &fixture, fixture.iArgument, iRight );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.szTypes[fixture.iArgument].eValue == LangValueU16 );

	sirLangBuildForwardCall( &fixture );
	const uint32_t iUnaryToken = sirLangAddToken( &fixture, "+" );
	const uint32_t iOperand = sirLangAddNode( &fixture, LangSyntaxName, 14, 15 );
	fixture.szNodes[fixture.iArgument].eKind = LangSyntaxUnary;
	fixture.szNodes[fixture.iArgument].nStartToken = iUnaryToken;
	fixture.szNodes[fixture.iArgument].nEndToken = iUnaryToken + 1;
	sirLangAppendChild( &fixture, fixture.iArgument, iOperand );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );

	sirLangBuildForwardCall( &fixture );
	const uint32_t iGroupValue = sirLangAddNode( &fixture, LangSyntaxName, 14, 15 );
	fixture.szNodes[fixture.iArgument].eKind = LangSyntaxGroup;
	sirLangAppendChild( &fixture, fixture.iArgument, iGroupValue );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
}

static void sirLangTestExternalNamedArgument( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	sirLangReplaceToken( &fixture, 12, "native_answer" );
	const uint32_t iNamedToken = sirLangAddToken( &fixture, "arg" );
	const uint32_t iNamed = sirLangAddNode( &fixture, LangSyntaxNamedArgument, iNamedToken, iNamedToken + 1 );
	fixture.szNodes[fixture.iCallee].nNextSibling = iNamed;
	fixture.szNodes[fixture.iCall].nLastChild = iNamed;
	sirLangAppendChild( &fixture, iNamed, fixture.iArgument );
	const SIRLangExternalSymbol externalSymbol = { "native_answer", LangSymbolFunction, LangValueFunction };
	static constexpr sirLangValueKind_t s_szNativeTypes[] = { LangValueU16 };
	static constexpr const char *s_pszNativeNames[] = { "arg" };
	const SIRLangExternalSignature native = { "native_answer", s_szNativeTypes, s_pszNativeNames, 1, LangValueU16, 0x1234, 0x5678 };
	fixture.semantic.pExternals = &externalSymbol;
	fixture.semantic.nExternalCount = 1;
	fixture.signatures.pExternals = &native;
	fixture.signatures.nExternalCount = 1;
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
}

static void sirLangTestFunctionAndParameterCapacity( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	fixture.signatures.nFunctionCapacity = 1;
	assert( sirLangRunFixture( &fixture ) == LangSignatureCapacity );
	assert( fixture.signatures.bTruncated );

	sirLangBuildForwardCall( &fixture );
	fixture.signatures.nParameterCapacity = 1;
	assert( sirLangRunFixture( &fixture ) == LangSignatureCapacity );
	assert( fixture.signatures.bTruncated );
}

static void sirLangTestNestedCalls( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iInner = sirLangAddNode( &fixture, LangSyntaxCall, 12, 16 );
	const uint32_t iInnerCallee = sirLangAddNode( &fixture, LangSyntaxName, 12, 13 );
	const uint32_t iInnerArg = sirLangAddNode( &fixture, LangSyntaxName, 14, 15 );
	fixture.szNodes[fixture.iArgument].nNextSibling = UINT32_MAX;
	fixture.szNodes[fixture.iCallee].nNextSibling = iInner;
	fixture.szNodes[fixture.iCall].nLastChild = iInner;
	sirLangAppendChild( &fixture, iInner, iInnerCallee );
	sirLangAppendChild( &fixture, iInner, iInnerArg );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	assert( fixture.signatures.nCallCount == 2 );
	assert( fixture.szTypes[fixture.iCall].eValue == LangValueU16 );
}

static void sirLangTestLiteralKinds( void ) noexcept
{
	static constexpr const char *s_pszValues[] = { "1", "1.5f32", "true", "'atom'", "1.5" };
	for ( uint32_t iCase = 0; iCase < sizeof( s_pszValues ) / sizeof( s_pszValues[0] ); ++iCase ) {
		SIRLangSignatureFixture fixture = {};
		sirLangBuildForwardCall( &fixture );
		sirLangReplaceToken( &fixture, 14, s_pszValues[iCase] );
		fixture.szNodes[fixture.iArgument].eKind = LangSyntaxLiteral;
		if ( s_pszValues[iCase][0] == '\'' ) {
			fixture.szTokens[14].eKind = LangTokenString;
		}
		const sirLangSignatureError_t eExpected = iCase == 0 ? LangSignatureOk : LangSignatureArgumentType;
		assert( sirLangRunFixture( &fixture ) == eExpected );
		if ( iCase == 0 ) {
			assert( fixture.szTypes[fixture.iArgument].eValue == LangValueU16 );
		}
	}
}

static void sirLangTestWhenConditionReturnType( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iBlock = fixture.szNodes[1].nLastChild;
	const uint32_t iWhen = fixture.szNodes[iBlock].nFirstChild;
	const uint32_t iWhenBlock = sirLangAddNode( &fixture, LangSyntaxBlock, 15, 16 );
	fixture.szNodes[iWhen].eKind = LangSyntaxWhen;
	sirLangReplaceToken( &fixture, 11, "when" );
	sirLangAppendChild( &fixture, iWhen, iWhenBlock );
	assert( sirLangRunFixture( &fixture ) == LangSignatureArgumentType );
}

static void sirLangTestAssignmentTypedCall( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	const uint32_t iBlock = fixture.szNodes[1].nLastChild;
	const uint32_t iAssignment = fixture.szNodes[iBlock].nFirstChild;
	const uint32_t iLeft = sirLangAddNode( &fixture, LangSyntaxName, 14, 15 );
	fixture.szNodes[iAssignment].eKind = LangSyntaxAssignment;
	fixture.szNodes[iAssignment].nFirstChild = iLeft;
	fixture.szNodes[iAssignment].nLastChild = fixture.iCall;
	fixture.szNodes[iLeft].nNextSibling = fixture.iCall;
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
}

static void sirLangTestExternalDescriptorValidation( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	static constexpr sirLangValueKind_t s_szOneType[] = { LangValueU16 };
	static constexpr const char *s_pszOneName[] = { "arg" };
	static constexpr sirLangValueKind_t s_szTwoTypes[] = { LangValueU16, LangValueU16 };
	static constexpr const char *s_pszDuplicateNames[] = { "arg", "arg" };
	SIRLangExternalSignature szExternals[2] = { { "native", s_szOneType, s_pszOneName, 1, LangValueU16, 2, 3 },
	                                              { "native", s_szOneType, s_pszOneName, 1, LangValueU16, 4, 5 } };

	sirLangBuildForwardCall( &fixture );
	fixture.signatures.pExternals = szExternals;
	fixture.signatures.nExternalCount = 2;
	assert( sirLangRunFixture( &fixture ) == LangSignatureInvalidSignature );

	szExternals[0] = { "native", s_szTwoTypes, s_pszDuplicateNames, 2, LangValueU16, 2, 3 };
	sirLangBuildForwardCall( &fixture );
	fixture.signatures.pExternals = szExternals;
	fixture.signatures.nExternalCount = 1;
	assert( sirLangRunFixture( &fixture ) == LangSignatureInvalidSignature );

	szExternals[0] = { "native", s_szOneType, s_pszOneName, 1, LangValueOther, 2, 3 };
	assert( sirLangRunFixture( &fixture ) == LangSignatureInvalidSignature );

	static constexpr sirLangValueKind_t s_szVoid[] = { LangValueVoid };
	szExternals[0] = { "native", s_szVoid, s_pszOneName, 1, LangValueU16, 2, 3 };
	assert( sirLangRunFixture( &fixture ) == LangSignatureInvalidSignature );

	szExternals[0] = { nullptr, s_szOneType, s_pszOneName, 1, LangValueU16, 2, 3 };
	assert( sirLangRunFixture( &fixture ) == LangSignatureInvalidSignature );
}

int main( void )
{
	sirLangTestForwardCalls();
	sirLangTestBadArgumentType();
	sirLangTestMissingArgument();
	sirLangTestBadReturnType();
	sirLangTestNamedArgument();
	sirLangTestUnknownNamedArgument();
	sirLangTestTypedExternal();
	sirLangTestUntypedExternalAndCapacity();
	sirLangTestHexLiteral();
	sirLangTestDuplicateNamedArgument();
	sirLangTestPositionalAfterNamed();
	sirLangTestCompositeTypeIdentity();
	sirLangTestTypedCallResultInLet();
	sirLangTestInvalidNativeSignature();
	sirLangTestCompositeExpressions();
	sirLangTestExternalNamedArgument();
	sirLangTestFunctionAndParameterCapacity();
	sirLangTestNestedCalls();
	sirLangTestLiteralKinds();
	sirLangTestWhenConditionReturnType();
	sirLangTestAssignmentTypedCall();
	sirLangTestExternalDescriptorValidation();
	puts( "SIR-Lang signature resolver regression tests passed" );
	return 0;
}
