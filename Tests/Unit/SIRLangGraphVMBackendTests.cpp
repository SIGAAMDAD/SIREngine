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

#include <Scripting/Language/SIRLangGraphVMBackend.h>
#include <Scripting/Language/SIRLangNativeBinding.h>

#include <assert.h>
#include <string.h>

static SIRLangCIRInstruction makeInstruction( sirLangOpcode_t eOpcode, sirLangValueKind_t eType, uint32_t iDestination,
                                                uint32_t iFirstSource ) noexcept
{
	SIRLangCIRInstruction instruction = {};
	instruction.eOpcode = eOpcode;
	instruction.eType = eType;
	instruction.iDestination = iDestination;
	instruction.iFirstSource = iFirstSource;
	return instruction;
}

static void testBackendLifecycle( void ) noexcept
{
	const SIRLangCIRFunction function = { 99, 0, 2, 1, 1, 0, LangValueU16 };
	const SIRLangCIRInstruction szInstructions[] = { makeInstruction( LangOpParameter, LangValueU16, 0, 0 ),
	                                                   makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, 0 ) };
	const sirLangValueKind_t parameter = LangValueU16;
	SIRLangCIRProgram program = {};
	program.pFunctions = &function;
	program.nFunctionCount = 1;
	program.pInstructions = szInstructions;
	program.nInstructionCount = 2;
	program.pParameterTypes = &parameter;
	program.nParameterTypeCount = 1;
	program.nSchemaId = 201;
	program.nLayoutDigest = 301;
	program.nBindingDigest = 401;
	program.nRevision = SIR_LANG_VM_VERSION;
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );

	uint8_t szBytecode[1024] = {};
	uint32_t nBytes = 0;
	assert( SIRLangEncodeGraphVM( &program, szBytecode, sizeof( szBytecode ), &nBytes ) == LangVmOk );

	SIRLangCIRFunction szDecodedFunctions[4] = {};
	SIRLangCIRInstruction szDecodedInstructions[16] = {};
	sirLangValueKind_t szDecodedParameters[8] = {};
	uint32_t szDecodedCallArguments[8] = {};
	SIRLangGraphVMProgramSlot programs[1] = {};
	programs[0].storage.pFunctions = szDecodedFunctions;
	programs[0].storage.nFunctionCapacity = 4;
	programs[0].storage.pInstructions = szDecodedInstructions;
	programs[0].storage.nInstructionCapacity = 16;
	programs[0].storage.pParameterTypes = szDecodedParameters;
	programs[0].storage.nParameterTypeCapacity = 8;
	programs[0].storage.pCallArguments = szDecodedCallArguments;
	programs[0].storage.nCallArgumentCapacity = 8;

	SIRLangGraphVMInstanceSlot instances[2] = {};
	SIRLangGraphVMBackend backend = {};
	backend.pPrograms = programs;
	backend.nProgramCapacity = 1;
	backend.pInstances = instances;
	backend.nInstanceCapacity = 2;
	backend.nFormatId = 77;
	backend.nSchemaId = 201;
	backend.nLayoutDigest = 301;
	backend.nBindingDigest = 401;
	backend.nFuelPerInvoke = 64;
	const SIRScriptBackendAPI api = SIRLangGraphVMBackendAPI( &backend );
	assert( api.nABIRevision == SIR_SCRIPT_BACKEND_ABI_REVISION );
	assert( api.pStart( api.pUser ) == ScriptOk );

	SIRScriptProgramView view = { 100, 1, 77, szBytecode, nBytes, alignof( uint64_t ) };
	uint64_t nProgramToken = 0;
	assert( api.pLoadProgram( api.pUser, view, &nProgramToken ) == ScriptOk );
	assert( nProgramToken != 0 );
	uint64_t nDuplicate = 0;
	assert( api.pLoadProgram( api.pUser, view, &nDuplicate ) == ScriptCapacityExceeded );

	uint64_t nInstanceToken = 0;
	assert( api.pCreateInstance( api.pUser, nProgramToken, 202, &nInstanceToken ) == ScriptOk );
	assert( api.pInitializeInstance( api.pUser, nInstanceToken ) == ScriptOk );

	const SIRLangVMValue argument = { 42, LangValueU16 };
	SIRLangVMValue output = {};
	const SIRScriptInvokeRequest call = { nInstanceToken,
	                                        99,
	                                        { &argument, sizeof( argument ), alignof( SIRLangVMValue ) },
	                                        { &output, sizeof( output ), alignof( SIRLangVMValue ) } };
	assert( api.pInvoke( api.pUser, &call ) == ScriptOk );
	assert( output.eType == LangValueU16 && output.nBits == 42 );

	SIRScriptInvokeRequest wrong = call;
	wrong.nMethodId = 1234;
	assert( api.pInvoke( api.pUser, &wrong ) == ScriptNotFound );
	wrong = call;
	wrong.arguments.nBytes = 0;
	assert( api.pInvoke( api.pUser, &wrong ) == ScriptTypeMismatch );

	api.pShutdownInstance( api.pUser, nInstanceToken );
	api.pDestroyInstance( api.pUser, nInstanceToken );
	assert( api.pInvoke( api.pUser, &call ) == ScriptInvalidHandle );
	api.pUnloadProgram( api.pUser, nProgramToken );
	szBytecode[nBytes - 1] ^= 1;
	assert( api.pLoadProgram( api.pUser, view, &nDuplicate ) == ScriptTypeMismatch );
	api.pStop( api.pUser );
}

