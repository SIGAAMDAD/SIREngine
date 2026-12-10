/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_LANG_GRAPH_VM_H__
#define __SIR_LANG_GRAPH_VM_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangTypeSystem.h>

constexpr uint32_t SIR_LANG_VM_VERSION = 1;
constexpr uint32_t SIR_LANG_VM_MAX_REGISTERS = 64;
constexpr uint32_t SIR_LANG_VM_MAX_FRAMES = 32;
constexpr uint32_t SIR_LANG_VM_MAX_PARAMETERS = 32;

enum class SIRLangOpcode : uint8_t
{
	LangOpConst = 0,
	LangOpParameter,
	LangOpMove,
	LangOpAdd,
	LangOpSubtract,
	LangOpMultiply,
	LangOpDivide,
	LangOpEqual,
	LangOpLess,
	LangOpLessEqual,
	LangOpNot,
	LangOpAnd,
	LangOpOr,
	LangOpJump,
	LangOpJumpFalse,
	LangOpCall,
	LangOpCallNative,
	LangOpReturn,
	LangOpPhi
};

enum class SIRLangVMError : uint8_t
{
	LangVmOk = 0,
	LangVmInvalidArgument,
	LangVmInvalidFormat,
	LangVmInvalidOpcode,
	LangVmInvalidRegister,
	LangVmInvalidType,
	LangVmInvalidControlFlow,
	LangVmInvalidCall,
	LangVmInvalidCapability,
	LangVmDivideZero,
	LangVmArithmeticOverflow,
	LangVmFuelExhausted,
	LangVmStackOverflow,
	LangVmCapacity,
	LangVmUninitialized
};

enum class SIRLangCapabilityEffect : uint32_t
{
	LangEffectPure = 0,
	LangEffectStateRead = 1U,
	LangEffectStateWrite = 2U,
	LangEffectEmit = 4U,
	LangEffectAllocate = 8U,
	LangEffectSuspend = 16U,
	LangEffectNondeterministic = 32U,
	LangEffectReentrant = 64U
};

struct SIRLangVMValue
{
	uint64_t nBits;
	SIRLangValueKind eType;
};

// Canonical typed IR: register assignments are single-definition; branches
// end blocks and all target offsets identify valid instruction boundaries.
// No host pointers are serialized. nImmediate is an integer or exact FP bits.
struct SIRLangCIRInstruction
{
	SIRLangOpcode eOpcode;
	SIRLangValueKind eType;
	uint16_t nFlags;
	uint32_t iDestination;
	uint32_t iFirstSource;
	uint32_t iSecondSource;
	uint32_t nAuxiliary;
	uint64_t nImmediate;
	uint32_t iSourceNode;
};

struct SIRLangCIRFunction
{
	uint64_t nFunctionId;
	uint32_t iFirstInstruction;
	uint32_t nInstructionCount;
	uint32_t nRegisterCount;
	uint32_t nParameterCount;
	uint32_t iFirstParameterType;
	SIRLangValueKind eReturnType;
};

struct SIRLangCIRCapability
{
	uint64_t nFunctionId;
	uint64_t nSignatureId;
	uint32_t nBindingRevision;
	uint32_t nOwnerLane;
	uint32_t nEffects;
	uint32_t iFirstParameterType;
	uint32_t nParameterCount;
	SIRLangValueKind eReturnType;
};

struct SIRLangCIRProgram
{
	const SIRLangCIRFunction *pFunctions;
	uint32_t nFunctionCount;
	const SIRLangCIRInstruction *pInstructions;
	uint32_t nInstructionCount;
	const SIRLangValueKind *pParameterTypes;
	uint32_t nParameterTypeCount;
	const uint32_t *pCallArguments;
	uint32_t nCallArgumentCount;
	const SIRLangCIRCapability *pCapabilities;
	uint32_t nCapabilityCount;
	uint64_t nSchemaId;
	uint64_t nLayoutDigest;
	uint64_t nBindingDigest;
	uint32_t nRevision;
};

struct SIRLangVMCall
{
	uint64_t nFunctionId;
	uint64_t nSignatureId;
	uint32_t nBindingRevision;
	uint32_t nOwnerLane;
	uint32_t nEffects;
	const SIRLangVMValue *pArguments;
	uint32_t nArgumentCount;
};

typedef SIRLangVMError ( *sirLangVMNativeCall_t )( const SIRLangVMCall&, SIRLangVMValue *, void * ) noexcept;

struct SIRLangVMInvocation
{
	uint64_t nFunctionId;
	const SIRLangVMValue *pArguments;
	uint32_t nArgumentCount;
	uint64_t nFuel;
	sirLangVMNativeCall_t pInvokeNative;
	void *pUser;
	uint64_t nExpectedLayoutDigest;
	uint64_t nExpectedBindingDigest;
	uint32_t nOwnerLane;
};

struct SIRLangVMRunResult
{
	SIRLangVMError eError;
	SIRLangVMValue result;
	uint64_t nFuelConsumed;
	uint32_t nInstruction;
	uint32_t nSourceNode;
};

// Verifies all instructions (including unreachable ones) before execution.
// Interpreter enforces fuel, bounded call depth and typed register lifetimes.
SIRLangVMError SIRLangVerifyCIR( const SIRLangCIRProgram *pProgram ) noexcept;
SIRLangVMRunResult SIRLangRunGraphVM( const SIRLangCIRProgram *pProgram, const SIRLangVMInvocation& invocation ) noexcept;

#endif // __SIR_LANG_GRAPH_VM_H__
