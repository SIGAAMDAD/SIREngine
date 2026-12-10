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

#include <limits.h>
#include <string.h>
#include <stdio.h>

#define SIR_TEST_CHECK( expression )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression );                                                             \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

struct SIRLangNumericCase
{
	sirLangOpcode_t eOpcode;
	uint64_t nFirst;
	uint64_t nSecond;
	uint64_t nExpected;
	sirLangVMError_t eExpected;
};
static SIRLangCIRProgram makeProgram( const SIRLangCIRFunction *pFunction, const SIRLangCIRInstruction *pCode,
                                        uint32_t nCode ) noexcept
{
	static constexpr sirLangValueKind_t s_szTypes[] = { LangValueU16 };
	SIRLangCIRProgram program = {};
	program.pFunctions = pFunction;
	program.nFunctionCount = 1;
	program.pInstructions = pCode;
	program.nInstructionCount = nCode;
	program.pParameterTypes = s_szTypes;
	program.nParameterTypeCount = 1;
	program.nSchemaId = 1;
	program.nLayoutDigest = 2;
	program.nBindingDigest = 3;
	program.nRevision = SIR_LANG_VM_VERSION;
	return program;
}

static SIRLangVMInvocation makeInvocation( uint64_t nFunctionId ) noexcept
{
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = nFunctionId;
	invocation.nFuel = 32;
	invocation.nExpectedLayoutDigest = 2;
	invocation.nExpectedBindingDigest = 3;
	return invocation;
}

static bool testNumericCase( sirLangValueKind_t eType, const SIRLangNumericCase& test ) noexcept
{
	const SIRLangCIRFunction function = { 5300, 0, 4, 3, 0, 0, eType };
	const SIRLangCIRInstruction code[] = { { LangOpConst, eType, 0, 0, 0, 0, 0, test.nFirst, 1 },
	                                         { LangOpConst, eType, 0, 1, 0, 0, 0, test.nSecond, 2 },
	                                         { test.eOpcode, eType, 0, 2, 0, 1, 0, 0, 3 },
	                                         { LangOpReturn, eType, 0, UINT32_MAX, 2, 0, 0, 0, 4 } };
	const SIRLangCIRProgram program = makeProgram( &function, code, 4 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, makeInvocation( 5300 ) );
	SIR_TEST_CHECK( result.eError == test.eExpected );
	if ( result.eError == LangVmOk ) {
		SIR_TEST_CHECK( result.result.eType == eType && result.result.nBits == test.nExpected && result.nFuelConsumed == 4 );
	}
	return true;
}