static sirScriptResult_t testNativeThunk( void *, SIRScriptReadFrame arguments, SIRScriptWriteFrame result ) noexcept
{
	if ( arguments.nBytes != sizeof( SIRLangVMValue ) || result.nBytes != sizeof( SIRLangVMValue ) ) {
		return ScriptTypeMismatch;
	}
	const SIRLangVMValue& input = *( const SIRLangVMValue * )arguments.pData;
	SIRLangVMValue *pOutput = ( SIRLangVMValue * )result.pData;
	*pOutput = { input.nBits + 1, input.eType };
	return ScriptOk;
}

static void testImmutableNativeBinding( void ) noexcept
{
	SIRScriptBindingRegistry registry;
	constexpr uint32_t TYPE_FLAGS = ScriptTypePlainBytes | ScriptTypeNoPointers;
	assert( registry.registerType( { 10, sizeof( SIRLangVMValue ), alignof( SIRLangVMValue ), TYPE_FLAGS } ) == ScriptOk );
	assert( registry.registerType( { 11, sizeof( SIRLangVMValue ), alignof( SIRLangVMValue ), TYPE_FLAGS } ) == ScriptOk );
	assert( registry.registerFunction( { 999, 123, 10, 11, 0, 1, LangEffectStateRead }, testNativeThunk, nullptr ) ==
	        ScriptOk );
	assert( registry.publish() == ScriptOk );
	const SIRLangNativeBindingContext context = { &registry, registry.schemaFingerprint(), 0 };
	const SIRLangVMValue input = { 7, LangValueU16 };
	SIRLangVMCall call = {};
	call.nFunctionId = 999;
	call.nSignatureId = 123;
	call.nBindingRevision = 1;
	call.nOwnerLane = 0;
	call.nEffects = LangEffectStateRead;
	call.pArguments = &input;
	call.nArgumentCount = 1;
	SIRLangVMValue output = {};
	assert( SIRLangInvokeNativeBinding( call, &output, ( void * )&context ) == LangVmOk );
	assert( output.nBits == 8 && output.eType == LangValueU16 );
	call.nEffects = LangEffectStateWrite;
	assert( SIRLangInvokeNativeBinding( call, &output, ( void * )&context ) == LangVmInvalidCapability );
	call.nEffects = LangEffectStateRead;
	call.nBindingRevision = 2;
	assert( SIRLangInvokeNativeBinding( call, &output, ( void * )&context ) == LangVmInvalidCapability );
}

