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

#ifndef __SIR_LANG_LOWERING_H__
#define __SIR_LANG_LOWERING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangGraphVM.h>

enum class SIRLangLowerError : uint8_t
{
	LangLowerOk = 0,
	LangLowerInvalidInput,
	LangLowerUnresolved,
	LangLowerUnsupported,
	LangLowerCapacity,
	LangLowerType,
	LangLowerInvalidLiteral,
	LangLowerMissingReturn,
	LangLowerUnverifiable,
	LangLowerDepth
};

struct SIRLangHIRNode
{
	uint32_t iSourceNode;
	uint32_t iDeclarationNode;
	uint64_t nResolvedFunctionId;
	uint64_t nSignatureId;
	uint32_t nEffects;
	SIRLangValueKind eType;
	SIRLangSyntaxKind eSyntax;
};

struct SIRLangHIRProgram
{
	SIRLangHIRNode *pNodes;
	uint32_t nCapacity;
	uint32_t nCount;
	uint32_t nAggregatedEffects;
	bool bUsesUnsupportedEffects;
};

struct SIRLangCIRStorage
{
	SIRLangCIRFunction *pFunctions;
	uint32_t nFunctionCapacity;
	SIRLangCIRInstruction *pInstructions;
	uint32_t nInstructionCapacity;
	SIRLangValueKind *pParameterTypes;
	uint32_t nParameterTypeCapacity;
	uint32_t *pCallArguments;
	uint32_t nCallArgumentCapacity;
	const SIRLangCIRCapability *pCapabilities;
	uint32_t nCapabilityCount;
	uint64_t nModuleId;
	uint64_t nSchemaId;
	uint64_t nLayoutDigest;
	uint64_t nBindingDigest;
	SIRLangCIRProgram program;
	SIRLangLowerError eError;
	uint32_t iErrorNode;
};

// HIR records are node-index aligned with the lossless syntax tree and retain
// resolved bindings. Unknown executable types fail closed, not 'dynamic any'.
SIRLangLowerError SIRLangBuildHIR(
	const SIRLangSyntaxTree *pTree,
	const SIRLangSemanticOutput *pSemantic,
	const SIRLangSignatureOutput *pSignatures,
	SIRLangHIRProgram *pOutput
) noexcept;

// Compiles statically typed scalar functions; unsupported effects and types
// produce an explicit error. The caller owns all CIR storage and identifiers.
SIRLangLowerError SIRLangBuildCIR(
	const SIRLangSyntaxTree *pTree,
	const SIRLangSignatureOutput *pSignatures,
	const SIRLangHIRProgram *pHIR,
	SIRLangCIRStorage *pOutput
) noexcept;

#endif // __SIR_LANG_LOWERING_H__