static bool testIntegerWidths( void ) noexcept
{
	static constexpr sirLangValueKind_t s_szSignedTypes[] = { LangValueI8, LangValueI16, LangValueI32,
	                                                          LangValueI64 };
	static constexpr sirLangValueKind_t s_szUnsignedTypes[] = { LangValueU8, LangValueU16, LangValueU32,
	                                                            LangValueU64 };
	static constexpr uint32_t s_szWidths[] = { 8, 16, 32, 64 };
	for ( uint32_t iWidth = 0; iWidth < 4; ++iWidth ) {
		const uint32_t nWidth = s_szWidths[iWidth];
		const uint64_t nSignedMaximum = nWidth == 64 ? ( uint64_t )INT64_MAX : ( UINT64_C( 1 ) << ( nWidth - 1 ) ) - 1;
		const uint64_t nSignedMinimum = ~nSignedMaximum;
		const uint64_t nUnsignedMaximum = nWidth == 64 ? UINT64_MAX : ( UINT64_C( 1 ) << nWidth ) - 1;
		const SIRLangNumericCase signedCases[] = {
		    { LangOpAdd, 7, 3, 10, LangVmOk },
		    { LangOpAdd, UINT64_MAX, 2, 1, LangVmOk },
		    { LangOpAdd, nSignedMaximum, 1, 0, LangVmArithmeticOverflow },
		    { LangOpSubtract, 8, 3, 5, LangVmOk },
		    { LangOpSubtract, nSignedMinimum, 1, 0, LangVmArithmeticOverflow },
		    { LangOpMultiply, 6, 3, 18, LangVmOk },
		    { LangOpMultiply, UINT64_MAX - 2, 2, UINT64_MAX - 5, LangVmOk },
		    { LangOpMultiply, nSignedMaximum, 2, 0, LangVmArithmeticOverflow },
		    { LangOpDivide, 18, 3, 6, LangVmOk },
		    { LangOpDivide, UINT64_MAX - 5, 2, UINT64_MAX - 2, LangVmOk },
		    { LangOpDivide, 10, 0, 0, LangVmDivideZero },
		    { LangOpDivide, nSignedMinimum, UINT64_MAX, 0, LangVmArithmeticOverflow } };
		for ( const SIRLangNumericCase& test : signedCases ) {
			SIR_TEST_CHECK( testNumericCase( s_szSignedTypes[iWidth], test ) );
		}
		const SIRLangNumericCase unsignedCases[] = { { LangOpAdd, 7, 3, 10, LangVmOk },
		                                               { LangOpAdd, nUnsignedMaximum, 1, 0, LangVmArithmeticOverflow },
		                                               { LangOpSubtract, 8, 3, 5, LangVmOk },
		                                               { LangOpSubtract, 0, 1, 0, LangVmArithmeticOverflow },
		                                               { LangOpMultiply, 6, 3, 18, LangVmOk },
		                                               { LangOpMultiply, nUnsignedMaximum, 2, 0, LangVmArithmeticOverflow },
		                                               { LangOpDivide, 18, 3, 6, LangVmOk },
		                                               { LangOpDivide, 10, 0, 0, LangVmDivideZero } };
		for ( const SIRLangNumericCase& test : unsignedCases ) {
			SIR_TEST_CHECK( testNumericCase( s_szUnsignedTypes[iWidth], test ) );
		}
	}
	return true;
}

