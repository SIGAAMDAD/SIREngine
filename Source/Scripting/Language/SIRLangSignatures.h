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

#ifndef __SIR_LANG_SIGNATURES_H__
#define __SIR_LANG_SIGNATURES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangSemantic.h>

// Fingerprints are deterministic *within one parsed module*; the compiler
// compares canonical token spellings before accepting equal composite types.
// They are not persistent SchemaIDs, native ABI keys or cryptographic hashes.
struct SIRLangTypeIdentity
{
	uint64_t nFingerprint;
	uint32_t iTypeNode;
	SIRLangValueKind eValue;
};
enum class SIRLangSignatureError : uint8_t
{
	LangSignatureOk = 0,
	LangSignatureInvalidInput,
	LangSignatureCapacity,
	LangSignatureInvalidSignature,
	LangSignatureUntypedCallee,
	LangSignatureArgumentCount,
	LangSignatureUnknownArgument,
	LangSignatureDuplicateArgument,
	LangSignaturePositionalAfterNamed,
	LangSignatureArgumentType,
	LangSignatureReturnType,
	LangSignatureDepthLimit
};

struct SIRLangSignatureParameter
{
	uint32_t iDeclarationNode;
	uint32_t iNameToken;
	SIRLangTypeIdentity type;
};

struct SIRLangFunctionSignature
{
	uint32_t iDeclarationNode;
	uint32_t iNameToken;
	uint32_t iFirstParameter;
	uint32_t nParameterCount;
	uint64_t nFingerprint;
	SIRLangTypeIdentity result;
};

struct SIRLangResolvedCall
{
	uint32_t iCallNode;
	uint32_t iDeclarationNode;
	uint64_t nFunctionId;
	uint64_t nSignatureFingerprint;
	SIRLangTypeIdentity result;
};

struct SIRLangSignatureDiagnostic
{
	SIRLangSignatureError eError;
	uint32_t iNode;
	uint32_t nOffset;
	uint32_t nLine;
	uint32_t nColumn;
};

// External signatures are supplied by an immutable host binding snapshot.
// This first scalar boundary does not accept unchecked composite host types.
struct SIRLangExternalSignature
{
	const char *pszName;
	const SIRLangValueKind *pParameterTypes;
	const char *const *ppszParameterNames;
	uint32_t nParameterCount;
	SIRLangValueKind eReturnType;
	uint64_t nFunctionId;
	uint64_t nSignatureId;
};

struct SIRLangSignatureOutput
{
	SIRLangFunctionSignature *pFunctions;
	uint32_t nFunctionCapacity;
	uint32_t nFunctionCount;
	SIRLangSignatureParameter *pParameters;
	uint32_t nParameterCapacity;
	uint32_t nParameterCount;
	SIRLangResolvedCall *pCalls;
	uint32_t nCallCapacity;
	uint32_t nCallCount;
	SIRLangTypeIdentity *pNodeTypes;
	uint32_t nNodeTypeCapacity;
	SIRLangSignatureDiagnostic *pDiagnostics;
	uint32_t nDiagnosticCapacity;
	uint32_t nDiagnosticCount;
	const SIRLangExternalSignature *pExternals;
	uint32_t nExternalCount;
	bool bTruncated;
};

// Run only after a successful SIRLangAnalyze. Collect all signatures before
// resolving calls, so calls can target declarations appearing later in source.
// Invalid/unsupported host call signatures produce explicit diagnostics.
SIRLangSignatureError SIRLangResolveSignatures(
	const SIRLangSyntaxTree *pTree,
	const SIRLangSemanticOutput *pSemantic,
	SIRLangSignatureOutput *pOutput
) noexcept;

#endif // __SIR_LANG_SIGNATURES_H__
