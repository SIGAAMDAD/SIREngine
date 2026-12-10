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

#ifndef __SIR_LANG_SEMANTIC_H__
#define __SIR_LANG_SEMANTIC_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangParser.h>

constexpr uint32_t SIR_LANG_INVALID_INDEX = UINT32_MAX;
constexpr uint32_t SIR_LANG_MAX_SEMANTIC_DEPTH = 128;

enum class SIRLangSemanticError : uint8_t
{
	LangSemanticOk = 0,
	LangSemanticInvalidInput,
	LangSemanticCapacity,
	LangSemanticInvalidTree,
	LangSemanticDuplicateSymbol,
	LangSemanticUnknownSymbol,
	LangSemanticUnknownType,
	LangSemanticInvalidGlobal,
	LangSemanticTypeMismatch,
	LangSemanticInvalidLiteral,
	LangSemanticInvalidAssignment,
	LangSemanticInvalidReturn,
	LangSemanticUnknownField,
	LangSemanticDepthLimit
};

enum class SIRLangSymbolKind : uint8_t
{
	LangSymbolType = 0,
	LangSymbolBehavior,
	LangSymbolFunction,
	LangSymbolEvent,
	LangSymbolField,
	LangSymbolParameter,
	LangSymbolLocal
};

enum class SIRLangValueKind : uint8_t
{
	LangValueUnknown = 0,
	LangValueVoid,
	LangValueBool,
	LangValueI8,
	LangValueU8,
	LangValueI16,
	LangValueU16,
	LangValueI32,
	LangValueU32,
	LangValueI64,
	LangValueU64,
	LangValueF16,
	LangValueF32,
	LangValueF64,
	LangValueAtom,
	LangValueOther,
	LangValueFunction
};

struct SIRLangSemanticSymbol
{
	uint32_t iNameToken;
	uint32_t iDeclarationNode;
	uint32_t iScopeNode;
	uint32_t iTypeNode;
	SIRLangSymbolKind eKind;
	SIRLangValueKind eValue;
};

struct SIRLangSemanticDiagnostic
{
	SIRLangSemanticError eError;
	uint32_t iNode;
	uint32_t nOffset;
	uint32_t nLine;
	uint32_t nColumn;
};

// Host-provided declarations (native binding registry, imported types, or
// external package symbols). The analyzer never owns the pointed-to bytes.
struct SIRLangExternalSymbol
{
	const char *pszName;
	SIRLangSymbolKind eKind;
	SIRLangValueKind eValue;
};

struct SIRLangResolvedReference
{
	uint32_t iUseNode;
	uint32_t iDeclarationNode; // UINT32_MAX for a registered external/intrinsic.
	SIRLangValueKind eValue;
};

struct SIRLangSemanticOutput
{
	SIRLangSemanticSymbol *pSymbols;
	uint32_t nSymbolCapacity;
	uint32_t nSymbolCount;
	SIRLangResolvedReference *pReferences;
	uint32_t nReferenceCapacity;
	uint32_t nReferenceCount;
	SIRLangSemanticDiagnostic *pDiagnostics;
	uint32_t nDiagnosticCapacity;
	uint32_t nDiagnosticCount;
	const SIRLangExternalSymbol *pExternals;
	uint32_t nExternalCount;
	uint32_t nResolvedReferences;
	bool bTruncated;
};

// Consumes a successful parser tree with source bytes still alive. All outputs
// are caller-owned. A forward-declared type/function can be resolved within
// its lexical scope; local variables become visible only after declaration.
// This stage validates types and local expressions, not native effect safety.
SIRLangSemanticError SIRLangAnalyze( const SIRLangSyntaxTree *pTree, SIRLangSemanticOutput *pOutput ) noexcept;

#endif // __SIR_LANG_SEMANTIC_H__
