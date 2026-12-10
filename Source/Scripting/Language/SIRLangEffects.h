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

#ifndef __SIR_LANG_EFFECTS_H__
#define __SIR_LANG_EFFECTS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangLowering.h>

enum class SIRLangEffectError : uint8_t
{
	LangEffectOk = 0,
	LangEffectInvalidInput,
	LangEffectCapacity,
	LangEffectUnknownCapability,
	LangEffectUnsafeSuspend,
	LangEffectNondeterministicCall,
	LangEffectBorrowEscape,
	LangEffectInvalidLane,
	LangEffectMalformedTree
};

struct SIRLangEffectFunction
{
	uint32_t iDeclarationNode;
	uint32_t nDirectEffects;
	uint32_t nTransitiveEffects;
	uint32_t nOwnerLane;
	bool bDeterministic;
};

struct SIRLangEffectOutput
{
	SIRLangEffectFunction *pFunctions;
	uint32_t nCapacity;
	uint32_t nCount;
	uint32_t iErrorNode;
	SIRLangEffectError eError;
	bool bRequireDeterministic;
};

struct SIRLangEffectInputs
{
	const SIRLangSyntaxTree *pTree;
	const SIRLangHIRProgram *pHIR;
	const SIRLangSignatureOutput *pSignatures;
	const SIRLangCIRProgram *pProgram;
};

// Performs a bounded interprocedural effects fixed-point. No mutable global
// registry or speculative native effect classification is introduced.
SIRLangEffectError SIRLangAnalyzeEffects( const SIRLangEffectInputs& inputs, SIRLangEffectOutput *pOutput ) noexcept;

#endif // __SIR_LANG_EFFECTS_H__
