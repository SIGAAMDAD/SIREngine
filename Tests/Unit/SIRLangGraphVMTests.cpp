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

#include <Scripting/Language/SIRLangGraphVM.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct SIRLangTestOperands
{
	uint32_t iFirstSource;
	uint32_t iSecondSource;
	uint32_t nAuxiliary;
	uint64_t nImmediate;
};
static SIRLangCIRInstruction makeInstruction( sirLangOpcode_t eOpcode, sirLangValueKind_t eType, uint32_t iDestination,
                                                const SIRLangTestOperands& operands ) noexcept
{
	return { eOpcode, eType, 0, iDestination, operands.iFirstSource, operands.iSecondSource, operands.nAuxiliary, operands.nImmediate, 0 };
}

static SIRLangCIRProgram makeProgram( const SIRLangCIRFunction *pFunctions, uint32_t nFunctions,
                                        const SIRLangCIRInstruction *pInstructions, uint32_t nInstructions ) noexcept
{
	static const sirLangValueKind_t s_szTypes[] = { LangValueU16, LangValueU16 };
	SIRLangCIRProgram program = {};
	program.pFunctions = pFunctions;
	program.nFunctionCount = nFunctions;
	program.pInstructions = pInstructions;
	program.nInstructionCount = nInstructions;
	program.pParameterTypes = s_szTypes;
	program.nParameterTypeCount = 2;
	program.nSchemaId = 1;
	program.nLayoutDigest = 2;
	program.nBindingDigest = 3;
	program.nRevision = SIR_LANG_VM_VERSION;
	return program;
}

static SIRLangVMInvocation makeInvocation( uint64_t nFunctionId, uint64_t nFuel ) noexcept
{
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = nFunctionId;
	invocation.nFuel = nFuel;
	invocation.nExpectedLayoutDigest = 2;
	invocation.nExpectedBindingDigest = 3;
	return invocation;
}

static void testBasicCall( void ) noexcept
{
	const SIRLangCIRFunction szFunctions[] = { { 100, 0, 4, 3, 2, 0, LangValueU16 }, { 101, 4, 4, 3, 0, 0, LangValueU16 } };
	const SIRLangCIRInstruction szCode[] = { makeInstruction( LangOpParameter, LangValueU16, 0, { 0, 0, 0, 0 } ),
	                                           makeInstruction( LangOpParameter, LangValueU16, 1, { 1, 0, 0, 0 } ),
	                                           makeInstruction( LangOpAdd, LangValueU16, 2, { 0, 1, 0, 0 } ),
	                                           makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 2, 0, 0, 0 } ),
	                                           makeInstruction( LangOpConst, LangValueU16, 0, { 0, 0, 0, 7 } ),
	                                           makeInstruction( LangOpConst, LangValueU16, 1, { 0, 0, 0, 11 } ),
	                                           makeInstruction( LangOpCall, LangValueU16, 2, { 0, 2, 0, 0 } ),
	                                           makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 2, 0, 0, 0 } ) };
	const uint32_t szCallArguments[] = { 0, 1 };
	SIRLangCIRProgram program = makeProgram( szFunctions, 2, szCode, 8 );
	program.pCallArguments = szCallArguments;
	program.nCallArgumentCount = 2;
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, makeInvocation( 101, 128 ) );
	assert( result.eError == LangVmOk );
	assert( result.result.eType == LangValueU16 && result.result.nBits == 18 );
	assert( result.nFuelConsumed == 8 );
	assert( SIRLangRunGraphVM( &program, makeInvocation( 101, 3 ) ).eError == LangVmFuelExhausted );
	program.nLayoutDigest = 999;
	assert( SIRLangRunGraphVM( &program, makeInvocation( 101, 10 ) ).eError == LangVmInvalidFormat );
}

