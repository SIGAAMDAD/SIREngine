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

#include <Scripting/Language/SIRLangSourceCompiler.h>

bool SIRLangCompileSource( const SIRLangSourceView& source, SIRLangCompileWorkspace *pWorkspace ) noexcept
{
	if ( pWorkspace == nullptr ) {
		return false;
	}

	pWorkspace->report = { SIRLangCompilePhase::LangCompileInput, 0, SIR_LANG_INVALID_INDEX };
	pWorkspace->cir.program = {};
	pWorkspace->hir.nCount = 0;
	pWorkspace->effects.nCount = 0;
	if ( source.nBytes != 0 && source.pBytes == nullptr ) {
		return false;
	}
	if ( pWorkspace->cir.nModuleId == 0 || pWorkspace->cir.nLayoutDigest == 0 || pWorkspace->cir.nBindingDigest == 0 ) {
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileParse;
	const SIRLangParseError eParse = SIRLangParse( source, &pWorkspace->syntax );
	if ( eParse != SIRLangParseError::LangParseOk ) {
		pWorkspace->report.nStageResult = static_cast<uint32_t>( eParse );
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileSemantic;
	const SIRLangSemanticError eSemantic = SIRLangAnalyze( &pWorkspace->syntax, &pWorkspace->semantic );
	if ( eSemantic != SIRLangSemanticError::LangSemanticOk ) {
		pWorkspace->report.nStageResult = static_cast<uint32_t>( eSemantic );
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileSignatures;
	const SIRLangSignatureError eSignatures = SIRLangResolveSignatures( &pWorkspace->syntax, &pWorkspace->semantic, &pWorkspace->signatures );
	if ( eSignatures != SIRLangSignatureError::LangSignatureOk ) {
		pWorkspace->report.nStageResult = static_cast<uint32_t>( eSignatures );
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileHir;
	const SIRLangLowerError eHIR = SIRLangBuildHIR( &pWorkspace->syntax, &pWorkspace->semantic, &pWorkspace->signatures, &pWorkspace->hir );
	if ( eHIR != SIRLangLowerError::LangLowerOk ) {
		pWorkspace->report.nStageResult = static_cast<uint32_t>( eHIR );
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileCir;
	const SIRLangLowerError eCIR = SIRLangBuildCIR( &pWorkspace->syntax, &pWorkspace->signatures, &pWorkspace->hir, &pWorkspace->cir );
	if ( eCIR != SIRLangLowerError::LangLowerOk ) {
		pWorkspace->report.nStageResult = static_cast<uint32_t>( eCIR );
		pWorkspace->report.iErrorNode = pWorkspace->cir.iErrorNode;
		pWorkspace->cir.program = {};
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileEffects;
	const SIRLangEffectInputs inputs = { &pWorkspace->syntax, &pWorkspace->hir, &pWorkspace->signatures, &pWorkspace->cir.program };
	const SIRLangEffectError eEffects = SIRLangAnalyzeEffects( inputs, &pWorkspace->effects );
	if ( eEffects != SIRLangEffectError::LangEffectOk ) {
		pWorkspace->cir.program = {};
		pWorkspace->report.nStageResult = static_cast<uint32_t>( eEffects );
		pWorkspace->report.iErrorNode = pWorkspace->effects.iErrorNode;
		return false;
	}

	pWorkspace->report.ePhase = SIRLangCompilePhase::LangCompileComplete;
	return true;
}
