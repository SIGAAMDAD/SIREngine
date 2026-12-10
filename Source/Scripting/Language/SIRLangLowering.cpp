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

#include <Scripting/Language/SIRLangLowering.h>
#include <limits.h>
#include <string.h>
#include <charconv>
#include <cmath>

static bool sirLangIsExecutableValue( SIRLangValueKind eType ) noexcept
{
	return eType == SIRLangValueKind::LangValueBool || ( eType >= SIRLangValueKind::LangValueI8 && eType <= SIRLangValueKind::LangValueU64 ) ||
		   eType == SIRLangValueKind::LangValueF32 || eType == SIRLangValueKind::LangValueF64;
}

static bool sirLangHIRReference( const SIRLangSemanticOutput *pSemantic, uint32_t iNode, uint32_t *pDeclaration ) noexcept
{
	for ( uint32_t i = 0; i < pSemantic->nReferenceCount; ++i ) {
		if ( pSemantic->pReferences[i].iUseNode == iNode ) {
			*pDeclaration = pSemantic->pReferences[i].iDeclarationNode;
			return true;
		}
	}
	return false;
}

static const SIRLangResolvedCall *sirLangHIRCall( const SIRLangSignatureOutput *pSignatures, uint32_t iNode ) noexcept
{
	for ( uint32_t i = 0; i < pSignatures->nCallCount; ++i ) {
		if ( pSignatures->pCalls[i].iCallNode == iNode ) {
			return &pSignatures->pCalls[i];
		}
	}
	return nullptr;
}

SIRLangLowerError SIRLangBuildHIR(
	const SIRLangSyntaxTree *pTree,
	const SIRLangSemanticOutput *pSemantic,
	const SIRLangSignatureOutput *pSignatures,
	SIRLangHIRProgram *pOutput
) noexcept
{
	if ( pTree == nullptr || pSemantic == nullptr || pSignatures == nullptr || pOutput == nullptr || pOutput->pNodes == nullptr || pTree->pNodes == nullptr ||
		 pTree->pTokens == nullptr || pTree->bTruncated || pSemantic->bTruncated || pSignatures->bTruncated || pSemantic->nDiagnosticCount != 0 ||
		 pSignatures->nDiagnosticCount != 0 || pTree->nDiagnosticCount != 0 || pTree->nNodeCount == 0 || pSignatures->pNodeTypes == nullptr ||
		 pSignatures->nNodeTypeCapacity < pTree->nNodeCount ) {
		return SIRLangLowerError::LangLowerInvalidInput;
	}
	pOutput->nCount = 0;
	pOutput->nAggregatedEffects = 0;
	pOutput->bUsesUnsupportedEffects = false;
	if ( pOutput->nCapacity < pTree->nNodeCount ) {
		return SIRLangLowerError::LangLowerCapacity;
	}
	for ( uint32_t iNode = 0; iNode < pTree->nNodeCount; ++iNode ) {
		const SIRLangSyntaxNode& syntax = pTree->pNodes[iNode];
		if ( syntax.nStartToken > syntax.nEndToken || syntax.nEndToken > pTree->nTokenCount ) {
			return SIRLangLowerError::LangLowerInvalidInput;
		}
		SIRLangHIRNode& hir = pOutput->pNodes[iNode];
		hir = {};
		hir.iSourceNode = iNode;
		hir.iDeclarationNode = SIR_LANG_INVALID_INDEX;
		hir.eSyntax = syntax.eKind;
		hir.eType = pSignatures->pNodeTypes[iNode].eValue;
		if ( syntax.eKind == SIRLangSyntaxKind::LangSyntaxName || syntax.eKind == SIRLangSyntaxKind::LangSyntaxMember ) {
			sirLangHIRReference( pSemantic, iNode, &hir.iDeclarationNode );
		}
		if ( syntax.eKind == SIRLangSyntaxKind::LangSyntaxCall ) {
			const SIRLangResolvedCall *pCall = sirLangHIRCall( pSignatures, iNode );
			if ( pCall == nullptr ) {
				return SIRLangLowerError::LangLowerUnresolved;
			}
			hir.iDeclarationNode = pCall->iDeclarationNode;
			hir.nResolvedFunctionId = pCall->nFunctionId;
			hir.nSignatureId = pCall->nSignatureFingerprint;
		}
		const uint32_t iLhs = syntax.nFirstChild;
		const bool bWorldAssignment = syntax.eKind == SIRLangSyntaxKind::LangSyntaxAssignment && iLhs < pTree->nNodeCount &&
									  pTree->pNodes[iLhs].eKind == SIRLangSyntaxKind::LangSyntaxMember;
		if ( syntax.eKind == SIRLangSyntaxKind::LangSyntaxMutate || bWorldAssignment || syntax.eKind == SIRLangSyntaxKind::LangSyntaxSpawn ||
			 syntax.eKind == SIRLangSyntaxKind::LangSyntaxDestroy || syntax.eKind == SIRLangSyntaxKind::LangSyntaxEmit ||
			 syntax.eKind == SIRLangSyntaxKind::LangSyntaxAfter ) {
			hir.nEffects |= syntax.eKind == SIRLangSyntaxKind::LangSyntaxEmit || syntax.eKind == SIRLangSyntaxKind::LangSyntaxAfter
								? static_cast<uint32_t>( SIRLangCapabilityEffect::LangEffectEmit )
								: static_cast<uint32_t>( SIRLangCapabilityEffect::LangEffectStateWrite );
		}
		pOutput->nAggregatedEffects |= hir.nEffects;
		if ( syntax.eKind == SIRLangSyntaxKind::LangSyntaxError ) {
			return SIRLangLowerError::LangLowerInvalidInput;
		}
		++pOutput->nCount;
	}
	return SIRLangLowerError::LangLowerOk;
}

struct SIRLangLowerState
{
	const SIRLangSyntaxTree *pTree;
	const SIRLangSignatureOutput *pSignatures;
	const SIRLangHIRProgram *pHIR;
	SIRLangCIRStorage *pOutput;
	uint32_t szCurrentValues[4096];
	uint32_t nRegisters;
	uint32_t iFunction;
	uint32_t nDepth;
	bool bInConditional;
	bool bTerminated;
	bool bInSwitch;
	bool bSwitchBreak;
	uint32_t nSwitchBreakCount;
	uint32_t szSwitchBreaks[128];
};

static uint32_t sirLangFirstChild( const SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	return iNode < pState->pTree->nNodeCount ? pState->pTree->pNodes[iNode].nFirstChild : SIR_LANG_INVALID_INDEX;
}

static uint32_t sirLangNextChild( const SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	return iNode < pState->pTree->nNodeCount ? pState->pTree->pNodes[iNode].nNextSibling : SIR_LANG_INVALID_INDEX;
}

static bool sirLangNodeText( const SIRLangLowerState *pState, uint32_t iToken, const char *pszText ) noexcept
{
	if ( iToken >= pState->pTree->nTokenCount || pszText == nullptr ) {
		return false;
	}
	const SIRLangToken& token = pState->pTree->pTokens[iToken];
	const size_t nBytes = strlen( pszText );
	return token.nLength == nBytes && token.nOffset <= pState->pTree->source.nBytes && token.nLength <= pState->pTree->source.nBytes - token.nOffset &&
		   memcmp( pState->pTree->source.pBytes + token.nOffset, pszText, nBytes ) == 0;
}