static void testBranchAndDataFlow( void ) noexcept
{
	const SIRLangCIRFunction function = { 4, 0, 5, 3, 0, 0, LangValueU16 };
	SIRLangCIRInstruction szCode[] = { makeInstruction( LangOpConst, LangValueBool, 0, { 0, 0, 0, 0 } ),
	                                     makeInstruction( LangOpJumpFalse, LangValueVoid, UINT32_MAX, { 0, 0, 3, 0 } ),
	                                     makeInstruction( LangOpConst, LangValueU16, 1, { 0, 0, 0, 17 } ),
	                                     makeInstruction( LangOpMove, LangValueU16, 2, { 1, 0, 0, 0 } ),
	                                     makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 2, 0, 0, 0 } ) };
	SIRLangCIRProgram program = makeProgram( &function, 1, szCode, 5 );
	assert( SIRLangVerifyCIR( &program ) == LangVmUninitialized );
	szCode[1].nAuxiliary = 4;
	assert( SIRLangVerifyCIR( &program ) == LangVmUninitialized );
	szCode[1].nAuxiliary = 2;
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );
	szCode[1].nAuxiliary = 99;
	assert( SIRLangVerifyCIR( &program ) == LangVmInvalidControlFlow );
}

static void testCheckedArithmetic( void ) noexcept
{
	const SIRLangCIRFunction function = { 7, 0, 4, 3, 0, 0, LangValueU8 };
	SIRLangCIRInstruction szCode[] = { makeInstruction( LangOpConst, LangValueU8, 0, { 0, 0, 0, 250 } ),
	                                     makeInstruction( LangOpConst, LangValueU8, 1, { 0, 0, 0, 8 } ),
	                                     makeInstruction( LangOpAdd, LangValueU8, 2, { 0, 1, 0, 0 } ),
	                                     makeInstruction( LangOpReturn, LangValueU8, UINT32_MAX, { 2, 0, 0, 0 } ) };
	SIRLangCIRProgram program = makeProgram( &function, 1, szCode, 4 );
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );
	assert( SIRLangRunGraphVM( &program, makeInvocation( 7, 20 ) ).eError == LangVmArithmeticOverflow );
	szCode[2].eOpcode = LangOpSubtract;
	assert( SIRLangRunGraphVM( &program, makeInvocation( 7, 20 ) ).result.nBits == 242 );
	szCode[2].eOpcode = LangOpDivide;
	szCode[1].nImmediate = 0;
	assert( SIRLangRunGraphVM( &program, makeInvocation( 7, 20 ) ).eError == LangVmDivideZero );
	szCode[0].nImmediate = 256;
	assert( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
}

static sirLangVMError_t nativeDouble( const SIRLangVMCall& call, SIRLangVMValue *pResult, void *pUser ) noexcept
{
	if ( call.nFunctionId != 999 || call.nSignatureId != 123 || call.nArgumentCount != 1 || pUser == nullptr ) {
		return LangVmInvalidCapability;
	}
	++*( uint32_t * )pUser;
	*pResult = { call.pArguments[0].nBits * 2, LangValueU16 };
	return LangVmOk;
}

static void testNativeCapability( void ) noexcept
{
	const SIRLangCIRFunction function = { 81, 0, 3, 2, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction szCode[] = { makeInstruction( LangOpConst, LangValueU16, 0, { 0, 0, 0, 21 } ),
	                                           makeInstruction( LangOpCallNative, LangValueU16, 1, { 0, 1, 0, 0 } ),
	                                           makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 1, 0, 0, 0 } ) };
	const uint32_t szArgs[] = { 0 };
	const SIRLangCIRCapability capability = { 999, 123, 1, 0, LangEffectStateRead, 0, 1, LangValueU16 };
	SIRLangCIRProgram program = makeProgram( &function, 1, szCode, 3 );
	program.pCallArguments = szArgs;
	program.nCallArgumentCount = 1;
	program.pCapabilities = &capability;
	program.nCapabilityCount = 1;
	uint32_t nCalls = 0;
	SIRLangVMInvocation invocation = makeInvocation( 81, 30 );
	invocation.pInvokeNative = nativeDouble;
	invocation.pUser = &nCalls;
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, invocation );
	assert( result.eError == LangVmOk && result.result.nBits == 42 && nCalls == 1 );
	invocation.pInvokeNative = nullptr;
	assert( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidCapability );
}

