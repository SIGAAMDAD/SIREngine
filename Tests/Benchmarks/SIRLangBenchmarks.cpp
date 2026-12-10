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

#include <Scripting/Core/SIRScriptBindingRegistry.h>
#include <Scripting/Language/SIRLangBytecode.h>
#include <Scripting/Language/SIRLangNativeBinding.h>

#include <benchmark/benchmark.h>

static SIRLangCIRProgram makeScalarProgram( SIRLangCIRFunction *pFunction, SIRLangCIRInstruction szInstructions[2],
                                              sirLangValueKind_t *pType ) noexcept
{

	*pFunction = { 100, 0, 2, 1, 1, 0, LangValueU16 };
	szInstructions[0] = { LangOpParameter, LangValueU16, 0, 0, 0, 0, 0, 0, 0 };
	szInstructions[1] = { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 0 };
	*pType = LangValueU16;
	SIRLangCIRProgram program = {};
	program.pFunctions = pFunction;
	program.nFunctionCount = 1;
	program.pInstructions = szInstructions;
	program.nInstructionCount = 2;
	program.pParameterTypes = pType;
	program.nParameterTypeCount = 1;
	program.nSchemaId = 1;
	program.nLayoutDigest = 2;
	program.nBindingDigest = 3;
	program.nRevision = SIR_LANG_VM_VERSION;
	return program;
}

static void SIRBenchmarkGraphVMScalarInvoke( benchmark::SIRState& state )
{
	SIRLangCIRFunction function = {};
	SIRLangCIRInstruction szInstructions[2] = {};
	sirLangValueKind_t eParameter = LangValueU16;
	const SIRLangCIRProgram program = makeScalarProgram( &function, szInstructions, &eParameter );
	if ( SIRLangVerifyCIR( &program ) != LangVmOk ) {
		state.SkipWithError( "invalid GraphVM fixture" );
		return;
	}

	const SIRLangVMValue argument = { 42, LangValueU16 };
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = function.nFunctionId;
	invocation.pArguments = &argument;
	invocation.nArgumentCount = 1;
	invocation.nFuel = 16;
	invocation.nExpectedLayoutDigest = program.nLayoutDigest;
	invocation.nExpectedBindingDigest = program.nBindingDigest;
	for ( auto _ : state ) {
		( void )_;
		const SIRLangVMRunResult result = SIRLangRunGraphVM( &program, invocation );
		if ( result.eError != LangVmOk || result.result.nBits != 42 ) {
			state.SkipWithError( "GraphVM invocation failed" );
			break;
		}
		benchmark::DoNotOptimize( result.result.nBits );
	}
}
BENCHMARK( SIRBenchmarkGraphVMScalarInvoke );

static void SIRBenchmarkGraphVMBytecodeDecode( benchmark::SIRState& state )
{
	SIRLangCIRFunction function = {};
	SIRLangCIRInstruction szInstructions[2] = {};
	sirLangValueKind_t eParameter = LangValueU16;
	const SIRLangCIRProgram program = makeScalarProgram( &function, szInstructions, &eParameter );
	uint8_t szBytecode[1024] = {};
	uint32_t nBytes = 0;
	if ( SIRLangEncodeGraphVM( &program, szBytecode, sizeof( szBytecode ), &nBytes ) != LangVmOk ) {
		state.SkipWithError( "GraphVM serialization failed" );
		return;
	}

	SIRLangCIRFunction szDecodedFunctions[2] = {};
	SIRLangCIRInstruction szDecodedInstructions[4] = {};
	sirLangValueKind_t szDecodedTypes[4] = {};
	uint32_t szDecodedArgs[4] = {};
	SIRLangCIRStorage storage = {};
	storage.pFunctions = szDecodedFunctions;
	storage.nFunctionCapacity = 2;
	storage.pInstructions = szDecodedInstructions;
	storage.nInstructionCapacity = 4;
	storage.pParameterTypes = szDecodedTypes;
	storage.nParameterTypeCapacity = 4;
	storage.pCallArguments = szDecodedArgs;
	storage.nCallArgumentCapacity = 4;

	for ( auto _ : state ) {
		( void )_;
		const sirLangVMError_t eResult = SIRLangDecodeGraphVM( szBytecode, nBytes, &storage );
		if ( eResult != LangVmOk ) {
			state.SkipWithError( "GraphVM bytecode decode failed" );
			break;
		}
		benchmark::DoNotOptimize( storage.program.nFunctionCount );
	}
	state.SetBytesProcessed( state.iterations() * nBytes );
}
BENCHMARK( SIRBenchmarkGraphVMBytecodeDecode );

static sirScriptResult_t sirBenchmarkNativeThunk( void *, SIRScriptReadFrame arguments, SIRScriptWriteFrame result ) noexcept
{
	if ( arguments.nBytes != sizeof( SIRLangVMValue ) || result.nBytes != sizeof( SIRLangVMValue ) ) {
		return ScriptTypeMismatch;
	}
	const SIRLangVMValue& input = *( const SIRLangVMValue * )arguments.pData;
	*( SIRLangVMValue * )result.pData = { input.nBits + 1, input.eType };
	return ScriptOk;
}

static void SIRBenchmarkGraphVMNativeBinding( benchmark::SIRState& state )
{
	SIRScriptBindingRegistry registry;
	constexpr uint32_t TYPE_FLAGS = ScriptTypePlainBytes | ScriptTypeNoPointers;
	if ( registry.registerType( { 10, sizeof( SIRLangVMValue ), alignof( SIRLangVMValue ), TYPE_FLAGS } ) != ScriptOk ||
	     registry.registerType( { 11, sizeof( SIRLangVMValue ), alignof( SIRLangVMValue ), TYPE_FLAGS } ) != ScriptOk ||
	     registry.registerFunction( { 999, 123, 10, 11, 0, 1, LangEffectStateRead }, sirBenchmarkNativeThunk, nullptr ) !=
	         ScriptOk ||
	     registry.publish() != ScriptOk ) {
		state.SkipWithError( "native registry setup failed" );
		return;
	}

	const SIRLangNativeBindingContext context = { &registry, registry.schemaFingerprint(), 0 };
	const SIRLangVMValue argument = { 42, LangValueU16 };
	const SIRLangVMCall call = { 999, 123, 1, 0, LangEffectStateRead, &argument, 1 };
	for ( auto _ : state ) {
		( void )_;
		SIRLangVMValue result = {};
		const sirLangVMError_t eResult = SIRLangInvokeNativeBinding( call, &result, ( void * )&context );
		if ( eResult != LangVmOk || result.nBits != 43 ) {
			state.SkipWithError( "native dispatch failed" );
			break;
		}
		benchmark::DoNotOptimize( result.nBits );
	}
}
BENCHMARK( SIRBenchmarkGraphVMNativeBinding );
