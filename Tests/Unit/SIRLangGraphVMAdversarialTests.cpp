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

#include <stdio.h>
#include <string.h>

#define SIR_TEST_CHECK( expression )                                                                                                       \
	do {                                                                                                                                   \
		if ( !( expression ) ) {                                                                                                           \
			fprintf( stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression );                                                             \
			return false;                                                                                                                  \
		}                                                                                                                                  \
	} while ( 0 )

static bool testAdversarialCIR( void ) noexcept
{
	const SIRLangCIRFunction function = { 900, 0, 2, 1, 0, 0, LangValueU16 };
	const SIRLangCIRInstruction baseline[] = { { LangOpConst, LangValueU16, 0, 0, 0, 0, 0, 42, 1 },
	                                             { LangOpReturn, LangValueU16, 0, UINT32_MAX, 0, 0, 0, 0, 2 } };
	SIRLangCIRInstruction instructions[2] = {};
	SIRLangCIRProgram program = {};
	static const sirLangValueKind_t szTypes[] = { LangValueU16 };
	program.pParameterTypes = szTypes;
	program.nParameterTypeCount = 1;
	program.pFunctions = &function;
	program.nFunctionCount = 1;
	program.pInstructions = instructions;
	program.nInstructionCount = 2;
	program.nSchemaId = 1;
	program.nLayoutDigest = 2;
	program.nBindingDigest = 3;
	program.nRevision = SIR_LANG_VM_VERSION;
	SIRLangVMInvocation invocation = {};
	invocation.nFunctionId = 900;
	invocation.nFuel = 32;
	invocation.nExpectedLayoutDigest = 2;
	invocation.nExpectedBindingDigest = 3;
	memcpy( instructions, baseline, sizeof( instructions ) );
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) == LangVmOk );
	const SIRLangVMRunResult initial = SIRLangRunGraphVM( &program, invocation );
	SIR_TEST_CHECK( initial.eError == LangVmOk && initial.result.nBits == 42 );

	// Every individual field is mutated independently. Invalid bytecode must
	// be rejected deterministically; accepted bytecode must execute without
	// invalid memory access or nondeterministic result changes.
	static constexpr uint64_t s_szValues[] = { 0, 1, 2, 3, 4, 15, 16, 31, 32, 63, 64, 65, 255, 256, UINT32_MAX, UINT64_MAX };
	for ( uint32_t iInstruction = 0; iInstruction < 2; ++iInstruction ) {
		for ( uint32_t iField = 0; iField < 8; ++iField ) {
			for ( uint64_t nValue : s_szValues ) {
				memcpy( instructions, baseline, sizeof( instructions ) );
				SIRLangCIRInstruction& item = instructions[iInstruction];
				switch ( iField ) {
				case 0:
					item.eOpcode = ( sirLangOpcode_t )nValue;
					break;
				case 1:
					item.eType = ( sirLangValueKind_t )nValue;
					break;
				case 2:
					item.nFlags = ( uint16_t )nValue;
					break;
				case 3:
					item.iDestination = ( uint32_t )nValue;
					break;
				case 4:
					item.iFirstSource = ( uint32_t )nValue;
					break;
				case 5:
					item.iSecondSource = ( uint32_t )nValue;
					break;
				case 6:
					item.nAuxiliary = ( uint32_t )nValue;
					break;
				case 7:
					item.nImmediate = nValue;
					break;
				}
				const sirLangVMError_t eFirst = SIRLangVerifyCIR( &program );
				const sirLangVMError_t eSecond = SIRLangVerifyCIR( &program );
				SIR_TEST_CHECK( eFirst == eSecond );
				if ( eFirst == LangVmOk ) {
					const SIRLangVMRunResult first = SIRLangRunGraphVM( &program, invocation );
					const SIRLangVMRunResult second = SIRLangRunGraphVM( &program, invocation );
					SIR_TEST_CHECK( first.eError == second.eError && first.result.eType == second.result.eType &&
					                first.result.nBits == second.result.nBits && first.nFuelConsumed == second.nFuelConsumed );
				}
			}
		}
	}
	memcpy( instructions, baseline, sizeof( instructions ) );
	// Failures on malformed program metadata must not dereference missing
	// function, instruction, call-argument or capability buffers.
	SIR_TEST_CHECK( SIRLangVerifyCIR( nullptr ) == LangVmInvalidFormat );
	program.pFunctions = nullptr;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) != LangVmOk );
	program.pFunctions = &function;
	program.pInstructions = nullptr;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) != LangVmOk );
	program.pInstructions = instructions;
	program.nRevision = 0;
	SIR_TEST_CHECK( SIRLangVerifyCIR( &program ) != LangVmOk );
	return true;
}

int main( void )
{
	if ( !testAdversarialCIR() ) {
		return 1;
	}
	puts( "GraphVM adversarial CIR: PASS" );
	return 0;
}
