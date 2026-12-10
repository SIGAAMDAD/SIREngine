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

#ifndef __SIR_LANG_PARSER_H__
#define __SIR_LANG_PARSER_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangToken.h>

// This is a source-backed, lossless syntax view: tokens retain exact byte spans,
// while the original borrowed source retains whitespace, comments and spelling.
// Nodes reference half-open token ranges, and children link by stable indexes.
// The caller owns every buffer and keeps the source bytes alive until finished.
enum class SIRLangSyntaxKind : uint8_t
{
	LangSyntaxModule = 0,
	LangSyntaxImport,
	LangSyntaxSchema,
	LangSyntaxBehavior,
	LangSyntaxClass,
	LangSyntaxInterface,
	LangSyntaxRecord,
	LangSyntaxEnum,
	LangSyntaxFunction,
	LangSyntaxEvent,
	LangSyntaxState,
	LangSyntaxConditionBank,
	LangSyntaxField,
	LangSyntaxBlock,
	LangSyntaxParameter,
	LangSyntaxNamedArgument,
	LangSyntaxType,
	LangSyntaxLet,
	LangSyntaxWhen,
	LangSyntaxOtherwise,
	LangSyntaxFor,
	LangSyntaxMutate,
	LangSyntaxReturn,
	LangSyntaxEmit,
	LangSyntaxAfter,
	LangSyntaxSpawn,
	LangSyntaxDestroy,
	LangSyntaxTransition,
	LangSyntaxBreak,
	LangSyntaxContinue,
	LangSyntaxAssignment,
	LangSyntaxExpressionStatement,
	LangSyntaxLiteral,
	LangSyntaxName,
	LangSyntaxUnary,
	LangSyntaxBinary,
	LangSyntaxMember,
	LangSyntaxCall,
	LangSyntaxIndex,
	LangSyntaxGroup,
	LangSyntaxError,
	LangSyntaxSwitch,
	LangSyntaxCase,
	LangSyntaxDefault
};

enum class SIRLangParseError : uint8_t
{
	LangParseOk = 0,
	LangParseInvalidInput,
	LangParseCapacity,
	LangParseLexicalError,
	LangParseExpectedName,
	LangParseExpectedType,
	LangParseExpectedExpression,
	LangParseExpectedToken,
	LangParseExpectedColon,
	LangParseExpectedNewline,
	LangParseExpectedIndent,
	LangParseUnexpectedToken,
	LangParseNestingLimit
};

struct SIRLangSyntaxNode
{
	SIRLangSyntaxKind eKind;
	uint32_t nStartToken;
	uint32_t nEndToken;
	uint32_t nFirstChild;
	uint32_t nLastChild;
	uint32_t nNextSibling;
};

struct SIRLangParseDiagnostic
{
	SIRLangParseError eError;
	SIRLangLexError eLexError;
	uint32_t nOffset;
	uint32_t nLength;
	uint32_t nLine;
	uint32_t nColumn;
};

struct SIRLangSyntaxTree
{
	SIRLangSourceView source;
	SIRLangToken *pTokens;
	uint32_t nTokenCapacity;
	uint32_t nTokenCount;
	SIRLangSyntaxNode *pNodes;
	uint32_t nNodeCapacity;
	uint32_t nNodeCount;
	SIRLangParseDiagnostic *pDiagnostics;
	uint32_t nDiagnosticCapacity;
	uint32_t nDiagnosticCount;
	uint32_t nRoot;
	bool bTruncated;
};

struct SIRLangSourceSpan
{
	uint32_t nOffset;
	uint32_t nLength;
};

// Returns the exact source-byte extent of a syntax node. The module covers
// the full original buffer, including whitespace and comments before/after
// all tokens. Invalid node indexes return false and leave output unchanged.
bool SIRLangSyntaxSpan( const SIRLangSyntaxTree *pTree, uint32_t iNode, SIRLangSourceSpan *pSpan ) noexcept;

// Syntax only. No engine bindings, persistent state or runtime code are created.
// Returns OK for a syntactically clean module, otherwise the first error;
// error recovery retains later independent declarations when capacity permits.
SIRLangParseError SIRLangParse( const SIRLangSourceView& source, SIRLangSyntaxTree *pTree ) noexcept;

#endif // __SIR_LANG_PARSER_H__