static bool testFloatingPointCanonicalConstants( void ) noexcept
{
	const SIRLangCIRFunction function = { 5400, 0, 2, 1, 0, 0, LangValueF32 };
	SIRLangCIRInstruction code[] = { { LangOpConst, LangValueF32, 0, 0, 0, 0, 0, UINT64_C( 0x3f800000 ), 1 },
	                                   { LangOpReturn, LangValueF32, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	SIRLangCIRProgram program = makeProgram( &function, code, 2 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, makeInvocation( 5400 ) ).result.nBits == UINT64_C( 0x3f800000 ) );
	code[0].nImmediate = UINT64_C( 0x100000000 ) | UINT64_C( 0x3f800000 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	return true;
}

struct SIRLangComparisonCase
{
	sirLangValueKind_t eInputType;
	sirLangOpcode_t eOpcode;
	uint64_t nFirst;
	uint64_t nSecond;
	uint64_t nExpected;
};
static bool testComparisonCase( const SIRLangComparisonCase& test ) noexcept
{
	const SIRLangCIRFunction function = { 5500, 0, 4, 3, 0, 0, LangValueBool };
	const SIRLangCIRInstruction code[] = { { LangOpConst, test.eInputType, 0, 0, 0, 0, 0, test.nFirst, 1 },
	                                         { LangOpConst, test.eInputType, 0, 1, 0, 0, 0, test.nSecond, 2 },
	                                         { test.eOpcode, LangValueBool, 0, 2, 0, 1, 0, 0, 3 },
	                                         { LangOpReturn, LangValueBool, 0, UINT32_MAX, 2, 0, 0, 0, 4 } };
	const SIRLangCIRProgram program = makeProgram( &function, code, 4 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, makeInvocation( 5500 ) );
	SIR_TEST_CHECK( result.eError == LangVmOk && result.result.eType == LangValueBool &&
	                result.result.nBits == test.nExpected );
	return true;
}

static bool testLogicAndComparisons( void ) noexcept
{
	static constexpr SIRLangComparisonCase s_szComparisons[] = {
	    { LangValueI8, LangOpLess, UINT64_MAX, 1, 1 },
	    { LangValueI16, LangOpLessEqual, 1, UINT64_MAX, 0 },
	    { LangValueI32, LangOpEqual, 1, 1, 1 },
	    { LangValueI64, LangOpLessEqual, UINT64_MAX - 2, UINT64_MAX - 2, 1 },
	    { LangValueU8, LangOpLess, 255, 1, 0 },
	    { LangValueU16, LangOpLessEqual, 2, 2, 1 },
	    { LangValueU32, LangOpLess, 2, 3, 1 },
	    { LangValueU64, LangOpLessEqual, 3, 2, 0 },
	    { LangValueBool, LangOpEqual, 1, 0, 0 },
	    { LangValueBool, LangOpLess, 0, 1, 1 },
	    { LangValueBool, LangOpAnd, 1, 1, 1 },
	    { LangValueBool, LangOpAnd, 1, 0, 0 },
	    { LangValueBool, LangOpOr, 0, 1, 1 },
	    { LangValueBool, LangOpOr, 0, 0, 0 },
	    { LangValueBool, LangOpOr, 1, 1, 1 } };
	for ( const SIRLangComparisonCase& test : s_szComparisons ) {
		SIR_TEST_CHECK( testComparisonCase( test ) );
	}
	for ( uint64_t nValue = 0; nValue < 2; ++nValue ) {
		const SIRLangCIRFunction function = { 5510, 0, 3, 2, 0, 0, LangValueBool };
		const SIRLangCIRInstruction code[] = { { LangOpConst, LangValueBool, 0, 0, 0, 0, 0, nValue, 1 },
		                                         { LangOpNot, LangValueBool, 0, 1, 0, 0, 0, 0, 2 },
		                                         { LangOpReturn, LangValueBool, 0, UINT32_MAX, 1, 0, 0, 0, 3 } };
		const SIRLangCIRProgram program = makeProgram( &function, code, 3 );
		SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
		const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, makeInvocation( 5510 ) );
		SIR_TEST_CHECK( result.eError == LangVmOk && result.result.nBits == 1 - nValue );
	}
	const SIRLangCIRFunction function = { 5520, 0, 3, 2, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction code[] = { { LangOpConst, LangValueU16, 0, 0, 0, 0, 0, 991, 1 },
	                                         { LangOpMove, LangValueU16, 0, 1, 0, 0, 0, 0, 2 },
	                                         { LangOpReturn, LangValueU16, 0, UINT32_MAX, 1, 0, 0, 0, 3 } };
	const SIRLangCIRProgram program = makeProgram( &function, code, 3 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, makeInvocation( 5520 ) ).result.nBits == 991 );
	return true;
}

static bool testRecursiveCallLimit( void ) noexcept
{
	const SIRLangCIRFunction function = { 5600, 0, 2, 1, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction code[] = { { LangOpCall, LangValueU16, 0, 0, 0, 0, 0, 0, 1 },
	                                         { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	const SIRLangCIRProgram program = makeProgram( &function, code, 2 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	SIRLangVMInvocation invocation = makeInvocation( 5600 );
	invocation.nFuel = 128;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmStackOverflow );
	invocation.nFuel = 2;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmFuelExhausted );
	return true;
}

static sirLangVMError_t invokeNative( const SIRLangVMCall& call, SIRLangVMValue *pResult, void *pUser ) noexcept
{
	if ( pUser == nullptr || call.nFunctionId != 5730 || call.nSignatureId != 44 || call.nArgumentCount != 1 || call.nOwnerLane != 8 ) {
		return LangVmInvalidCapability;
	}
	++*( uint32_t * )pUser;
	*pResult = { call.pArguments[0].nBits + 1, LangValueU16 };
	return LangVmOk;
}

static bool testNativeDispatchContracts( void ) noexcept
{
	const SIRLangCIRFunction function = { 5700, 0, 3, 2, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction code[] = { { LangOpConst, LangValueU16, 0, 0, 0, 0, 0, 20, 1 },
	                                         { LangOpCallNative, LangValueU16, 0, 1, 0, 1, 0, 0, 2 },
	                                         { LangOpReturn, LangValueU16, 0, UINT32_MAX, 1, 0, 0, 0, 3 } };
	static constexpr uint32_t s_szArguments[] = { 0 };
	SIRLangCIRCapability capability = { 5730, 44, 1, 8, LangEffectStateRead, 0, 1, LangValueU16 };
	SIRLangCIRProgram program = makeProgram( &function, code, 3 );
	program.pCapabilities = &capability;
	program.nCapabilityCount = 1;
	program.pCallArguments = s_szArguments;
	program.nCallArgumentCount = 1;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	SIRLangVMInvocation invocation = makeInvocation( 5700 );
	uint32_t nInvocations = 0;
	invocation.pInvokeNative = invokeNative;
	invocation.pUser = &nInvocations;
	invocation.nOwnerLane = 8;
	const SIRLangVMRunResult passed = SIRLangRunGraphVM( &program, invocation );
	SIR_TEST_CHECK( passed.eError == LangVmOk && passed.result.nBits == 21 && nInvocations == 1 );
	invocation.nOwnerLane = 9;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidCapability && nInvocations == 1 );
	invocation.nOwnerLane = 8;
	invocation.pInvokeNative = nullptr;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidCapability );
	capability.nEffects = UINT32_MAX;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCapability );
	capability.nEffects = LangEffectStateRead;
	capability.nBindingRevision = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCapability );
	return true;
}

