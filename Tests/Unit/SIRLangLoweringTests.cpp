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

#include <Scripting/Language/SIRLangLowering.h>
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

static void testSourceSignatureToGraphVM( void ) noexcept
{
	SIRLangSignatureFixture fixture = {};
	sirLangBuildForwardCall( &fixture );
	assert( sirLangRunFixture( &fixture ) == LangSignatureOk );
	SIRLangHIRNode szHIR[128] = {};
	SIRLangHIRProgram hir = { szHIR, 128, 0, 0, false };
	assert( SIRLangBuildHIR( &fixture.tree, &fixture.semantic, &fixture.signatures, &hir ) == LangLowerOk );
	assert( hir.nCount == fixture.tree.nNodeCount );
	assert( szHIR[fixture.iCall].eType == LangValueU16 );
	SIRLangCIRFunction szFunctions[8] = {};
	SIRLangCIRInstruction szInstructions[128] = {};
	sirLangValueKind_t szParameterTypes[32] = {};
	uint32_t szCallArguments[32] = {};
	SIRLangCIRStorage builder = {};
	builder.pFunctions = szFunctions;
	builder.nFunctionCapacity = 8;
	builder.pInstructions = szInstructions;
	builder.nInstructionCapacity = 128;
	builder.pParameterTypes = szParameterTypes;
	builder.nParameterTypeCapacity = 32;
	builder.pCallArguments = szCallArguments;
	builder.nCallArgumentCapacity = 32;
	builder.nModuleId = 0xabcdefU;
	builder.nSchemaId = 17;
	builder.nLayoutDigest = 29;
	builder.nBindingDigest = 31;
	const sirLangLowerError_t eBuild = SIRLangBuildCIR( &fixture.tree, &fixture.signatures, &hir, &builder );
	if ( eBuild != LangLowerOk ) {
		fprintf( stderr, "CIR lower failure: %u at node %u\n", ( unsigned )eBuild, builder.iErrorNode );
	}
	assert( eBuild == LangLowerOk );
	assert( builder.program.nFunctionCount == 2 );
	assert( SIRLangVerifyCIR( &builder.program ) == LangVmOk );
	const SIRLangVMValue argument = { 42, LangValueU16 };
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = builder.program.pFunctions[0].nFunctionId;
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFuel = 128;
	invocation.nExpectedLayoutDigest = builder.nLayoutDigest;
	invocation.nExpectedBindingDigest = builder.nBindingDigest;
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &builder.program, invocation );
	assert( result.eError == LangVmOk );
	assert( result.result.eType == LangValueU16 && result.result.nBits == 42 );
}

int main( void )
{
	testSourceSignatureToGraphVM();
	puts( "SIR-Lang HIR -> CIR -> GraphVM pipeline tests passed" );
	return 0;
}
