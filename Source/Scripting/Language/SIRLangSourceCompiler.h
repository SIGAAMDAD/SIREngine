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

#ifndef __SIR_LANG_SOURCE_COMPILER_H__
#define __SIR_LANG_SOURCE_COMPILER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangEffects.h>

enum class SIRLangCompilePhase : uint8_t
{
	LangCompileInput = 0,
	LangCompileParse,
	LangCompileSemantic,
	LangCompileSignatures,
	LangCompileHir,
	LangCompileCir,
	LangCompileEffects,
	LangCompileComplete
};

struct SIRLangCompileReport
{
	SIRLangCompilePhase ePhase;
	uint32_t nStageResult;
	uint32_t iErrorNode;
};

// All scratch and compiled output remain owned by the caller. An unsuccessful
// compilation is never eligible for serialization, execution, or publication.
// The input source must outlive the populated syntax tree and HIR.
struct SIRLangCompileWorkspace
{
	SIRLangSyntaxTree syntax;
	SIRLangSemanticOutput semantic;
	SIRLangSignatureOutput signatures;
	SIRLangHIRProgram hir;
	SIRLangCIRStorage cir;
	SIRLangEffectOutput effects;
	SIRLangCompileReport report;
};

// Compiles one source module through the real parser and every verification
// pass. The caller supplies output arrays and nonzero module/layout/binding IDs.
// An optional native signature/effect manifest must come from one immutable
// host binding snapshot and may not change during this operation.
bool SIRLangCompileSource( const SIRLangSourceView& source, SIRLangCompileWorkspace *pWorkspace ) noexcept;

#endif // __SIR_LANG_SOURCE_COMPILER_H__