static bool testProgramFormatRejections( void ) noexcept
{
	SIRLangCIRFunction functions[] = { { 5800, 0, 2, 1, 0, 0, LangValueU16 }, { 5801, 0, 2, 1, 0, 0, LangValueU16 } };
	SIRLangCIRInstruction code[] = { { LangOpConst, LangValueU16, 0, 0, 0, 0, 0, 1, 1 },
	                                   { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	SIRLangCIRProgram program = makeProgram( functions, code, 2 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	program.nFunctionCount = 2;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	functions[1].nFunctionId = 5800;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program.nFunctionCount = 1;
	functions[0].nRegisterCount = SIR_LANG_VM_MAX_REGISTERS + 1;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	functions[0].nRegisterCount = 1;
	code[1].eOpcode = LangOpAdd;
	code[1].iDestination = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType ||
	                SIRLangVerifyCIR( &program ) == LangVmInvalidRegister );
	return true;
}

static bool testProgramInputGuards( void ) noexcept
{
	const SIRLangCIRFunction baselineFunction = { 6000, 0, 4, 3, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction code[] = { { LangOpConst, LangValueU16, 0, 0, 0, 0, 0, 4, 1 },
	                                         { LangOpConst, LangValueU16, 0, 1, 0, 0, 0, 2, 2 },
	                                         { LangOpAdd, LangValueU16, 0, 2, 0, 1, 0, 0, 3 },
	                                         { LangOpReturn, LangValueU16, 0, UINT32_MAX, 2, 0, 0, 0, 4 } };
	SIRLangCIRProgram program = makeProgram( &baselineFunction, code, 4 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	program.pFunctions = nullptr;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.pInstructions = nullptr;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.pParameterTypes = nullptr;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.nCallArgumentCount = 1;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.nCapabilityCount = 1;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.nFunctionCount = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.nRevision = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.nLayoutDigest = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	program = makeProgram( &baselineFunction, code, 4 );
	program.nBindingDigest = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	const SIRLangCIRFunction malformedFunctions[] = {
	    { 0, 0, 4, 3, 0, 0, LangValueU16 },     { 6000, 0, 4, 0, 0, 0, LangValueU16 },
	    { 6000, 0, 4, 65, 0, 0, LangValueU16 }, { 6000, 0, 0, 3, 0, 0, LangValueU16 },
	    { 6000, 0, 5, 3, 0, 0, LangValueU16 },  { 6000, 1, 4, 3, 0, 0, LangValueU16 },
	    { 6000, 0, 4, 3, 33, 0, LangValueU16 }, { 6000, 0, 4, 3, 1, 1, LangValueU16 } };
	for ( const SIRLangCIRFunction& malformed : malformedFunctions ) {
		program = makeProgram( &malformed, code, 4 );
		SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	}
	const sirLangValueKind_t nInvalidType = LangValueOther;
	const SIRLangCIRFunction parameterFunction = { 6001, 0, 2, 1, 1, 0, LangValueU16 };
	const SIRLangCIRInstruction parameterCode[] = { { LangOpParameter, LangValueU16, 0, 0, 0, 0, 0, 0, 1 },
	                                                  { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	program = makeProgram( &parameterFunction, parameterCode, 2 );
	program.pParameterTypes = &nInvalidType;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );

	static constexpr SIRLangCIRFunction szDuplicates[] = { { 6000, 0, 4, 3, 0, 0, LangValueU16 },
	                                                         { 6000, 4, 4, 3, 0, 0, LangValueU16 } };
	program = makeProgram( szDuplicates, code, 4 );
	program.nFunctionCount = 2;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidFormat );
	return true;
}

static bool testVerifierOperandGuards( void ) noexcept
{
	const SIRLangCIRFunction function = { 6100, 0, 4, 3, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction baseline[] = { { LangOpConst, LangValueU16, 0, 0, 0, 0, 0, 4, 1 },
	                                             { LangOpConst, LangValueU16, 0, 1, 0, 0, 0, 2, 2 },
	                                             { LangOpAdd, LangValueU16, 0, 2, 0, 1, 0, 0, 3 },
	                                             { LangOpReturn, LangValueU16, 0, UINT32_MAX, 2, 0, 0, 0, 4 } };
	SIRLangCIRInstruction code[4] = {};
	memcpy( code, baseline, sizeof( code ) );
	SIRLangCIRProgram program = makeProgram( &function, code, 4 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	code[0].nImmediate = 65536;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[0].iDestination = 3;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidRegister );
	memcpy( code, baseline, sizeof( code ) );
	code[1].iDestination = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidRegister );
	memcpy( code, baseline, sizeof( code ) );
	code[2].iFirstSource = 40;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].iSecondSource = 40;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eType = LangValueBool;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpEqual;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpLess;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpNot;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpAnd;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpOr;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpCall;
	code[2].iFirstSource = UINT32_MAX;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCall );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpCall;
	code[2].iFirstSource = 0;
	code[2].iSecondSource = 1;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCall );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpCall;
	code[2].iFirstSource = 0;
	code[2].iSecondSource = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpJump;
	code[2].iDestination = UINT32_MAX;
	code[2].nAuxiliary = 99;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidControlFlow );
	memcpy( code, baseline, sizeof( code ) );
	code[2].eOpcode = LangOpJumpFalse;
	code[2].iDestination = UINT32_MAX;
	code[2].nAuxiliary = 3;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidControlFlow );
	memcpy( code, baseline, sizeof( code ) );
	code[3].iDestination = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidRegister );
	memcpy( code, baseline, sizeof( code ) );
	code[3].iFirstSource = 30;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	const SIRLangCIRFunction voidFunction = { 6110, 0, 1, 1, 0, 0, LangValueVoid };
	SIRLangCIRInstruction voidReturn = { LangOpReturn, LangValueVoid, 0, UINT32_MAX, UINT32_MAX, 0, 0, 0, 1 };
	program = makeProgram( &voidFunction, &voidReturn, 1 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, makeInvocation( 6110 ) ).eError == LangVmOk );
	voidReturn.iFirstSource = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidType );
	return true;
}

