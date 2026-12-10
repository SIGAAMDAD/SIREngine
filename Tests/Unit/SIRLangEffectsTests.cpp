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

#include <Scripting/Language/SIRLangEffects.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void testTypedEffects( void ) noexcept
{
	const char szSource[] = "fn source(): mutate World: call native()";
	SIRLangToken szTokens[] = { { LangTokenIdentifier, LangLexOk, 3, 6, 1, 4 } };
	SIRLangSyntaxNode szNodes[] = { { LangSyntaxFunction, 0, 10, UINT32_MAX, UINT32_MAX, UINT32_MAX },
	                                  { LangSyntaxMutate, 1, 8, UINT32_MAX, UINT32_MAX, UINT32_MAX },
	                                  { LangSyntaxCall, 4, 7, UINT32_MAX, UINT32_MAX, UINT32_MAX } };
	SIRLangSyntaxTree tree = {};
	tree.source = { ( const uint8_t * )szSource, ( uint32_t )strlen( szSource ) };
	tree.pNodes = szNodes;
	tree.nNodeCount = 3;
	tree.pTokens = szTokens;
	tree.nTokenCount = 1;
	SIRLangHIRNode szHIR[] = { { 0, UINT32_MAX, 0, 0, 0, LangValueUnknown, LangSyntaxFunction },
	                             { 1, UINT32_MAX, 0, 0, LangEffectStateWrite, LangValueUnknown, LangSyntaxMutate },
	                             { 2, UINT32_MAX, 999, 123, 0, LangValueU16, LangSyntaxCall } };
	SIRLangHIRProgram hir = { szHIR, 3, 3, 0, false };
	SIRLangFunctionSignature function = {};
	function.iDeclarationNode = 0;
	function.result.iTypeNode = UINT32_MAX;
	SIRLangSignatureOutput signatures = {};
	signatures.pFunctions = &function;
	signatures.nFunctionCount = 1;
	SIRLangCIRCapability capability = {
	    999, 123, 1, 2, LangEffectSuspend | LangEffectNondeterministic, 0, 0, LangValueU16 };
	SIRLangCIRFunction programFunction = { 1, 0, 1, 1, 0, 0, LangValueU16 };
	SIRLangCIRProgram program = {};
	program.pFunctions = &programFunction;
	program.nFunctionCount = 1;
	program.pCapabilities = &capability;
	program.nCapabilityCount = 1;
	SIRLangEffectInputs inputs = { &tree, &hir, &signatures, &program };
	SIRLangEffectFunction szFunctions[2] = {};
	SIRLangEffectOutput output = { szFunctions, 2, 0, UINT32_MAX, LangEffectOk, false };
	assert( SIRLangAnalyzeEffects( inputs, &output ) == LangEffectUnsafeSuspend );
	capability.nEffects = LangEffectStateRead | LangEffectNondeterministic;
	assert( SIRLangAnalyzeEffects( inputs, &output ) == LangEffectOk );
	assert( output.nCount == 1 );
	assert( output.pFunctions[0].nDirectEffects & LangEffectStateRead );
	assert( output.pFunctions[0].nOwnerLane == 2 );
	output.bRequireDeterministic = true;
	assert( SIRLangAnalyzeEffects( inputs, &output ) == LangEffectNondeterministicCall );
	capability.nEffects = LangEffectStateRead;
	assert( SIRLangAnalyzeEffects( inputs, &output ) == LangEffectOk );
	assert( output.pFunctions[0].bDeterministic );
	capability.nFunctionId = 1000;
	assert( SIRLangAnalyzeEffects( inputs, &output ) == LangEffectUnknownCapability );
}

int main( void )
{
	testTypedEffects();
	puts( "SIR-Lang effect analysis tests passed" );
	return 0;
}