static sirLangVMError_t nativeInvalidWidth( const SIRLangVMCall& call, SIRLangVMValue *pResult, void *pUser ) noexcept
{
	( void )call;
	( void )pUser;
	*pResult = { 65536, LangValueU16 };
	return LangVmOk;
}

static void testExternalValueCanonicalization( void ) noexcept
{
	const SIRLangCIRFunction function = { 500, 0, 2, 1, 1, 0, LangValueU16 };
	const SIRLangCIRInstruction szCode[] = { makeInstruction( LangOpParameter, LangValueU16, 0, { 0, 0, 0, 0 } ),
	                                           makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 0, 0, 0, 0 } ) };
	SIRLangCIRProgram program = makeProgram( &function, 1, szCode, 2 );
	const SIRLangVMValue arguments[] = { { 65536, LangValueU16 } };
	SIRLangVMInvocation invocation = makeInvocation( 500, 32 );
	invocation.pArguments = arguments;
	invocation.nArgumentCount = 1;
	assert( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidType );

	const SIRLangCIRFunction native = { 501, 0, 2, 1, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction szNativeCode[] = {
	    makeInstruction( LangOpCallNative, LangValueU16, 0, { 0, 0, 0, 0 } ),
	    makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 0, 0, 0, 0 } ) };
	const SIRLangCIRCapability capability = { 1234, 4321, 1, 0, LangEffectPure, 0, 0, LangValueU16 };
	program = makeProgram( &native, 1, szNativeCode, 2 );
	program.pCapabilities = &capability;
	program.nCapabilityCount = 1;
	invocation = makeInvocation( 501, 32 );
	invocation.pInvokeNative = nativeInvalidWidth;
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );
	assert( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidType );
}

static void testPHIControlFlow( void ) noexcept
{
	const SIRLangCIRFunction function = { 90, 0, 7, 4, 0, 0, LangValueU16 };
	SIRLangCIRInstruction szCode[] = { makeInstruction( LangOpConst, LangValueBool, 0, { 0, 0, 0, 0 } ),
	                                     makeInstruction( LangOpJumpFalse, LangValueVoid, UINT32_MAX, { 0, 0, 4, 0 } ),
	                                     makeInstruction( LangOpConst, LangValueU16, 1, { 0, 0, 0, 11 } ),
	                                     makeInstruction( LangOpJump, LangValueVoid, UINT32_MAX, { 0, 0, 5, 0 } ),
	                                     makeInstruction( LangOpConst, LangValueU16, 2, { 0, 0, 0, 22 } ),
	                                     makeInstruction( LangOpPhi, LangValueU16, 3, { 1, 2, 3, 0 } ),
	                                     makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, { 3, 0, 0, 0 } ) };
	SIRLangCIRProgram program = makeProgram( &function, 1, szCode, 7 );
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );
	SIRLangVMRunResult result = SIRLangRunGraphVM( &program, makeInvocation( 90, 128 ) );
	assert( result.eError == LangVmOk && result.result.nBits == 22 );
	szCode[0].nImmediate = 1;
	result = SIRLangRunGraphVM( &program, makeInvocation( 90, 128 ) );
	assert( result.eError == LangVmOk && result.result.nBits == 11 );
	szCode[5].iSecondSource = 1;
	assert( SIRLangVerifyCIR( &program ) == LangVmUninitialized );
}

int main( void )
{
	testBasicCall();
	testBranchAndDataFlow();
	testCheckedArithmetic();
	testNativeCapability();
	testPHIControlFlow();
	testExternalValueCanonicalization();
	puts( "SIR-Lang GraphVM tests passed" );
	return 0;
}