static bool testRuntimeInputGuards( void ) noexcept
{
	const SIRLangCIRFunction function = { 6200, 0, 2, 1, 1, 0, LangValueU16 };
	const SIRLangCIRInstruction code[] = { { LangOpParameter, LangValueU16, 0, 0, 0, 0, 0, 0, 1 },
	                                         { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	SIRLangCIRProgram program = makeProgram( &function, code, 2 );
	SIRLangVMValue argument = { 5, LangValueU16 };
	SIRLangVMInvocation invocation = makeInvocation( 6200 );
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).result.nBits == 5 );
	invocation.nFuel = 0;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidFormat );
	invocation = makeInvocation( 6200 );
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nExpectedLayoutDigest = 0;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidFormat );
	invocation = makeInvocation( 6200 );
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nExpectedBindingDigest = 0;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidFormat );
	invocation = makeInvocation( 6200 );
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFunctionId = 0;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidArgument );
	invocation = makeInvocation( 6200 );
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidArgument );
	invocation.nArgumentCount = 1;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidArgument );
	invocation.pArguments = &argument;
	argument.nBits = 65536;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidType );
	argument = { 5, LangValueU8 };
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidType );
	const SIRLangCIRFunction floatFunction = { 6201, 0, 2, 1, 1, 0, LangValueF64 };
	const SIRLangCIRInstruction floatCode[] = { { LangOpParameter, LangValueF64, 0, 0, 0, 0, 0, 0, 1 },
	                                              { LangOpReturn, LangValueF64, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	const sirLangValueKind_t floatType = LangValueF64;
	program = makeProgram( &floatFunction, floatCode, 2 );
	program.pParameterTypes = &floatType;
	argument = { UINT64_MAX, LangValueF64 };
	invocation = makeInvocation( 6201 );
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	const SIRLangVMRunResult floatResult = SIRLangRunGraphVM( &program, invocation );
	SIR_TEST_CHECK( floatResult.eError == LangVmOk && floatResult.result.nBits == UINT64_MAX );
	return true;
}

struct SIRLangNativeResultFixture
{
	sirLangVMError_t eResult;
	sirLangValueKind_t eReturnType;
	uint64_t nBits;
	uint32_t nCalls;
};
static sirLangVMError_t customNative( const SIRLangVMCall& call, SIRLangVMValue *pOutput, void *pUser ) noexcept
{
	( void )call;
	SIRLangNativeResultFixture *pState = ( SIRLangNativeResultFixture * )pUser;
	++pState->nCalls;
	*pOutput = { pState->nBits, pState->eReturnType };
	return pState->eResult;
}

static bool testNativeOutputGuards( void ) noexcept
{
	const SIRLangCIRFunction function = { 6300, 0, 2, 1, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction code[] = { { LangOpCallNative, LangValueU16, 0, 0, 0, 0, 0, 0, 1 },
	                                         { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	SIRLangCIRCapability capability = { 6301, 6302, 1, 0, LangEffectPure, 0, 0, LangValueU16 };
	SIRLangCIRProgram program = makeProgram( &function, code, 2 );
	program.pCapabilities = &capability;
	program.nCapabilityCount = 1;
	SIRLangNativeResultFixture fixture = { LangVmOk, LangValueU16, 42, 0 };
	SIRLangVMInvocation invocation = makeInvocation( 6300 );
	invocation.pInvokeNative = customNative;
	invocation.pUser = &fixture;
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).result.nBits == 42 && fixture.nCalls == 1 );
	fixture = { LangVmInvalidCall, LangValueU16, 1, 0 };
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidCall && fixture.nCalls == 1 );
	fixture = { LangVmOk, LangValueU8, 1, 0 };
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidType && fixture.nCalls == 1 );
	fixture = { LangVmOk, LangValueU16, 65536, 0 };
	SIR_TEST_CHECK( SIRLangRunGraphVM( &program, invocation ).eError == LangVmInvalidType && fixture.nCalls == 1 );
	capability.nFunctionId = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCapability );
	capability.nFunctionId = 6301;
	capability.nSignatureId = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCapability );
	capability.nSignatureId = 6302;
	capability.nParameterCount = 33;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCapability );
	capability.nParameterCount = 1;
	capability.iFirstParameterType = 1;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmInvalidCapability );
	return true;
}

