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

#include <Scripting/Language/SIRLangSourceCompiler.h>
#include <Scripting/Language/SIRLangBytecode.h>

#include <assert.h>
#include <string.h>

struct SIRLangCompilerFixture
{
	SIRLangToken szTokens[256];
	SIRLangSyntaxNode szNodes[256];
	SIRLangParseDiagnostic szParseDiagnostics[32];
	SIRLangSemanticSymbol szSymbols[256];
	SIRLangResolvedReference szReferences[256];
	SIRLangSemanticDiagnostic szSemanticDiagnostics[32];
	SIRLangFunctionSignature szFunctions[32];
	SIRLangSignatureParameter szParameters[64];
	SIRLangResolvedCall szCalls[64];
	SIRLangTypeIdentity szNodeTypes[256];
	SIRLangSignatureDiagnostic szSignatureDiagnostics[32];
	SIRLangHIRNode szHIR[256];
	SIRLangCIRFunction szCIRFunctions[32];
	SIRLangCIRInstruction szInstructions[512];
	sirLangValueKind_t szParameterTypes[128];
	uint32_t szCallArguments[128];
	SIRLangEffectFunction szEffects[32];
	SIRLangCompileWorkspace workspace;
};
static void setupFixture( SIRLangCompilerFixture *pFixture ) noexcept
{
	*pFixture = {};
	SIRLangCompileWorkspace& workspace = pFixture->workspace;
	workspace.syntax.pTokens = pFixture->szTokens;
	workspace.syntax.nTokenCapacity = 256;
	workspace.syntax.pNodes = pFixture->szNodes;
	workspace.syntax.nNodeCapacity = 256;
	workspace.syntax.pDiagnostics = pFixture->szParseDiagnostics;
	workspace.syntax.nDiagnosticCapacity = 32;
	workspace.semantic.pSymbols = pFixture->szSymbols;
	workspace.semantic.nSymbolCapacity = 256;
	workspace.semantic.pReferences = pFixture->szReferences;
	workspace.semantic.nReferenceCapacity = 256;
	workspace.semantic.pDiagnostics = pFixture->szSemanticDiagnostics;
	workspace.semantic.nDiagnosticCapacity = 32;
	workspace.signatures.pFunctions = pFixture->szFunctions;
	workspace.signatures.nFunctionCapacity = 32;
	workspace.signatures.pParameters = pFixture->szParameters;
	workspace.signatures.nParameterCapacity = 64;
	workspace.signatures.pCalls = pFixture->szCalls;
	workspace.signatures.nCallCapacity = 64;
	workspace.signatures.pNodeTypes = pFixture->szNodeTypes;
	workspace.signatures.nNodeTypeCapacity = 256;
	workspace.signatures.pDiagnostics = pFixture->szSignatureDiagnostics;
	workspace.signatures.nDiagnosticCapacity = 32;
	workspace.hir.pNodes = pFixture->szHIR;
	workspace.hir.nCapacity = 256;
	workspace.cir.pFunctions = pFixture->szCIRFunctions;
	workspace.cir.nFunctionCapacity = 32;
	workspace.cir.pInstructions = pFixture->szInstructions;
	workspace.cir.nInstructionCapacity = 512;
	workspace.cir.pParameterTypes = pFixture->szParameterTypes;
	workspace.cir.nParameterTypeCapacity = 128;
	workspace.cir.pCallArguments = pFixture->szCallArguments;
	workspace.cir.nCallArgumentCapacity = 128;
	workspace.cir.nModuleId = 101;
	workspace.cir.nSchemaId = 201;
	workspace.cir.nLayoutDigest = 301;
	workspace.cir.nBindingDigest = 401;
	workspace.effects.pFunctions = pFixture->szEffects;
	workspace.effects.nCapacity = 32;
}

