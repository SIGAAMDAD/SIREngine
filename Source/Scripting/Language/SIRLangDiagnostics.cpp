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

#include <Scripting/Language/SIRLangDiagnostics.h>

static bool sirLangDiagnosticForNode( const SIRLangSyntaxTree *pTree, uint32_t iNode, SIRLangEditorDiagnostic *pDiagnostic ) noexcept
{
	if ( pTree == nullptr || iNode >= pTree->nNodeCount ) {
		return false;
	}
	SIRLangSourceSpan span{};
	if ( !SIRLangSyntaxSpan( pTree, iNode, &span ) ) {
		return false;
	}

	pDiagnostic->nOffset = span.nOffset;
	pDiagnostic->nLength = span.nLength;
	pDiagnostic->bHasSourceLocation = true;
	const uint32_t iFirstToken = pTree->pNodes[iNode].nStartToken;
	if ( iFirstToken < pTree->nTokenCount ) {
		const SIRLangToken& token = pTree->pTokens[iFirstToken];
		pDiagnostic->nLine = token.nLine;
		pDiagnostic->nColumn = token.nColumn;
	}
	return true;
}

uint32_t SIRLangCollectCompileDiagnostics( const SIRLangCompileWorkspace *pWorkspace, SIRLangEditorDiagnostic *pDiagnostics, uint32_t nCapacity ) noexcept
{
	if ( pWorkspace == nullptr || pDiagnostics == nullptr || nCapacity == 0 || pWorkspace->report.ePhase == SIRLangCompilePhase::LangCompileComplete ) {
		return 0;
	}

	const SIRLangCompilePhase ePhase = pWorkspace->report.ePhase;
	const SIRLangSyntaxTree& tree = pWorkspace->syntax;
	uint32_t nWritten = 0;
	switch ( ePhase ) {
	case SIRLangCompilePhase::LangCompileParse:
		if ( tree.pDiagnostics != nullptr ) {
			for ( uint32_t i = 0; i < tree.nDiagnosticCount && nWritten < nCapacity; ++i ) {
				const SIRLangParseDiagnostic& source = tree.pDiagnostics[i];
				SIRLangEditorDiagnostic& output = pDiagnostics[nWritten++];
				output = { ePhase, static_cast<uint32_t>( source.eError ), source.nOffset, source.nLength, source.nLine, source.nColumn, true };
			}
		}
		break;
	case SIRLangCompilePhase::LangCompileSemantic:
		if ( pWorkspace->semantic.pDiagnostics != nullptr ) {
			for ( uint32_t i = 0; i < pWorkspace->semantic.nDiagnosticCount && nWritten < nCapacity; ++i ) {
				const SIRLangSemanticDiagnostic& source = pWorkspace->semantic.pDiagnostics[i];
				SIRLangEditorDiagnostic& output = pDiagnostics[nWritten++];
				output = { ePhase, static_cast<uint32_t>( source.eError ), source.nOffset, 0, source.nLine, source.nColumn, true };
				static_cast<void>( sirLangDiagnosticForNode( &tree, source.iNode, &output ) );
			}
		}
		break;
	case SIRLangCompilePhase::LangCompileSignatures:
		if ( pWorkspace->signatures.pDiagnostics != nullptr ) {
			for ( uint32_t i = 0; i < pWorkspace->signatures.nDiagnosticCount && nWritten < nCapacity; ++i ) {
				const SIRLangSignatureDiagnostic& source = pWorkspace->signatures.pDiagnostics[i];
				SIRLangEditorDiagnostic& output = pDiagnostics[nWritten++];
				output = { ePhase, static_cast<uint32_t>( source.eError ), source.nOffset, 0, source.nLine, source.nColumn, true };
				static_cast<void>( sirLangDiagnosticForNode( &tree, source.iNode, &output ) );
			}
		}
		break;
	case SIRLangCompilePhase::LangCompileInput:
	case SIRLangCompilePhase::LangCompileHir:
	case SIRLangCompilePhase::LangCompileCir:
	case SIRLangCompilePhase::LangCompileEffects:
	case SIRLangCompilePhase::LangCompileComplete:
		break;
	}

	if ( nWritten == 0 ) {
		SIRLangEditorDiagnostic& output = pDiagnostics[0];
		output = {};
		output.ePhase = ePhase;
		output.nCode = pWorkspace->report.nStageResult;
		static_cast<void>( sirLangDiagnosticForNode( &tree, pWorkspace->report.iErrorNode, &output ) );
		return 1;
	}
	return nWritten;
}

bool SIRLangGetCompileDiagnostic( const SIRLangCompileWorkspace *pWorkspace, SIRLangEditorDiagnostic *pDiagnostic ) noexcept
{
	return SIRLangCollectCompileDiagnostics( pWorkspace, pDiagnostic, 1 ) == 1;
}