struct SIRLangVerifierCase
{
	sirLangOpcode_t eOpcode;
	sirLangValueKind_t eFirstType;
	sirLangValueKind_t eSecondType;
	sirLangValueKind_t eResultType;
	uint32_t iFirst;
	uint32_t iSecond;
};
static bool testRejectVerifierCase( const SIRLangVerifierCase& test ) noexcept
{
	const SIRLangCIRFunction function = { 6400, 0, 4, 3, 0, 0, test.eResultType };
	const SIRLangCIRInstruction code[] = { { LangOpConst, test.eFirstType, 0, 0, 0, 0, 0, 1, 1 },
	                                         { LangOpConst, test.eSecondType, 0, 1, 0, 0, 0, 2, 2 },
	                                         { test.eOpcode, test.eResultType, 0, 2, test.iFirst, test.iSecond, 0, 0, 3 },
	                                         { LangOpReturn, test.eResultType, 0, UINT32_MAX, 2, 0, 0, 0, 4 } };
	const SIRLangCIRProgram program = makeProgram( &function, code, 4 );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) != LangVmOk );
	return true;
}

static bool testVerifierTypeBranches( void ) noexcept
{
	static constexpr SIRLangVerifierCase s_szCases[] = {
	    { LangOpMove, LangValueU8, LangValueU16, LangValueU16, 0, 1 },
	    { LangOpMove, LangValueU16, LangValueU16, LangValueU16, 2, 1 },
	    { LangOpAdd, LangValueU8, LangValueU16, LangValueU16, 0, 1 },
	    { LangOpAdd, LangValueU16, LangValueU8, LangValueU16, 0, 1 },
	    { LangOpAdd, LangValueU16, LangValueU16, LangValueU8, 0, 1 },
	    { LangOpAdd, LangValueU16, LangValueU16, LangValueBool, 0, 1 },
	    { LangOpAdd, LangValueU16, LangValueU16, LangValueU16, 2, 1 },
	    { LangOpAdd, LangValueU16, LangValueU16, LangValueU16, 0, 2 },
	    { LangOpEqual, LangValueU16, LangValueU16, LangValueU16, 0, 1 },
	    { LangOpEqual, LangValueF32, LangValueF32, LangValueBool, 0, 1 },
	    { LangOpEqual, LangValueU16, LangValueU8, LangValueBool, 0, 1 },
	    { LangOpEqual, LangValueU16, LangValueU16, LangValueBool, 2, 1 },
	    { LangOpEqual, LangValueU16, LangValueU16, LangValueBool, 0, 2 },
	    { LangOpNot, LangValueU16, LangValueBool, LangValueBool, 0, 1 },
	    { LangOpNot, LangValueBool, LangValueBool, LangValueU16, 0, 1 },
	    { LangOpNot, LangValueBool, LangValueBool, LangValueBool, 2, 1 },
	    { LangOpAnd, LangValueU16, LangValueBool, LangValueBool, 0, 1 },
	    { LangOpAnd, LangValueBool, LangValueU16, LangValueBool, 0, 1 },
	    { LangOpAnd, LangValueBool, LangValueBool, LangValueU16, 0, 1 },
	    { LangOpAnd, LangValueBool, LangValueBool, LangValueBool, 2, 1 },
	    { LangOpAnd, LangValueBool, LangValueBool, LangValueBool, 0, 2 },
	    { LangOpOr, LangValueU16, LangValueBool, LangValueBool, 0, 1 },
	    { LangOpOr, LangValueBool, LangValueU16, LangValueBool, 0, 1 },
	    { LangOpOr, LangValueBool, LangValueBool, LangValueU16, 0, 1 },
	    { LangOpOr, LangValueBool, LangValueBool, LangValueBool, 2, 1 },
	    { LangOpOr, LangValueBool, LangValueBool, LangValueBool, 0, 2 },
	    { LangOpPhi, LangValueU8, LangValueU16, LangValueU16, 0, 1 },
	    { LangOpPhi, LangValueU16, LangValueU8, LangValueU16, 0, 1 },
	    { LangOpPhi, LangValueU16, LangValueU16, LangValueU16, 2, 1 },
	    { LangOpPhi, LangValueU16, LangValueU16, LangValueU16, 0, 2 } };
	for ( const SIRLangVerifierCase& test : s_szCases ) {
		SIR_TEST_CHECK( testRejectVerifierCase( test ) );
	}
	return true;
}

