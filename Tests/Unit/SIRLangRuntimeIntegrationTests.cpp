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

#include <Scripting/Core/SIRScriptServer.h>
#include <Scripting/Core/SIRScriptCachedProgramSource.h>
#include <Scripting/Language/SIRLangGraphVMBackend.h>
#include <Scripting/Language/SIRLangSourceCompiler.h>

#include <assert.h>
#include <chrono>
#include <filesystem>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <string>

struct SIRLangRuntimeFixture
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
	SIRLangCIRFunction szDecodedFunctions[32];
	SIRLangCIRInstruction szDecodedInstructions[512];
	sirLangValueKind_t szDecodedTypes[128];
	uint32_t szDecodedArgs[128];
	SIRLangGraphVMProgramSlot programSlots[1];
	SIRLangGraphVMInstanceSlot instanceSlots[2];
	SIRLangGraphVMBackend backend;
	SIRLangCompileWorkspace compiler;
	uint8_t szBytecode[32768];
};
static void initCompiler( SIRLangRuntimeFixture *pFixture, uint64_t nBindingDigest ) noexcept
{
	SIRLangCompileWorkspace& workspace = pFixture->compiler;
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
	workspace.cir.nBindingDigest = nBindingDigest;
	workspace.effects.pFunctions = pFixture->szEffects;
	workspace.effects.nCapacity = 32;
}

static void initBackend( SIRLangRuntimeFixture *pFixture, uint64_t nBindingDigest ) noexcept
{
	SIRLangGraphVMProgramSlot& slot = pFixture->programSlots[0];
	slot.storage.pFunctions = pFixture->szDecodedFunctions;
	slot.storage.nFunctionCapacity = 32;
	slot.storage.pInstructions = pFixture->szDecodedInstructions;
	slot.storage.nInstructionCapacity = 512;
	slot.storage.pParameterTypes = pFixture->szDecodedTypes;
	slot.storage.nParameterTypeCapacity = 128;
	slot.storage.pCallArguments = pFixture->szDecodedArgs;
	slot.storage.nCallArgumentCapacity = 128;
	SIRLangGraphVMBackend& backend = pFixture->backend;
	backend.pPrograms = pFixture->programSlots;
	backend.nProgramCapacity = 1;
	backend.pInstances = pFixture->instanceSlots;
	backend.nInstanceCapacity = 2;
	backend.nFormatId = 77;
	backend.nSchemaId = 201;
	backend.nLayoutDigest = 301;
	backend.nBindingDigest = nBindingDigest;
	backend.nFuelPerInvoke = 128;
}

static sirScriptResult_t runtimeTestAlloc( void *, uint32_t nBytes, uint32_t nAlignment, SIRScriptPayloadAllocation *pResult ) noexcept
{
	if ( pResult == nullptr || nBytes == 0 || nAlignment > alignof( max_align_t ) ) {
		return ScriptInvalidArgument;
	}
	void *pMemory = malloc( nBytes );
	if ( pMemory == nullptr ) {
		return ScriptCapacityExceeded;
	}
	*pResult = { pMemory, ( uint64_t )( uintptr_t )pMemory };
	return ScriptOk;
}

static void runtimeTestFree( void *, SIRScriptPayloadAllocation allocation ) noexcept
{
	free( allocation.pData );
}