static void testSourceToVM( void ) noexcept
{
	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	static constexpr char szSource[] = "function echo(u16 value) returns u16 {\n"
	                                   "    return value;\n}";
	const SIRLangSourceView source = { ( const uint8_t * )szSource, sizeof( szSource ) - 1 };
	assert( SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileComplete );
	assert( fixture.workspace.cir.program.nFunctionCount == 1 );
	assert( SIRLangVerifyCIR( &fixture.workspace.cir.program ) == LangVmOk );

	const SIRLangVMValue argument = { 42, LangValueU16 };
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = fixture.workspace.cir.program.pFunctions[0].nFunctionId;
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFuel = 64;
	invocation.nExpectedLayoutDigest = 301;
	invocation.nExpectedBindingDigest = 401;
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &fixture.workspace.cir.program, invocation );
	assert( result.eError == LangVmOk );
	assert( result.result.eType == LangValueU16 );
	assert( result.result.nBits == 42 );

	uint8_t szBytecode[4096] = {};
	uint32_t nBytes = 0;
	assert( SIRLangEncodeGraphVM( &fixture.workspace.cir.program, szBytecode, sizeof( szBytecode ), &nBytes ) == LangVmOk );
	assert( nBytes > SIR_LANG_BYTECODE_HEADER_BYTES );
	szBytecode[nBytes - 1] ^= 1;
	assert( SIRLangDecodeGraphVM( szBytecode, nBytes, &fixture.workspace.cir ) == LangVmInvalidFormat );
}

static void testFailedLoweringDiscardsProgram( void ) noexcept
{
	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	static constexpr char szSource[] = "function echo(u16 value) returns u16 { return value; }";
	const SIRLangSourceView source = { ( const uint8_t * )szSource, sizeof( szSource ) - 1 };
	fixture.workspace.cir.nInstructionCapacity = 1;
	assert( !SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileCir );
	assert( fixture.workspace.report.nStageResult == LangLowerCapacity );
	assert( fixture.workspace.cir.program.nFunctionCount == 0 );
	assert( fixture.workspace.cir.program.nInstructionCount == 0 );
	assert( fixture.workspace.cir.program.pFunctions == nullptr );
	assert( fixture.workspace.cir.program.pInstructions == nullptr );
	fixture.workspace.cir.nInstructionCapacity = 512;
	assert( SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.cir.program.nFunctionCount == 1 );
}

