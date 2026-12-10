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

#ifndef __SIR_LANG_TOKEN_H__
#define __SIR_LANG_TOKEN_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>

// Source is borrowed for the entire lexing session. Offsets are byte offsets,
// not UTF-8 code-point indexes. Input need not be NUL-terminated.
struct SIRLangSourceView
{
	const uint8_t *pBytes;
	uint32_t nBytes;
};
enum class SIRLangTokenKind : uint8_t
{
	LangTokenEnd = 0,
	LangTokenError = 1,
	LangTokenNewline = 2,
	LangTokenIndent = 3,
	LangTokenDedent = 4,
	LangTokenIdentifier = 5,
	LangTokenKeyword = 6,
	LangTokenNumber = 7,
	LangTokenString = 8,
	LangTokenPunctuation = 9
};

enum class SIRLangLexError : uint8_t
{
	LangLexOk = 0,
	LangLexInvalidSource = 1,
	LangLexInvalidUtf8 = 2,
	LangLexInvalidCharacter = 3,
	LangLexUnterminatedString = 4,
	LangLexTabIndent = 5,
	LangLexInconsistentIndent = 6,
	LangLexIndentOverflow = 7
};

struct SIRLangToken
{
	SIRLangTokenKind eKind;
	SIRLangLexError eError;
	uint32_t nOffset;
	uint32_t nLength;
	uint32_t nLine;
	uint32_t nColumn;
};

// The stack is compile-time bounded. This is lexer scratch, not runtime state.
struct SIRLangLexer
{
	SIRLangSourceView source;
	uint32_t nOffset;
	uint32_t nLine;
	uint32_t nColumn;
	uint32_t szIndent[64];
	uint32_t nIndentDepth;
	uint32_t nPendingDedents;
	bool bLineStart;
	bool bFinished;
	bool bInvalidSource;
};

#endif // __SIR_LANG_TOKEN_H__