static void testRealSourceThroughRuntime( void )
{
	static SIRLangRuntimeFixture s_Fixture = {};
	SIRScriptArtifactCache cache;
	SIRScriptCachedProgramSource source;
	SIRScriptServer server;
	SIRScriptBindingRegistry& bindings = server.bindings();
	assert( bindings.publish() == ScriptOk );
	const uint64_t nFingerprint = bindings.schemaFingerprint();
	assert( nFingerprint != 0 );

	initCompiler( &s_Fixture, nFingerprint );
	static constexpr char szSource[] = "function identity(u16 value) returns u16 {\n"
	                                   "    return value;\n"
	                                   "}\n"
	                                   "function gravity() returns f64 { return -7.5; }\n"
	                                   "function sentinel() returns i8 { return -128; }";
	assert( SIRLangCompileSource( { ( const uint8_t * )szSource, sizeof( szSource ) - 1 }, &s_Fixture.compiler ) );
	assert( s_Fixture.compiler.cir.program.nFunctionCount == 3 );
	const uint64_t nMethodId = s_Fixture.compiler.cir.program.pFunctions[0].nFunctionId;
	const uint64_t nGravityId = s_Fixture.compiler.cir.program.pFunctions[1].nFunctionId;
	const uint64_t nSentinelId = s_Fixture.compiler.cir.program.pFunctions[2].nFunctionId;
	uint32_t nEncoded = 0;
	assert( SIRLangEncodeGraphVM( &s_Fixture.compiler.cir.program, s_Fixture.szBytecode, sizeof( s_Fixture.szBytecode ), &nEncoded ) ==
	        LangVmOk );

	const std::filesystem::path root =
	    std::filesystem::temp_directory_path() /
	    ( "sir-lang-runtime-" + std::to_string( std::chrono::steady_clock::now().time_since_epoch().count() ) );
	assert( std::filesystem::create_directory( root ) );
	assert( cache.configure( root.string().c_str(), 32768 ) == ScriptOk );
	const SIRScriptCodeArtifact artifact = { 123, 222, 1, 77, nFingerprint, 88, 901 };
	SIRScriptCacheKey key = {};
	assert( SIRScriptArtifactCache::makeKey( szSource, sizeof( szSource ) - 1, &key ) == ScriptOk );
	SIRScriptCachedArtifact descriptor = {};
	assert( cache.store( artifact, key, s_Fixture.szBytecode, nEncoded, 8, &descriptor ) == ScriptOk );

	const SIRScriptPayloadAllocatorAPI allocator = {
	    SIR_SCRIPT_PAYLOAD_ALLOCATOR_ABI_REVISION, nullptr, 32768, 8, runtimeTestAlloc, runtimeTestFree };
	assert( source.configure( &cache, allocator, 32768 ) == ScriptOk );
	SIRScriptCachedEntryHandle entry = {};
	assert( source.registerArtifact( descriptor, &entry ) == ScriptOk );
	assert( server.codeManager().configure( 88, source.makeProgramSourceAPI() ) == ScriptOk );
	assert( server.useCodeManagerSource() == ScriptOk );
	SIRScriptCodeHandle code = {};
	assert( server.codeManager().stage( artifact, &code ) == ScriptOk );
	assert( server.codeManager().activate( code ) == ScriptOk );

	initBackend( &s_Fixture, nFingerprint );
	SIRScriptRuntime& runtime = server.runtime();
	assert( runtime.registerBackend( 123, SIRLangGraphVMBackendAPI( &s_Fixture.backend ) ) == ScriptOk );
	assert( runtime.startBackend( 123 ) == ScriptOk );
	SIRScriptProgramHandle program = {};
	assert( runtime.loadProgram( 123, 222, 1, &program ) == ScriptOk );
	assert( source.stats().nActiveLeases == 1 );
	SIRScriptInstanceHandle instance = {};
	assert( runtime.createInstance( program, 456, &instance ) == ScriptOk );

	const SIRLangVMValue argument = { 42, LangValueU16 };
	SIRLangVMValue result = {};
	assert( runtime.invoke( instance, nMethodId, { &argument, sizeof( argument ), alignof( SIRLangVMValue ) },
	                        { &result, sizeof( result ), alignof( SIRLangVMValue ) } ) == ScriptOk );
	assert( result.nBits == 42 && result.eType == LangValueU16 );
	result = {};
	assert( runtime.invoke( instance, nGravityId, { nullptr, 0, alignof( SIRLangVMValue ) },
	                        { &result, sizeof( result ), alignof( SIRLangVMValue ) } ) == ScriptOk );
	assert( result.nBits == UINT64_C( 0xc01e000000000000 ) && result.eType == LangValueF64 );
	result = {};
	assert( runtime.invoke( instance, nSentinelId, { nullptr, 0, alignof( SIRLangVMValue ) },
	                        { &result, sizeof( result ), alignof( SIRLangVMValue ) } ) == ScriptOk );
	assert( result.nBits == UINT64_C( 0xffffffffffffff80 ) && result.eType == LangValueI8 );
	assert( runtime.unloadProgram( program ) == ScriptBusy );
	assert( source.unregisterArtifact( entry ) == ScriptBusy );

	assert( runtime.destroyInstance( instance ) == ScriptOk );
	assert( runtime.unloadProgram( program ) == ScriptOk );
	assert( server.codeManager().stats().nActiveRuntimeLeases == 0 );
	assert( runtime.stopBackend( 123 ) == ScriptOk );
	assert( runtime.unregisterBackend( 123 ) == ScriptOk );
	assert( server.codeManager().shutdown() == ScriptOk );
	assert( source.stats().nActiveLeases == 0 );
	assert( source.unregisterArtifact( entry ) == ScriptOk );
	assert( source.shutdown() == ScriptOk );
	assert( cache.erase( key ) == ScriptOk );
	assert( std::filesystem::remove_all( root ) > 0 );
}

int main( void )
{
	testRealSourceThroughRuntime();
	return 0;
}