static void testNativeBytecodeThroughBackend( void ) noexcept
{
	SIRScriptBindingRegistry registry;
	constexpr uint32_t TYPE_FLAGS = ScriptTypePlainBytes | ScriptTypeNoPointers;
	assert( registry.registerType( { 10, sizeof( SIRLangVMValue ), alignof( SIRLangVMValue ), TYPE_FLAGS } ) == ScriptOk );
	assert( registry.registerType( { 11, sizeof( SIRLangVMValue ), alignof( SIRLangVMValue ), TYPE_FLAGS } ) == ScriptOk );
	assert( registry.registerFunction( { 999, 123, 10, 11, 0, 1, LangEffectStateRead }, testNativeThunk, nullptr ) ==
	        ScriptOk );
	assert( registry.publish() == ScriptOk );
	const uint64_t nBindingDigest = registry.schemaFingerprint();

	const SIRLangCIRFunction function = { 81, 0, 3, 2, 0, 0, LangValueU16 };
	SIRLangCIRInstruction szInstructions[] = { makeInstruction( LangOpConst, LangValueU16, 0, 0 ),
	                                             makeInstruction( LangOpCallNative, LangValueU16, 1, 0 ),
	                                             makeInstruction( LangOpReturn, LangValueU16, UINT32_MAX, 1 ) };
	szInstructions[0].nImmediate = 21;
	szInstructions[1].iSecondSource = 1;
	const uint32_t iCallArgument = 0;
	const sirLangValueKind_t eParameter = LangValueU16;
	const SIRLangCIRCapability capability = { 999, 123, 1, 0, LangEffectStateRead, 0, 1, LangValueU16 };
	SIRLangCIRProgram program = {};
	program.pFunctions = &function;
	program.nFunctionCount = 1;
	program.pInstructions = szInstructions;
	program.nInstructionCount = 3;
	program.pParameterTypes = &eParameter;
	program.nParameterTypeCount = 1;
	program.pCallArguments = &iCallArgument;
	program.nCallArgumentCount = 1;
	program.pCapabilities = &capability;
	program.nCapabilityCount = 1;
	program.nSchemaId = 201;
	program.nLayoutDigest = 301;
	program.nBindingDigest = nBindingDigest;
	program.nRevision = SIR_LANG_VM_VERSION;
	assert( SIRLangVerifyCIR( &program ) == LangVmOk );

	uint8_t szBytecode[1024] = {};
	uint32_t nBytecode = 0;
	assert( SIRLangEncodeGraphVM( &program, szBytecode, sizeof( szBytecode ), &nBytecode ) == LangVmOk );

	SIRLangCIRFunction szDecodedFunctions[2] = {};
	SIRLangCIRInstruction szDecodedInstructions[8] = {};
	sirLangValueKind_t szDecodedParameters[4] = {};
	uint32_t szDecodedArgs[4] = {};
	SIRLangGraphVMProgramSlot programs[1] = {};
	programs[0].storage.pFunctions = szDecodedFunctions;
	programs[0].storage.nFunctionCapacity = 2;
	programs[0].storage.pInstructions = szDecodedInstructions;
	programs[0].storage.nInstructionCapacity = 8;
	programs[0].storage.pParameterTypes = szDecodedParameters;
	programs[0].storage.nParameterTypeCapacity = 4;
	programs[0].storage.pCallArguments = szDecodedArgs;
	programs[0].storage.nCallArgumentCapacity = 4;
	programs[0].storage.pCapabilities = &capability;
	programs[0].storage.nCapabilityCount = 1;

	SIRLangGraphVMInstanceSlot instances[1] = {};
	const SIRLangNativeBindingContext nativeContext = { &registry, nBindingDigest, 0 };
	SIRLangGraphVMBackend backend = {};
	backend.pPrograms = programs;
	backend.nProgramCapacity = 1;
	backend.pInstances = instances;
	backend.nInstanceCapacity = 1;
	backend.nFormatId = 77;
	backend.nSchemaId = 201;
	backend.nLayoutDigest = 301;
	backend.nBindingDigest = nBindingDigest;
	backend.nFuelPerInvoke = 32;
	backend.pNativeCall = SIRLangInvokeNativeBinding;
	backend.pNativeUser = ( void * )&nativeContext;

	const SIRScriptBackendAPI api = SIRLangGraphVMBackendAPI( &backend );
	assert( api.pStart( api.pUser ) == ScriptOk );
	const SIRScriptProgramView view = { 100, 1, 77, szBytecode, nBytecode, alignof( uint64_t ) };
	uint64_t nProgramToken = 0;
	assert( api.pLoadProgram( api.pUser, view, &nProgramToken ) == ScriptOk );

	uint64_t nInstanceToken = 0;
	assert( api.pCreateInstance( api.pUser, nProgramToken, 50, &nInstanceToken ) == ScriptOk );
	assert( api.pInitializeInstance( api.pUser, nInstanceToken ) == ScriptOk );
	SIRLangVMValue output = {};
	const SIRScriptInvokeRequest call = {
	    nInstanceToken, 81, { nullptr, 0, 1 }, { &output, sizeof( output ), alignof( SIRLangVMValue ) } };
	assert( api.pInvoke( api.pUser, &call ) == ScriptOk );
	assert( output.eType == LangValueU16 && output.nBits == 22 );

	backend.pNativeCall = nullptr;
	assert( api.pInvoke( api.pUser, &call ) == ScriptBackendFailure );
	api.pShutdownInstance( api.pUser, nInstanceToken );
	api.pDestroyInstance( api.pUser, nInstanceToken );
	api.pUnloadProgram( api.pUser, nProgramToken );
	api.pStop( api.pUser );
}

int main( void )
{
	testBackendLifecycle();
	testImmutableNativeBinding();
	testNativeBytecodeThroughBackend();
	return 0;
}