static bool testSignedPolarityBranches( void ) noexcept
{
	static constexpr SIRLangNumericCase s_szCases[] = {
	    { LangOpAdd, 3, UINT64_MAX, 2, LangVmOk },
	    { LangOpAdd, UINT64_MAX - 2, 1, UINT64_MAX - 1, LangVmOk },
	    { LangOpAdd, ( uint64_t )INT64_MIN, UINT64_MAX, 0, LangVmArithmeticOverflow },
	    { LangOpSubtract, 3, UINT64_MAX, 4, LangVmOk },
	    { LangOpSubtract, ( uint64_t )INT64_MAX, UINT64_MAX, 0, LangVmArithmeticOverflow },
	    { LangOpSubtract, UINT64_MAX - 2, UINT64_MAX, UINT64_MAX - 1, LangVmOk },
	    { LangOpMultiply, ( uint64_t )INT64_MAX, UINT64_MAX, ( uint64_t )( -INT64_MAX ), LangVmOk },
	    { LangOpMultiply, ( uint64_t )INT64_MAX, UINT64_MAX - 1, 0, LangVmArithmeticOverflow },
	    { LangOpMultiply, ( uint64_t )INT64_MIN, 2, 0, LangVmArithmeticOverflow },
	    { LangOpMultiply, UINT64_MAX - 2, UINT64_MAX - 1, 6, LangVmOk },
	    { LangOpMultiply, UINT64_MAX - 2, ( uint64_t )INT64_MIN, 0, LangVmArithmeticOverflow },
	    { LangOpMultiply, 0, ( uint64_t )INT64_MIN, 0, LangVmOk },
	    { LangOpDivide, ( uint64_t )INT64_MIN, 2, ( uint64_t )( INT64_MIN / 2 ), LangVmOk } };
	for ( const SIRLangNumericCase& test : s_szCases ) {
		SIR_TEST_CHECK( testNumericCase( LangValueI64, test ) );
	}
	static constexpr SIRLangNumericCase s_UnsignedZero = { LangOpMultiply, 4, 0, 0, LangVmOk };
	SIR_TEST_CHECK( testNumericCase( LangValueU64, s_UnsignedZero ) );
	return true;
}

int main( void )
{
	if ( !testIntegerWidths() || !testFloatingPointCanonicalConstants() || !testLogicAndComparisons() || !testRecursiveCallLimit() ||
	     !testNativeDispatchContracts() || !testProgramFormatRejections() || !testProgramInputGuards() || !testVerifierOperandGuards() ||
	     !testRuntimeInputGuards() || !testNativeOutputGuards() || !testVerifierTypeBranches() || !testSignedPolarityBranches() ) {
		return 1;
	}
	puts( "GraphVM numeric and canonical constant tests passed" );
	return 0;
}
