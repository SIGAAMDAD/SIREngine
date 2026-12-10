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

#ifndef __SIR_LANG_DIAGNOSTICS_H__
#define __SIR_LANG_DIAGNOSTICS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Scripting/Language/SIRLangSourceCompiler.h>

// Native editor/tooling projection of a compiler failure. All positions are
// source-byte offsets. No UI toolkit types or editor-owned memory is stored.
struct SIRLangEditorDiagnostic
{
	SIRLangCompilePhase ePhase;
	uint32_t nCode;
	uint32_t nOffset;
	uint32_t nLength;
	uint32_t nLine;
	uint32_t nColumn;
	bool bHasSourceLocation;
};

// Writes up to nCapacity errors from the failed compilation in source order.
// The return value counts written entries. If the failing stage has no
// diagnostic array, one stage-level fallback is emitted. No heap allocation.
uint32_t SIRLangCollectCompileDiagnostics( const SIRLangCompileWorkspace *pWorkspace, SIRLangEditorDiagnostic *pDiagnostics, uint32_t nCapacity ) noexcept;

// Returns false only when the source has no failure to report or the caller
// supplied an invalid destination. Never invokes a compiler pass.
bool SIRLangGetCompileDiagnostic( const SIRLangCompileWorkspace *pWorkspace, SIRLangEditorDiagnostic *pDiagnostic ) noexcept;

#endif // __SIR_LANG_DIAGNOSTICS_H__