static void testStageFailureIsolation( void ) noexcept
{
	static constexpr char szSource[] = "function echo(u16 value) returns u16 { return value; }";
	const SIRLangSourceView source = { ( const uint8_t * )szSource, sizeof( szSource ) - 1 };
	assert( !SIRLangCompileSource( source, nullptr ) );

	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	assert( !SIRLangCompileSource( { nullptr, 1 }, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileInput );
	assert( fixture.workspace.cir.program.nFunctionCount == 0 );

	setupFixture( &fixture );
	fixture.workspace.cir.nModuleId = 0;
	assert( !SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileInput );

	setupFixture( &fixture );
	fixture.workspace.cir.nBindingDigest = 0;
	assert( !SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileInput );

	setupFixture( &fixture );
	fixture.workspace.signatures.nFunctionCapacity = 0;
	assert( !SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileSignatures );
	assert( fixture.workspace.cir.program.nFunctionCount == 0 );
	fixture.workspace.signatures.nFunctionCapacity = 32;
	assert( SIRLangCompileSource( source, &fixture.workspace ) );

	setupFixture( &fixture );
	fixture.workspace.hir.nCapacity = 1;
	assert( !SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileHir );
	assert( fixture.workspace.cir.program.nFunctionCount == 0 );
	fixture.workspace.hir.nCapacity = 256;
	assert( SIRLangCompileSource( source, &fixture.workspace ) );

	setupFixture( &fixture );
	fixture.workspace.effects.nCapacity = 0;
	assert( !SIRLangCompileSource( source, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileEffects );
	assert( fixture.workspace.report.nStageResult == LangEffectInvalidInput );
	assert( fixture.workspace.cir.program.nFunctionCount == 0 );
	assert( fixture.workspace.cir.program.pFunctions == nullptr );
	fixture.workspace.effects.nCapacity = 32;
	assert( SIRLangCompileSource( source, &fixture.workspace ) );
}

static void testRejectedSource( void ) noexcept
{
	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	static constexpr char szInvalid[] = "function broken(u16 value returns u16 {\n"
	                                    "    return value;\n}";
	assert( !SIRLangCompileSource( { ( const uint8_t * )szInvalid, sizeof( szInvalid ) - 1 }, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileParse );
	assert( fixture.workspace.report.nStageResult != 0 );
	assert( fixture.workspace.cir.program.nFunctionCount == 0 );

	setupFixture( &fixture );
	fixture.workspace.cir.nLayoutDigest = 0;
	static constexpr char szValid[] = "function pass(u16 value) returns u16 {\n"
	                                  "    return value;\n}";
	assert( !SIRLangCompileSource( { ( const uint8_t * )szValid, sizeof( szValid ) - 1 }, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileInput );
}

static void testBooleanShortCircuit( void ) noexcept
{
	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	static constexpr char szSource[] = "function lazy_and(bool flag) returns bool {\n"
	                                   "    return flag and ((1u16 / 0u16) == 1u16);\n}\n"
	                                   "function lazy_or(bool flag) returns bool {\n"
	                                   "    return flag or ((1u16 / 0u16) == 1u16);\n}\n"
	                                   "function lazy_xor(bool a, bool b) returns bool {\n"
	                                   "    return a xor b;\n}";

	const SIRLangSourceView source = { ( const uint8_t * )szSource, sizeof( szSource ) - 1 };
	assert( SIRLangCompileSource( source, &fixture.workspace ) );
	const SIRLangCIRProgram& program = fixture.workspace.cir.program;
	assert( program.nFunctionCount == 3 );
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );

	SIRLangVMValue argument = { 0, LangValueBool };
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = program.pFunctions[0].nFunctionId;
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFuel = 128;
	invocation.nExpectedLayoutDigest = program.nLayoutDigest;
	invocation.nExpectedBindingDigest = program.nBindingDigest;

	SIRLangVMRunResult result = SIRLangRunGraphVM( &program, invocation );
	assert( result.eError == LangVmOk && result.result.eType == LangValueBool && result.result.nBits == 0 );
	argument.nBits = 1;
	assert( SIRLangRunGraphVM( &program, invocation ).eError == LangVmDivideZero );

	invocation.nFunctionId = program.pFunctions[1].nFunctionId;
	result = SIRLangRunGraphVM( &program, invocation );
	assert( result.eError == LangVmOk && result.result.eType == LangValueBool && result.result.nBits == 1 );
	argument.nBits = 0;
	assert( SIRLangRunGraphVM( &program, invocation ).eError == LangVmDivideZero );

	SIRLangVMValue szXorArguments[2] = { { 0, LangValueBool }, { 0, LangValueBool } };
	invocation.nFunctionId = program.pFunctions[2].nFunctionId;
	invocation.pArguments = szXorArguments;
	invocation.nArgumentCount = 2;
	result = SIRLangRunGraphVM( &program, invocation );
	assert( result.eError == LangVmOk && result.result.nBits == 0 );
	szXorArguments[1].nBits = 1;
	result = SIRLangRunGraphVM( &program, invocation );
	assert( result.eError == LangVmOk && result.result.nBits == 1 );
	szXorArguments[0].nBits = 1;
	result = SIRLangRunGraphVM( &program, invocation );
	assert( result.eError == LangVmOk && result.result.nBits == 0 );

	setupFixture( &fixture );
	static constexpr char szInvalid[] = "function invalid(u16 value) returns bool {\n"
	                                    "    return value xor 1u16;\n}";
	assert( !SIRLangCompileSource( { ( const uint8_t * )szInvalid, sizeof( szInvalid ) - 1 }, &fixture.workspace ) );
	assert( fixture.workspace.report.ePhase == LangCompileSemantic );
}

static void testRejectInvalidScalarExpressions( void ) noexcept
{
	static constexpr const char *szInvalid[] = {
	    "function bad(bool value) returns bool { return value + value; }", "function bad(u16 value) returns bool { return value == true; }",
	    "function bad(u16 value) returns bool { return not value; }", "function bad(u16 value) returns bool { return value < true; }",
	    "function bad() returns u16 { return 1u16 + 2u8; }" };
	for ( uint32_t iSource = 0; iSource < sizeof( szInvalid ) / sizeof( szInvalid[0] ); ++iSource ) {
		SIRLangCompilerFixture fixture = {};
		setupFixture( &fixture );
		const char *pszSource = szInvalid[iSource];
		assert( !SIRLangCompileSource( { ( const uint8_t * )pszSource, ( uint32_t )strlen( pszSource ) }, &fixture.workspace ) );
		assert( fixture.workspace.report.ePhase == LangCompileSemantic );
	}
}

static SIRLangVMRunResult executeFixture( const SIRLangCompilerFixture *pFixture, uint64_t nFunctionId,
                                            SIRLangVMValue argument ) noexcept
{
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = nFunctionId;
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFuel = 128;
	invocation.nExpectedLayoutDigest = pFixture->workspace.cir.program.nLayoutDigest;
	invocation.nExpectedBindingDigest = pFixture->workspace.cir.program.nBindingDigest;
	return SIRLangRunGraphVM( &pFixture->workspace.cir.program, invocation );
}

static void testModernSwitchAndTypedLocals( void ) noexcept
{
	static constexpr char szSource[] = "function Choose(u16 value) returns u16 { u16 original = value; "
	                                   "switch (original) { case 42u16: { return 7u16; } default: { return original; } } }";
	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	assert( SIRLangCompileSource( { ( const uint8_t * )szSource, sizeof( szSource ) - 1 }, &fixture.workspace ) );
	assert( fixture.workspace.cir.program.nFunctionCount == 1 );
	const uint64_t nFunction = fixture.workspace.cir.program.pFunctions[0].nFunctionId;
	SIRLangVMRunResult result = executeFixture( &fixture, nFunction, { 42, LangValueU16 } );
	assert( result.eError == LangVmOk && result.result.nBits == 7 );
	result = executeFixture( &fixture, nFunction, { 12, LangValueU16 } );
	assert( result.eError == LangVmOk && result.result.nBits == 12 );
}

static void testModernEventAndSwitchBreak( void ) noexcept
{
	static constexpr char szSource[] = "on event Pulse(u16 value) returns void { "
	                                   "switch (value) { case 0u16: { break; } default: { break; } } return; }";
	SIRLangCompilerFixture fixture = {};
	setupFixture( &fixture );
	assert( SIRLangCompileSource( { ( const uint8_t * )szSource, sizeof( szSource ) - 1 }, &fixture.workspace ) );
	assert( fixture.workspace.cir.program.nFunctionCount == 1 );
	const uint64_t nFunction = fixture.workspace.cir.program.pFunctions[0].nFunctionId;
	assert( executeFixture( &fixture, nFunction, { 0, LangValueU16 } ).eError == LangVmOk );
	assert( executeFixture( &fixture, nFunction, { 10, LangValueU16 } ).eError == LangVmOk );
}

static void testModernSourceRejections( void ) noexcept
{
	static constexpr const char *s_pszInvalid[] = {
	    "function Legacy(u16 value) -> u16 { return value; }", "function Wrong(u16 value) returns u16 { var copy = value return copy; }",
	    "on event Wrong(u16 value) { return; }", "function Wrong(u16 value) returns u16 { var copy = value; copy = 2u8; return copy; }",
	    "function Wrong(u16 value) returns u16 { switch(value) { case 1u16: { return value; } } }" };
	for ( const char *pszSource : s_pszInvalid ) {
		SIRLangCompilerFixture fixture = {};
		setupFixture( &fixture );
		assert( !SIRLangCompileSource( { ( const uint8_t * )pszSource, ( uint32_t )strlen( pszSource ) }, &fixture.workspace ) );
		assert( fixture.workspace.report.ePhase != LangCompileComplete );
	}
}

int main( void )
{
	testSourceToVM();
	testFailedLoweringDiscardsProgram();
	testStageFailureIsolation();
	testBooleanShortCircuit();
	testRejectInvalidScalarExpressions();
	testRejectedSource();
	testModernSwitchAndTypedLocals();
	testModernEventAndSwitchBreak();
	testModernSourceRejections();
	return 0;
}