static SIRLangLowerError sirLangError( SIRLangLowerState *pState, SIRLangLowerError eError, uint32_t iNode ) noexcept
{
	if ( pState->pOutput->eError == SIRLangLowerError::LangLowerOk ) {
		pState->pOutput->eError = eError;
		pState->pOutput->iErrorNode = iNode;
	}
	return eError;
}

static uint32_t sirLangEmit( SIRLangLowerState *pState, const SIRLangCIRInstruction& instruction ) noexcept
{
	const uint32_t iInstruction = pState->pOutput->program.nInstructionCount;
	if ( iInstruction >= pState->pOutput->nInstructionCapacity ) {
		sirLangError( pState, SIRLangLowerError::LangLowerCapacity, instruction.iSourceNode );
		return SIR_LANG_INVALID_INDEX;
	}
	pState->pOutput->pInstructions[iInstruction] = instruction;
	++pState->pOutput->program.nInstructionCount;
	return iInstruction;
}

static uint32_t sirLangNewRegister( SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	if ( pState->nRegisters >= SIR_LANG_VM_MAX_REGISTERS ) {
		sirLangError( pState, SIRLangLowerError::LangLowerCapacity, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	return pState->nRegisters++;
}

static bool sirLangParseUnsigned( const uint8_t *pData, uint32_t nBytes, uint64_t *pValue ) noexcept
{
	if ( pData == nullptr || pValue == nullptr || nBytes == 0 ) {
		return false;
	}
	uint32_t nBase = 10;
	uint32_t i = 0;
	if ( nBytes >= 2 && pData[0] == '0' && ( pData[1] == 'x' || pData[1] == 'b' ) ) {
		nBase = pData[1] == 'x' ? 16 : 2;
		i = 2;
	}
	bool bDigits = false;
	uint64_t nValue = 0;
	for ( ; i < nBytes; ++i ) {
		const uint8_t nByte = pData[i];
		uint32_t nDigit = UINT32_MAX;
		if ( nByte >= '0' && nByte <= '9' ) {
			nDigit = nByte - '0';
		}
		if ( nByte >= 'a' && nByte <= 'f' ) {
			nDigit = nByte - 'a' + 10;
		}
		if ( nByte >= 'A' && nByte <= 'F' ) {
			nDigit = nByte - 'A' + 10;
		}
		if ( nByte == '_' ) {
			continue;
		}
		if ( nDigit >= nBase ) {
			if ( !bDigits ) {
				return false;
			}
			break;
		}
		if ( nValue > ( UINT64_MAX - nDigit ) / nBase ) {
			return false;
		}
		nValue = nValue * nBase + nDigit;
		bDigits = true;
	}
	if ( !bDigits ) {
		return false;
	}
	*pValue = nValue;
	return true;
}

// Cook decimal float constants into the same IEEE payload used by GraphVM.
// Requiring a fully consumed bounded token rejects trailing garbage and
// platform NaN/infinity syntax before it can enter an executable revision.
static bool sirLangParseFloatBits( const uint8_t *pData, uint32_t nBytes, SIRLangValueKind eType, uint64_t *pBits ) noexcept
{
	if ( pData == nullptr || pBits == nullptr || nBytes == 0 || nBytes > 96 ||
		 ( eType != SIRLangValueKind::LangValueF32 && eType != SIRLangValueKind::LangValueF64 ) ) {
		return false;
	}
	uint32_t nDigits = nBytes;
	if ( nBytes >= 3 && pData[nBytes - 3] == 'f' &&
		 ( ( eType == SIRLangValueKind::LangValueF32 && pData[nBytes - 2] == '3' && pData[nBytes - 1] == '2' ) ||
			 ( eType == SIRLangValueKind::LangValueF64 && pData[nBytes - 2] == '6' && pData[nBytes - 1] == '4' ) ) ) {
		nDigits -= 3;
	}
	if ( nDigits == 0 ) {
		return false;
	}
	const char *pszBegin = reinterpret_cast<const char *>( pData );
	const char *pszEnd = pszBegin + nDigits;
	if ( eType == SIRLangValueKind::LangValueF32 ) {
		float fValue = 0;
		const std::from_chars_result parsed = std::from_chars( pszBegin, pszEnd, fValue, std::chars_format::general );
		if ( parsed.ec != std::errc{} || parsed.ptr != pszEnd || !std::isfinite( fValue ) ) {
			return false;
		}
		uint32_t nRaw = 0;
		memcpy( &nRaw, &fValue, sizeof( nRaw ) );
		*pBits = nRaw;
	} else {
		double fValue = 0;
		const std::from_chars_result parsed = std::from_chars( pszBegin, pszEnd, fValue, std::chars_format::general );
		if ( parsed.ec != std::errc{} || parsed.ptr != pszEnd || !std::isfinite( fValue ) ) {
			return false;
		}
		memcpy( pBits, &fValue, sizeof( *pBits ) );
	}
	return true;
}

static bool sirLangEqualNodeToken( const SIRLangLowerState *pState, uint32_t iNode, const char *pszText ) noexcept
{
	return iNode < pState->pTree->nNodeCount && sirLangNodeText( pState, pState->pTree->pNodes[iNode].nStartToken, pszText );
}

static bool sirLangEnter( SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	if ( pState->nDepth >= 128 ) {
		sirLangError( pState, SIRLangLowerError::LangLowerDepth, iNode );
		return false;
	}
	++pState->nDepth;
	return true;
}

static uint32_t sirLangLowerExpression( SIRLangLowerState *pState, uint32_t iNode ) noexcept;
static void sirLangLowerStatement( SIRLangLowerState *pState, uint32_t iNode ) noexcept;

static SIRLangValueKind sirLangRegisterType( const SIRLangLowerState *pState, uint32_t iRegister ) noexcept
{
	const SIRLangCIRFunction& function = pState->pOutput->pFunctions[pState->iFunction];
	for ( uint32_t i = function.iFirstInstruction; i < pState->pOutput->program.nInstructionCount; ++i ) {
		const SIRLangCIRInstruction& ins = pState->pOutput->pInstructions[i];
		if ( ins.iDestination == iRegister && ins.eOpcode != SIRLangOpcode::LangOpReturn && ins.eOpcode != SIRLangOpcode::LangOpJump &&
			 ins.eOpcode != SIRLangOpcode::LangOpJumpFalse ) {
			return ins.eType;
		}
	}
	return SIRLangValueKind::LangValueUnknown;
}

static uint32_t sirLangLowerLiteral( SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	const SIRLangToken& token = pState->pTree->pTokens[node.nStartToken];
	const SIRLangValueKind eType = pState->pHIR->pNodes[iNode].eType;
	if ( !sirLangIsExecutableValue( eType ) ) {
		sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	uint64_t nValue = 0;
	if ( eType == SIRLangValueKind::LangValueBool ) {
		if ( sirLangEqualNodeToken( pState, iNode, "true" ) || sirLangEqualNodeToken( pState, iNode, "ON" ) ) {
			nValue = 1;
		} else if ( !sirLangEqualNodeToken( pState, iNode, "false" ) && !sirLangEqualNodeToken( pState, iNode, "OFF" ) ) {
			sirLangError( pState, SIRLangLowerError::LangLowerInvalidLiteral, iNode );
			return SIR_LANG_INVALID_INDEX;
		}
	} else if ( eType == SIRLangValueKind::LangValueF32 || eType == SIRLangValueKind::LangValueF64 ) {
		if ( !sirLangParseFloatBits( pState->pTree->source.pBytes + token.nOffset, token.nLength, eType, &nValue ) ) {
			sirLangError( pState, SIRLangLowerError::LangLowerInvalidLiteral, iNode );
			return SIR_LANG_INVALID_INDEX;
		}
	} else if ( !sirLangParseUnsigned( pState->pTree->source.pBytes + token.nOffset, token.nLength, &nValue ) ) {
		sirLangError( pState, SIRLangLowerError::LangLowerInvalidLiteral, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	const uint32_t iDest = sirLangNewRegister( pState, iNode );
	if ( iDest == SIR_LANG_INVALID_INDEX ) {
		return iDest;
	}
	sirLangEmit( pState, { SIRLangOpcode::LangOpConst, eType, 0, iDest, 0, 0, 0, nValue, iNode } );
	return iDest;
}

static const SIRLangResolvedCall *sirLangFindCall( const SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	for ( uint32_t i = 0; i < pState->pSignatures->nCallCount; ++i ) {
		if ( pState->pSignatures->pCalls[i].iCallNode == iNode ) {
			return &pState->pSignatures->pCalls[i];
		}
	}
	return nullptr;
}

static uint32_t sirLangTargetIndex( const SIRLangLowerState *pState, uint32_t iDeclaration ) noexcept
{
	for ( uint32_t i = 0; i < pState->pOutput->program.nFunctionCount; ++i ) {
		if ( pState->pSignatures->pFunctions[i].iDeclarationNode == iDeclaration ) {
			return i;
		}
	}
	return SIR_LANG_INVALID_INDEX;
}

static bool sirLangSameTokenBytes( const SIRLangLowerState *pState, uint32_t iFirst, uint32_t iSecond ) noexcept
{
	if ( iFirst >= pState->pTree->nTokenCount || iSecond >= pState->pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& first = pState->pTree->pTokens[iFirst];
	const SIRLangToken& second = pState->pTree->pTokens[iSecond];
	return first.nLength == second.nLength &&
		   memcmp( pState->pTree->source.pBytes + first.nOffset, pState->pTree->source.pBytes + second.nOffset, first.nLength ) == 0;
}

static uint32_t sirLangNamedArgumentIndex( const SIRLangLowerState *pState, uint32_t iNameToken, uint32_t iTarget, bool bExternal ) noexcept
{
	if ( !bExternal ) {
		const SIRLangFunctionSignature& function = pState->pSignatures->pFunctions[iTarget];
		for ( uint32_t iParam = 0; iParam < function.nParameterCount; ++iParam ) {
			const uint32_t iExpected = pState->pSignatures->pParameters[function.iFirstParameter + iParam].iNameToken;
			if ( sirLangSameTokenBytes( pState, iNameToken, iExpected ) ) {
				return iParam;
			}
		}
		return SIR_LANG_INVALID_INDEX;
	}
	const SIRLangCIRCapability& capability = pState->pOutput->pCapabilities[iTarget];
	for ( uint32_t iExternal = 0; iExternal < pState->pSignatures->nExternalCount; ++iExternal ) {
		const SIRLangExternalSignature& external = pState->pSignatures->pExternals[iExternal];
		if ( external.nFunctionId != capability.nFunctionId || external.nSignatureId != capability.nSignatureId ) {
			continue;
		}
		for ( uint32_t iParam = 0; iParam < external.nParameterCount; ++iParam ) {
			if ( sirLangNodeText( pState, iNameToken, external.ppszParameterNames[iParam] ) ) {
				return iParam;
			}
		}
	}
	return SIR_LANG_INVALID_INDEX;
}

static uint32_t sirLangLowerCall( SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	const SIRLangResolvedCall *pCall = sirLangFindCall( pState, iNode );
	if ( pCall == nullptr ) {
		sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	const bool bExternal = pCall->iDeclarationNode == SIR_LANG_INVALID_INDEX;
	uint32_t iTarget = SIR_LANG_INVALID_INDEX;
	if ( bExternal ) {
		for ( uint32_t i = 0; i < pState->pOutput->nCapabilityCount; ++i ) {
			const SIRLangCIRCapability& capability = pState->pOutput->pCapabilities[i];
			if ( capability.nFunctionId == pCall->nFunctionId && capability.nSignatureId == pCall->nSignatureFingerprint ) {
				iTarget = i;
				break;
			}
		}
	} else {
		iTarget = sirLangTargetIndex( pState, pCall->iDeclarationNode );
	}
	if ( iTarget == SIR_LANG_INVALID_INDEX ) {
		sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iNode );
		return iTarget;
	}
	const uint32_t nExpected = bExternal ? pState->pOutput->pCapabilities[iTarget].nParameterCount : pState->pSignatures->pFunctions[iTarget].nParameterCount;
	if ( nExpected > SIR_LANG_VM_MAX_PARAMETERS ) {
		sirLangError( pState, SIRLangLowerError::LangLowerCapacity, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	const uint32_t iCallee = sirLangFirstChild( pState, iNode );
	uint32_t szArguments[SIR_LANG_VM_MAX_PARAMETERS];
	memset( szArguments, 0, sizeof( szArguments ) );
	for ( uint32_t i = 0; i < SIR_LANG_VM_MAX_PARAMETERS; ++i ) {
		szArguments[i] = SIR_LANG_INVALID_INDEX;
	}
	uint32_t nPositional = 0;
	uint32_t nActual = 0;
	for ( uint32_t iArg = sirLangNextChild( pState, iCallee ); iArg != SIR_LANG_INVALID_INDEX; iArg = sirLangNextChild( pState, iArg ) ) {
		const bool bNamed = pState->pTree->pNodes[iArg].eKind == SIRLangSyntaxKind::LangSyntaxNamedArgument;
		const uint32_t iParam = bNamed ? sirLangNamedArgumentIndex( pState, pState->pTree->pNodes[iArg].nStartToken, iTarget, bExternal ) : nPositional++;
		if ( iParam >= nExpected || szArguments[iParam] != SIR_LANG_INVALID_INDEX ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iArg );
			return SIR_LANG_INVALID_INDEX;
		}
		const uint32_t iValue = bNamed ? sirLangFirstChild( pState, iArg ) : iArg;
		szArguments[iParam] = sirLangLowerExpression( pState, iValue );
		if ( pState->pOutput->eError != SIRLangLowerError::LangLowerOk ) {
			return SIR_LANG_INVALID_INDEX;
		}
		++nActual;
	}
	if ( nActual != nExpected ) {
		sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	const uint32_t iCallArg = pState->pOutput->program.nCallArgumentCount;
	if ( iCallArg > pState->pOutput->nCallArgumentCapacity || nActual > pState->pOutput->nCallArgumentCapacity - iCallArg ) {
		sirLangError( pState, SIRLangLowerError::LangLowerCapacity, iNode );
		return SIR_LANG_INVALID_INDEX;
	}
	for ( uint32_t i = 0; i < nExpected; ++i ) {
		if ( szArguments[i] == SIR_LANG_INVALID_INDEX ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iNode );
			return SIR_LANG_INVALID_INDEX;
		}
		pState->pOutput->pCallArguments[iCallArg + i] = szArguments[i];
	}
	pState->pOutput->program.nCallArgumentCount += nExpected;
	const uint32_t iDestination = sirLangNewRegister( pState, iNode );
	if ( iDestination == SIR_LANG_INVALID_INDEX ) {
		return iDestination;
	}
	const SIRLangValueKind eType = pState->pHIR->pNodes[iNode].eType;
	sirLangEmit(
		pState, { bExternal ? SIRLangOpcode::LangOpCallNative : SIRLangOpcode::LangOpCall, eType, 0, iDestination, iTarget, nExpected, iCallArg, 0, iNode }
	);
	return iDestination;
}

struct SIRLangBinaryModifiers
{
	bool bReverse;
	bool bNegate;
};

static SIRLangOpcode sirLangBinaryOp( const SIRLangLowerState *pState, uint32_t iLeft, uint32_t iRight, SIRLangBinaryModifiers *pModifiers ) noexcept
{
	const uint32_t iStart = pState->pTree->pNodes[iLeft].nEndToken;
	const uint32_t iEnd = pState->pTree->pNodes[iRight].nStartToken;
	pModifiers->bReverse = false;
	pModifiers->bNegate = false;
	for ( uint32_t iToken = iStart; iToken < iEnd; ++iToken ) {
		if ( sirLangNodeText( pState, iToken, "+" ) ) {
			return SIRLangOpcode::LangOpAdd;
		}
		if ( sirLangNodeText( pState, iToken, "-" ) ) {
			return SIRLangOpcode::LangOpSubtract;
		}
		if ( sirLangNodeText( pState, iToken, "*" ) ) {
			return SIRLangOpcode::LangOpMultiply;
		}
		if ( sirLangNodeText( pState, iToken, "/" ) ) {
			return SIRLangOpcode::LangOpDivide;
		}
		if ( sirLangNodeText( pState, iToken, "and" ) ) {
			return SIRLangOpcode::LangOpAnd;
		}
		if ( sirLangNodeText( pState, iToken, "or" ) ) {
			return SIRLangOpcode::LangOpOr;
		}
		if ( sirLangNodeText( pState, iToken, "xor" ) ) {
			pModifiers->bNegate = true;
			return SIRLangOpcode::LangOpEqual;
		}
		if ( sirLangNodeText( pState, iToken, "=" ) ) {
			return SIRLangOpcode::LangOpEqual;
		}
		if ( sirLangNodeText( pState, iToken, "!" ) ) {
			pModifiers->bNegate = true;
			return SIRLangOpcode::LangOpEqual;
		}
		if ( sirLangNodeText( pState, iToken, "<" ) ) {
			return iToken + 1 < iEnd && sirLangNodeText( pState, iToken + 1, "=" ) ? SIRLangOpcode::LangOpLessEqual : SIRLangOpcode::LangOpLess;
		}
		if ( sirLangNodeText( pState, iToken, ">" ) ) {
			pModifiers->bReverse = true;
			return iToken + 1 < iEnd && sirLangNodeText( pState, iToken + 1, "=" ) ? SIRLangOpcode::LangOpLessEqual : SIRLangOpcode::LangOpLess;
		}
	}
	return SIRLangOpcode::LangOpPhi;
}

// Boolean operators are control flow: the RHS may contain a native call,
// effect, or failing arithmetic operation and must never be evaluated eagerly.
static uint32_t sirLangLowerLogical( SIRLangLowerState *pState, uint32_t iNode, uint32_t iLeft, uint32_t iRight ) noexcept
{
	const uint32_t iLeftValue = sirLangLowerExpression( pState, iLeft );
	if ( iLeftValue == SIR_LANG_INVALID_INDEX ) {
		return iLeftValue;
	}
	if ( sirLangRegisterType( pState, iLeftValue ) != SIRLangValueKind::LangValueBool ) {
		sirLangError( pState, SIRLangLowerError::LangLowerType, iNode );
		return SIR_LANG_INVALID_INDEX;
	}

	SIRLangBinaryModifiers modifiers{};
	const SIRLangOpcode eOpcode = sirLangBinaryOp( pState, iLeft, iRight, &modifiers );
	if ( eOpcode != SIRLangOpcode::LangOpAnd && eOpcode != SIRLangOpcode::LangOpOr ) {
		sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
		return SIR_LANG_INVALID_INDEX;
	}

	const uint32_t iBranch =
		sirLangEmit( pState, { SIRLangOpcode::LangOpJumpFalse, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, iLeftValue, 0, 0, 0, iNode } );
	if ( iBranch == SIR_LANG_INVALID_INDEX ) {
		return SIR_LANG_INVALID_INDEX;
	}

	// On a true LHS, 'and' evaluates its RHS while 'or' returns true.
	uint32_t iTrueValue = SIR_LANG_INVALID_INDEX;
	if ( eOpcode == SIRLangOpcode::LangOpAnd ) {
		iTrueValue = sirLangLowerExpression( pState, iRight );
	} else {
		iTrueValue = sirLangNewRegister( pState, iNode );
		if ( iTrueValue != SIR_LANG_INVALID_INDEX ) {
			sirLangEmit( pState, { SIRLangOpcode::LangOpConst, SIRLangValueKind::LangValueBool, 0, iTrueValue, 0, 0, 0, 1, iNode } );
		}
	}
	if ( iTrueValue == SIR_LANG_INVALID_INDEX || pState->pOutput->eError != SIRLangLowerError::LangLowerOk ) {
		return SIR_LANG_INVALID_INDEX;
	}
	if ( sirLangRegisterType( pState, iTrueValue ) != SIRLangValueKind::LangValueBool ) {
		sirLangError( pState, SIRLangLowerError::LangLowerType, iNode );
		return SIR_LANG_INVALID_INDEX;
	}

	const uint32_t iTrueExit = sirLangEmit( pState, { SIRLangOpcode::LangOpJump, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, 0, 0, 0, 0, iNode } );
	if ( iTrueExit == SIR_LANG_INVALID_INDEX ) {
		return SIR_LANG_INVALID_INDEX;
	}

	// The false LHS skips RHS for 'and', evaluates RHS for 'or'.
	pState->pOutput->pInstructions[iBranch].nAuxiliary = pState->pOutput->program.nInstructionCount;
	uint32_t iFalseValue = SIR_LANG_INVALID_INDEX;
	if ( eOpcode == SIRLangOpcode::LangOpOr ) {
		iFalseValue = sirLangLowerExpression( pState, iRight );
	} else {
		iFalseValue = sirLangNewRegister( pState, iNode );
		if ( iFalseValue != SIR_LANG_INVALID_INDEX ) {
			sirLangEmit( pState, { SIRLangOpcode::LangOpConst, SIRLangValueKind::LangValueBool, 0, iFalseValue, 0, 0, 0, 0, iNode } );
		}
	}
	if ( iFalseValue == SIR_LANG_INVALID_INDEX || pState->pOutput->eError != SIRLangLowerError::LangLowerOk ) {
		return SIR_LANG_INVALID_INDEX;
	}
	if ( sirLangRegisterType( pState, iFalseValue ) != SIRLangValueKind::LangValueBool ) {
		sirLangError( pState, SIRLangLowerError::LangLowerType, iNode );
		return SIR_LANG_INVALID_INDEX;
	}

	pState->pOutput->pInstructions[iTrueExit].nAuxiliary = pState->pOutput->program.nInstructionCount;
	const uint32_t iPhi = sirLangNewRegister( pState, iNode );
	if ( iPhi != SIR_LANG_INVALID_INDEX ) {
		sirLangEmit( pState, { SIRLangOpcode::LangOpPhi, SIRLangValueKind::LangValueBool, 0, iPhi, iTrueValue, iFalseValue, iTrueExit, 0, iNode } );
	}
	return iPhi;
}

static uint32_t sirLangLowerExpression( SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || !sirLangEnter( pState, iNode ) ) {
		return SIR_LANG_INVALID_INDEX;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	uint32_t iValue = SIR_LANG_INVALID_INDEX;
	switch ( node.eKind ) {
	case SIRLangSyntaxKind::LangSyntaxLiteral:
		iValue = sirLangLowerLiteral( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxName: {
		const uint32_t iDecl = pState->pHIR->pNodes[iNode].iDeclarationNode;
		if ( iDecl < 4096 ) {
			iValue = pState->szCurrentValues[iDecl];
		}
		if ( iValue == SIR_LANG_INVALID_INDEX ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iNode );
		}
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxCall:
		iValue = sirLangLowerCall( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxGroup:
		iValue = sirLangLowerExpression( pState, sirLangFirstChild( pState, iNode ) );
		break;
	case SIRLangSyntaxKind::LangSyntaxUnary: {
		const SIRLangValueKind eSignedType = pState->pHIR->pNodes[iNode].eType;
		if ( sirLangEqualNodeToken( pState, iNode, "-" ) &&
			 ( eSignedType == SIRLangValueKind::LangValueI8 || eSignedType == SIRLangValueKind::LangValueI16 || eSignedType == SIRLangValueKind::LangValueI32 ||
				 eSignedType == SIRLangValueKind::LangValueI64 ) ) {
			uint32_t iLiteral = sirLangFirstChild( pState, iNode );
			while ( iLiteral < pState->pTree->nNodeCount && pState->pTree->pNodes[iLiteral].eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
				iLiteral = sirLangFirstChild( pState, iLiteral );
			}
			if ( iLiteral < pState->pTree->nNodeCount && pState->pTree->pNodes[iLiteral].eKind == SIRLangSyntaxKind::LangSyntaxLiteral ) {
				const SIRLangToken& token = pState->pTree->pTokens[pState->pTree->pNodes[iLiteral].nStartToken];
				uint64_t nMagnitude = 0;
				if ( sirLangParseUnsigned( pState->pTree->source.pBytes + token.nOffset, token.nLength, &nMagnitude ) ) {
					iValue = sirLangNewRegister( pState, iNode );
					if ( iValue != SIR_LANG_INVALID_INDEX ) {
						sirLangEmit( pState, { SIRLangOpcode::LangOpConst, eSignedType, 0, iValue, 0, 0, 0, ( ~nMagnitude ) + 1, iNode } );
					}
					break;
				}
			}
		}
		const uint32_t iOperand = sirLangLowerExpression( pState, sirLangFirstChild( pState, iNode ) );
		if ( iOperand == SIR_LANG_INVALID_INDEX ) {
			break;
		}
		const SIRLangValueKind eType = pState->pHIR->pNodes[iNode].eType;
		if ( sirLangEqualNodeToken( pState, iNode, "-" ) && ( eType == SIRLangValueKind::LangValueF32 || eType == SIRLangValueKind::LangValueF64 ) ) {
			// Float arithmetic is not yet a GraphVM opcode. A unary sign on a
			// constant can be represented exactly by flipping its IEEE sign bit.
			if ( pState->pOutput->program.nInstructionCount == 0 ) {
				sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
				break;
			}
			SIRLangCIRInstruction& constant = pState->pOutput->pInstructions[pState->pOutput->program.nInstructionCount - 1];
			if ( constant.eOpcode != SIRLangOpcode::LangOpConst || constant.iDestination != iOperand || constant.eType != eType ) {
				sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
				break;
			}
			constant.nImmediate ^= eType == SIRLangValueKind::LangValueF32 ? UINT64_C( 0x80000000 ) : UINT64_C( 0x8000000000000000 );
			iValue = iOperand;
			break;
		}
		if ( sirLangEqualNodeToken( pState, iNode, "+" ) ) {
			iValue = iOperand;
			break;
		}
		if ( sirLangEqualNodeToken( pState, iNode, "not" ) || sirLangEqualNodeToken( pState, iNode, "!" ) ) {
			iValue = sirLangNewRegister( pState, iNode );
			if ( iValue != SIR_LANG_INVALID_INDEX ) {
				sirLangEmit( pState, { SIRLangOpcode::LangOpNot, SIRLangValueKind::LangValueBool, 0, iValue, iOperand, 0, 0, 0, iNode } );
			}
			break;
		}
		if ( sirLangEqualNodeToken( pState, iNode, "-" ) && eType >= SIRLangValueKind::LangValueI8 && eType <= SIRLangValueKind::LangValueU64 ) {
			const uint32_t iZero = sirLangNewRegister( pState, iNode );
			iValue = sirLangNewRegister( pState, iNode );
			if ( iValue != SIR_LANG_INVALID_INDEX && iZero != SIR_LANG_INVALID_INDEX ) {
				sirLangEmit( pState, { SIRLangOpcode::LangOpConst, eType, 0, iZero, 0, 0, 0, 0, iNode } );
				sirLangEmit( pState, { SIRLangOpcode::LangOpSubtract, eType, 0, iValue, iZero, iOperand, 0, 0, iNode } );
			}
			break;
		}
		sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxBinary: {
		const uint32_t iLeft = sirLangFirstChild( pState, iNode );
		const uint32_t iRight = sirLangNextChild( pState, iLeft );
		if ( iRight >= pState->pTree->nNodeCount ) {
			sirLangError( pState, SIRLangLowerError::LangLowerInvalidInput, iNode );
			break;
		}
		SIRLangBinaryModifiers modifiers{};
		const SIRLangOpcode eOp = sirLangBinaryOp( pState, iLeft, iRight, &modifiers );
		if ( eOp == SIRLangOpcode::LangOpAnd || eOp == SIRLangOpcode::LangOpOr ) {
			iValue = sirLangLowerLogical( pState, iNode, iLeft, iRight );
			break;
		}
		uint32_t iA = sirLangLowerExpression( pState, iLeft );
		uint32_t iB = sirLangLowerExpression( pState, iRight );
		if ( iA == SIR_LANG_INVALID_INDEX || iB == SIR_LANG_INVALID_INDEX ) {
			break;
		}
		// 'xor' is eager and both operands must be boolean. It lowers to
		// inequality, preserving one canonical scalar opcode set in v1.
		const uint32_t iOperator = pState->pTree->pNodes[iLeft].nEndToken;
		if ( sirLangNodeText( pState, iOperator, "xor" ) && ( sirLangRegisterType( pState, iA ) != SIRLangValueKind::LangValueBool ||
																sirLangRegisterType( pState, iB ) != SIRLangValueKind::LangValueBool ) ) {
			sirLangError( pState, SIRLangLowerError::LangLowerType, iNode );
			break;
		}
		if ( eOp == SIRLangOpcode::LangOpPhi ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
			break;
		}
		if ( modifiers.bReverse ) {
			const uint32_t iTemp = iA;
			iA = iB;
			iB = iTemp;
		}
		iValue = sirLangNewRegister( pState, iNode );
		if ( iValue != SIR_LANG_INVALID_INDEX ) {
			sirLangEmit( pState, { eOp, pState->pHIR->pNodes[iNode].eType, 0, iValue, iA, iB, 0, 0, iNode } );
			if ( modifiers.bNegate ) {
				const uint32_t iNot = sirLangNewRegister( pState, iNode );
				if ( iNot != SIR_LANG_INVALID_INDEX ) {
					sirLangEmit( pState, { SIRLangOpcode::LangOpNot, SIRLangValueKind::LangValueBool, 0, iNot, iValue, 0, 0, 0, iNode } );
					iValue = iNot;
				}
			}
		}
		break;
	}
	default:
		sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
		break;
	}
	--pState->nDepth;
	return iValue;
}

static void sirLangLowerBlock( SIRLangLowerState *pState, uint32_t iBlock ) noexcept
{
	if ( iBlock >= pState->pTree->nNodeCount || pState->pTree->pNodes[iBlock].eKind != SIRLangSyntaxKind::LangSyntaxBlock || !sirLangEnter( pState, iBlock ) ) {
		sirLangError( pState, SIRLangLowerError::LangLowerInvalidInput, iBlock );
		return;
	}
	for ( uint32_t iStmt = sirLangFirstChild( pState, iBlock ); iStmt != SIR_LANG_INVALID_INDEX; iStmt = sirLangNextChild( pState, iStmt ) ) {
		if ( pState->bTerminated || pState->pOutput->eError != SIRLangLowerError::LangLowerOk ) {
			break;
		}
		sirLangLowerStatement( pState, iStmt );
	}
	--pState->nDepth;
}

static void sirLangLowerStatement( SIRLangLowerState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount ) {
		sirLangError( pState, SIRLangLowerError::LangLowerInvalidInput, iNode );
		return;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	switch ( node.eKind ) {
	case SIRLangSyntaxKind::LangSyntaxLet: {
		uint32_t iExpression = sirLangFirstChild( pState, iNode );
		if ( iExpression < pState->pTree->nNodeCount && pState->pTree->pNodes[iExpression].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
			iExpression = sirLangNextChild( pState, iExpression );
		}
		if ( iExpression >= pState->pTree->nNodeCount ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
			return;
		}
		const uint32_t iValue = sirLangLowerExpression( pState, iExpression );
		if ( iNode < 4096 ) {
			pState->szCurrentValues[iNode] = iValue;
		}
		return;
	}
	case SIRLangSyntaxKind::LangSyntaxReturn: {
		const uint32_t iExpression = sirLangFirstChild( pState, iNode );
		const bool bVoid = pState->pOutput->pFunctions[pState->iFunction].eReturnType == SIRLangValueKind::LangValueVoid;
		const uint32_t iValue = iExpression == SIR_LANG_INVALID_INDEX ? SIR_LANG_INVALID_INDEX : sirLangLowerExpression( pState, iExpression );
		if ( bVoid != ( iExpression == SIR_LANG_INVALID_INDEX ) ) {
			sirLangError( pState, SIRLangLowerError::LangLowerType, iNode );
			return;
		}
		sirLangEmit(
			pState, { SIRLangOpcode::LangOpReturn, pState->pOutput->pFunctions[pState->iFunction].eReturnType, 0, UINT32_MAX, iValue, 0, 0, 0, iNode }
		);
		pState->bTerminated = true;
		return;
	}
	case SIRLangSyntaxKind::LangSyntaxExpressionStatement:
		sirLangLowerExpression( pState, sirLangFirstChild( pState, iNode ) );
		return;
	case SIRLangSyntaxKind::LangSyntaxAssignment: {
		const uint32_t iLhs = sirLangFirstChild( pState, iNode );
		const uint32_t iRhs = sirLangNextChild( pState, iLhs );
		if ( iLhs >= pState->pTree->nNodeCount || iRhs >= pState->pTree->nNodeCount ||
			 pState->pTree->pNodes[iLhs].eKind != SIRLangSyntaxKind::LangSyntaxName ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
			return;
		}
		const uint32_t iDecl = pState->pHIR->pNodes[iLhs].iDeclarationNode;
		if ( iDecl >= 4096 || pState->szCurrentValues[iDecl] == SIR_LANG_INVALID_INDEX ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnresolved, iNode );
			return;
		}
		pState->szCurrentValues[iDecl] = sirLangLowerExpression( pState, iRhs );
		return;
	}
	case SIRLangSyntaxKind::LangSyntaxBreak: {
		if ( !pState->bInSwitch || pState->nSwitchBreakCount >= sizeof( pState->szSwitchBreaks ) / sizeof( pState->szSwitchBreaks[0] ) ) {
			sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
			return;
		}
		const uint32_t iJump = sirLangEmit( pState, { SIRLangOpcode::LangOpJump, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, 0, 0, 0, 0, iNode } );
		if ( iJump == SIR_LANG_INVALID_INDEX ) {
			return;
		}
		pState->szSwitchBreaks[pState->nSwitchBreakCount++] = iJump;
		pState->bSwitchBreak = true;
		pState->bTerminated = true;
		return;
	}
	case SIRLangSyntaxKind::LangSyntaxSwitch: {
		const uint32_t iSelector = sirLangFirstChild( pState, iNode );
		const uint32_t iSelectorValue = sirLangLowerExpression( pState, iSelector );
		if ( iSelectorValue == SIR_LANG_INVALID_INDEX ) {
			return;
		}
		const SIRLangValueKind eSelectorType = sirLangRegisterType( pState, iSelectorValue );
		const bool bPreviousInSwitch = pState->bInSwitch;
		const uint32_t nPreviousBreakCount = pState->nSwitchBreakCount;
		bool bHasDefault = false;
		bool bAllReturn = true;
		pState->bInSwitch = true;
		for ( uint32_t iBranch = sirLangNextChild( pState, iSelector ); iBranch != SIR_LANG_INVALID_INDEX; iBranch = sirLangNextChild( pState, iBranch ) ) {
			const SIRLangSyntaxNode& branch = pState->pTree->pNodes[iBranch];
			const bool bDefault = branch.eKind == SIRLangSyntaxKind::LangSyntaxDefault;
			if ( !bDefault && branch.eKind != SIRLangSyntaxKind::LangSyntaxCase ) {
				sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iBranch );
				break;
			}
			const uint32_t iCaseValue = branch.nFirstChild;
			uint32_t iBlock = iCaseValue;
			uint32_t iMiss = SIR_LANG_INVALID_INDEX;
			if ( !bDefault ) {
				const uint32_t iConstant = sirLangLowerExpression( pState, iCaseValue );
				if ( iConstant == SIR_LANG_INVALID_INDEX || sirLangRegisterType( pState, iConstant ) != eSelectorType ) {
					sirLangError( pState, SIRLangLowerError::LangLowerType, iBranch );
					break;
				}
				const uint32_t iComparison = sirLangNewRegister( pState, iBranch );
				if ( iComparison == SIR_LANG_INVALID_INDEX ) {
					break;
				}
				sirLangEmit(
					pState, { SIRLangOpcode::LangOpEqual, SIRLangValueKind::LangValueBool, 0, iComparison, iSelectorValue, iConstant, 0, 0, iBranch }
				);
				iMiss =
					sirLangEmit( pState, { SIRLangOpcode::LangOpJumpFalse, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, iComparison, 0, 0, 0, iBranch } );
				iBlock = sirLangNextChild( pState, iCaseValue );
			} else {
				bHasDefault = true;
			}
			pState->bTerminated = false;
			pState->bSwitchBreak = false;
			sirLangLowerBlock( pState, iBlock );
			bAllReturn = bAllReturn && pState->bTerminated && !pState->bSwitchBreak;
			if ( !pState->bTerminated ) {
				// A v1 switch case must terminate with return or break.
				sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iBranch );
			}
			if ( iMiss != SIR_LANG_INVALID_INDEX ) {
				pState->pOutput->pInstructions[iMiss].nAuxiliary = pState->pOutput->program.nInstructionCount;
			}
			if ( pState->pOutput->eError != SIRLangLowerError::LangLowerOk ) {
				break;
			}
		}
		const uint32_t nExit = pState->pOutput->program.nInstructionCount;
		for ( uint32_t i = nPreviousBreakCount; i < pState->nSwitchBreakCount; ++i ) {
			pState->pOutput->pInstructions[pState->szSwitchBreaks[i]].nAuxiliary = nExit;
		}
		pState->nSwitchBreakCount = nPreviousBreakCount;
		pState->bInSwitch = bPreviousInSwitch;
		pState->bSwitchBreak = false;
		pState->bTerminated = bHasDefault && bAllReturn;
		return;
	}
	case SIRLangSyntaxKind::LangSyntaxWhen: {
		const uint32_t iCondition = sirLangFirstChild( pState, iNode );
		const uint32_t iThen = sirLangNextChild( pState, iCondition );
		const uint32_t iElse = sirLangNextChild( pState, iThen );
		const uint32_t iCondValue = sirLangLowerExpression( pState, iCondition );
		if ( iCondValue == SIR_LANG_INVALID_INDEX ) {
			return;
		}
		const uint32_t iBranch =
			sirLangEmit( pState, { SIRLangOpcode::LangOpJumpFalse, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, iCondValue, 0, 0, 0, iNode } );
		const bool bOldConditional = pState->bInConditional;
		pState->bInConditional = true;
		uint32_t szBefore[4096];
		memset( szBefore, 0, sizeof( szBefore ) );
		uint32_t szThen[4096];
		memset( szThen, 0, sizeof( szThen ) );
		uint32_t szElse[4096];
		memset( szElse, 0, sizeof( szElse ) );
		memcpy( szBefore, pState->szCurrentValues, sizeof( szBefore ) );
		sirLangLowerBlock( pState, iThen );
		const bool bThenReturns = pState->bTerminated;
		memcpy( szThen, pState->szCurrentValues, sizeof( szThen ) );
		uint32_t iExit = SIR_LANG_INVALID_INDEX;
		if ( !bThenReturns ) {
			iExit = sirLangEmit( pState, { SIRLangOpcode::LangOpJump, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, 0, 0, 0, 0, iNode } );
		}
		if ( iBranch != SIR_LANG_INVALID_INDEX ) {
			pState->pOutput->pInstructions[iBranch].nAuxiliary = pState->pOutput->program.nInstructionCount;
		}
		memcpy( pState->szCurrentValues, szBefore, sizeof( szBefore ) );
		pState->bTerminated = false;
		bool bElseReturns = false;
		if ( iElse < pState->pTree->nNodeCount && pState->pTree->pNodes[iElse].eKind == SIRLangSyntaxKind::LangSyntaxOtherwise ) {
			sirLangLowerBlock( pState, sirLangFirstChild( pState, iElse ) );
			bElseReturns = pState->bTerminated;
		}
		memcpy( szElse, pState->szCurrentValues, sizeof( szElse ) );
		if ( iExit != SIR_LANG_INVALID_INDEX ) {
			pState->pOutput->pInstructions[iExit].nAuxiliary = pState->pOutput->program.nInstructionCount;
		}
		if ( bThenReturns && !bElseReturns ) {
			memcpy( pState->szCurrentValues, szElse, sizeof( szElse ) );
		} else if ( bElseReturns && !bThenReturns ) {
			memcpy( pState->szCurrentValues, szThen, sizeof( szThen ) );
		} else if ( !bThenReturns && !bElseReturns ) {
			for ( uint32_t iDecl = 0; iDecl < pState->pTree->nNodeCount; ++iDecl ) {
				const uint32_t iA = szThen[iDecl];
				const uint32_t iB = szElse[iDecl];
				if ( iA == iB ) {
					pState->szCurrentValues[iDecl] = iA;
					continue;
				}
				if ( szBefore[iDecl] == SIR_LANG_INVALID_INDEX || iA == SIR_LANG_INVALID_INDEX || iB == SIR_LANG_INVALID_INDEX ) {
					pState->szCurrentValues[iDecl] = SIR_LANG_INVALID_INDEX;
					continue;
				}
				const SIRLangValueKind eType = sirLangRegisterType( pState, iA );
				if ( eType == SIRLangValueKind::LangValueUnknown || eType != sirLangRegisterType( pState, iB ) ) {
					sirLangError( pState, SIRLangLowerError::LangLowerType, iNode );
					break;
				}
				const uint32_t iPhi = sirLangNewRegister( pState, iNode );
				if ( iPhi == SIR_LANG_INVALID_INDEX ) {
					break;
				}
				sirLangEmit( pState, { SIRLangOpcode::LangOpPhi, eType, 0, iPhi, iA, iB, iExit, 0, iNode } );
				pState->szCurrentValues[iDecl] = iPhi;
			}
		}
		pState->bTerminated = bThenReturns && bElseReturns;
		pState->bInConditional = bOldConditional;
		return;
	}

	default:
		sirLangError( pState, SIRLangLowerError::LangLowerUnsupported, iNode );
		return;
	}
}

static uint64_t sirLangModuleFunctionId( uint64_t nModuleId, uint64_t nFingerprint ) noexcept
{
	uint64_t nHash = nModuleId ^ UINT64_C( 0x9e3779b97f4a7c15 );
	nHash ^= nFingerprint + UINT64_C( 0x9e3779b97f4a7c15 ) + ( nHash << 6 ) + ( nHash >> 2 );
	return nHash == 0 ? 1 : nHash;
}

SIRLangLowerError SIRLangBuildCIR(
	const SIRLangSyntaxTree *pTree,
	const SIRLangSignatureOutput *pSignatures,
	const SIRLangHIRProgram *pHIR,
	SIRLangCIRStorage *pOutput
) noexcept
{
	if ( pTree == nullptr || pSignatures == nullptr || pHIR == nullptr || pOutput == nullptr || pTree->pNodes == nullptr || pOutput->pFunctions == nullptr ||
		 pOutput->pInstructions == nullptr || pOutput->pParameterTypes == nullptr || pOutput->pCallArguments == nullptr || pHIR->nCount != pTree->nNodeCount ||
		 pTree->nNodeCount > 4096 || pSignatures->nFunctionCount == 0 || pSignatures->nFunctionCount > pOutput->nFunctionCapacity || pOutput->nModuleId == 0 ||
		 pOutput->nLayoutDigest == 0 || pOutput->nBindingDigest == 0 || ( pOutput->nCapabilityCount > 0 && pOutput->pCapabilities == nullptr ) ) {
		return SIRLangLowerError::LangLowerInvalidInput;
	}
	pOutput->eError = SIRLangLowerError::LangLowerOk;
	pOutput->iErrorNode = SIR_LANG_INVALID_INDEX;
	pOutput->program = {};
	pOutput->program.pFunctions = pOutput->pFunctions;
	pOutput->program.pInstructions = pOutput->pInstructions;
	pOutput->program.pParameterTypes = pOutput->pParameterTypes;
	pOutput->program.pCallArguments = pOutput->pCallArguments;
	pOutput->program.pCapabilities = pOutput->pCapabilities;
	pOutput->program.nCapabilityCount = pOutput->nCapabilityCount;
	pOutput->program.nSchemaId = pOutput->nSchemaId;
	pOutput->program.nLayoutDigest = pOutput->nLayoutDigest;
	pOutput->program.nBindingDigest = pOutput->nBindingDigest;
	pOutput->program.nRevision = SIR_LANG_VM_VERSION;
	pOutput->program.nFunctionCount = pSignatures->nFunctionCount;
	SIRLangLowerState state{};
	state.pTree = pTree;
	state.pSignatures = pSignatures;
	state.pHIR = pHIR;
	state.pOutput = pOutput;
	for ( uint32_t iFunction = 0; iFunction < pSignatures->nFunctionCount; ++iFunction ) {
		const SIRLangFunctionSignature& signature = pSignatures->pFunctions[iFunction];
		if ( signature.iDeclarationNode >= pTree->nNodeCount || signature.nParameterCount > SIR_LANG_VM_MAX_PARAMETERS ||
			 signature.result.eValue == SIRLangValueKind::LangValueUnknown ||
			 ( signature.result.eValue != SIRLangValueKind::LangValueVoid && !sirLangIsExecutableValue( signature.result.eValue ) ) ) {
			return sirLangError( &state, SIRLangLowerError::LangLowerUnsupported, signature.iDeclarationNode );
		}
		SIRLangCIRFunction& function = pOutput->pFunctions[iFunction];
		function = {};
		function.nFunctionId = sirLangModuleFunctionId( pOutput->nModuleId, signature.nFingerprint );
		function.nParameterCount = signature.nParameterCount;
		function.iFirstParameterType = pOutput->program.nParameterTypeCount;
		function.eReturnType = signature.result.eValue;
		if ( signature.nParameterCount > pOutput->nParameterTypeCapacity - pOutput->program.nParameterTypeCount ) {
			return sirLangError( &state, SIRLangLowerError::LangLowerCapacity, signature.iDeclarationNode );
		}
		for ( uint32_t iParam = 0; iParam < signature.nParameterCount; ++iParam ) {
			const SIRLangSignatureParameter& parameter = pSignatures->pParameters[signature.iFirstParameter + iParam];
			if ( !sirLangIsExecutableValue( parameter.type.eValue ) ) {
				return sirLangError( &state, SIRLangLowerError::LangLowerUnsupported, parameter.iDeclarationNode );
			}
			pOutput->pParameterTypes[pOutput->program.nParameterTypeCount++] = parameter.type.eValue;
		}
	}
	for ( uint32_t iFunction = 0; iFunction < pSignatures->nFunctionCount; ++iFunction ) {
		const SIRLangFunctionSignature& signature = pSignatures->pFunctions[iFunction];
		SIRLangCIRFunction& function = pOutput->pFunctions[iFunction];
		state.iFunction = iFunction;
		state.nRegisters = 0;
		state.bTerminated = false;
		state.bInConditional = false;
		state.nDepth = 0;
		for ( uint32_t iNode = 0; iNode < 4096; ++iNode ) {
			state.szCurrentValues[iNode] = SIR_LANG_INVALID_INDEX;
		}
		function.iFirstInstruction = pOutput->program.nInstructionCount;
		for ( uint32_t iParam = 0; iParam < signature.nParameterCount; ++iParam ) {
			const SIRLangSignatureParameter& parameter = pSignatures->pParameters[signature.iFirstParameter + iParam];
			const uint32_t iReg = sirLangNewRegister( &state, parameter.iDeclarationNode );
			if ( iReg == SIR_LANG_INVALID_INDEX ) {
				break;
			}
			state.szCurrentValues[parameter.iDeclarationNode] = iReg;
			sirLangEmit( &state, { SIRLangOpcode::LangOpParameter, parameter.type.eValue, 0, iReg, iParam, 0, 0, 0, parameter.iDeclarationNode } );
		}
		uint32_t iBlock = SIR_LANG_INVALID_INDEX;
		for ( uint32_t iChild = sirLangFirstChild( &state, signature.iDeclarationNode ); iChild != SIR_LANG_INVALID_INDEX;
			iChild = sirLangNextChild( &state, iChild ) ) {
			if ( pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxBlock ) {
				iBlock = iChild;
				break;
			}
		}
		if ( iBlock == SIR_LANG_INVALID_INDEX ) {
			return sirLangError( &state, SIRLangLowerError::LangLowerInvalidInput, signature.iDeclarationNode );
		}
		sirLangLowerBlock( &state, iBlock );
		if ( pOutput->eError != SIRLangLowerError::LangLowerOk ) {
			return pOutput->eError;
		}
		if ( !state.bTerminated && function.eReturnType == SIRLangValueKind::LangValueVoid ) {
			sirLangEmit(
				&state, { SIRLangOpcode::LangOpReturn, SIRLangValueKind::LangValueVoid, 0, UINT32_MAX, UINT32_MAX, 0, 0, 0, signature.iDeclarationNode }
			);
			state.bTerminated = true;
		}
		if ( !state.bTerminated ) {
			return sirLangError( &state, SIRLangLowerError::LangLowerMissingReturn, signature.iDeclarationNode );
		}
		function.nRegisterCount = state.nRegisters > 0 ? state.nRegisters : 1;
		function.nInstructionCount = pOutput->program.nInstructionCount - function.iFirstInstruction;
	}
	if ( SIRLangVerifyCIR( &pOutput->program ) != SIRLangVMError::LangVmOk ) {
		return sirLangError( &state, SIRLangLowerError::LangLowerUnverifiable, pSignatures->pFunctions[0].iDeclarationNode );
	}
	return SIRLangLowerError::LangLowerOk;
}
