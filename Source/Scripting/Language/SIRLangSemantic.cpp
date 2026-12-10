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

#include <Scripting/Language/SIRLangSemantic.h>
#include <string.h>

struct SIRLangDeclarationSpec
{
	uint32_t iScope;
	SIRLangSymbolKind eKind;
	SIRLangValueKind eValue;
};

struct SIRLangSemanticState
{
	const SIRLangSyntaxTree *pTree;
	SIRLangSemanticOutput *pOutput;
	uint32_t szScopes[SIR_LANG_MAX_SEMANTIC_DEPTH];
	uint32_t nScopeDepth;
	uint32_t nDepth;
	uint32_t iSchema;
	SIRLangValueKind eReturnType;
	SIRLangSemanticError eFirstError;
};

static bool sirLangEqualToken( const SIRLangSyntaxTree *pTree, uint32_t iToken, const char *pszText ) noexcept
{
	if ( pszText == nullptr || iToken >= pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& token = pTree->pTokens[iToken];
	const size_t nLength = strlen( pszText );
	return token.nLength == nLength && token.nOffset <= pTree->source.nBytes && token.nLength <= pTree->source.nBytes - token.nOffset &&
		   memcmp( pTree->source.pBytes + token.nOffset, pszText, nLength ) == 0;
}

static bool sirLangSameTokens( const SIRLangSyntaxTree *pTree, uint32_t iFirst, uint32_t iSecond ) noexcept
{
	if ( iFirst >= pTree->nTokenCount || iSecond >= pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& a = pTree->pTokens[iFirst];
	const SIRLangToken& b = pTree->pTokens[iSecond];
	return a.nLength == b.nLength && memcmp( pTree->source.pBytes + a.nOffset, pTree->source.pBytes + b.nOffset, a.nLength ) == 0;
}

static uint32_t sirLangFirstChild( const SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount ) {
		return SIR_LANG_INVALID_INDEX;
	}
	return pState->pTree->pNodes[iNode].nFirstChild;
}

static uint32_t sirLangNextChild( const SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount ) {
		return SIR_LANG_INVALID_INDEX;
	}
	return pState->pTree->pNodes[iNode].nNextSibling;
}

static void sirLangSemanticReport( SIRLangSemanticState *pState, SIRLangSemanticError eError, uint32_t iNode ) noexcept
{
	if ( pState->eFirstError == SIRLangSemanticError::LangSemanticOk ) {
		pState->eFirstError = eError;
	}
	SIRLangSemanticOutput *pOutput = pState->pOutput;
	if ( pOutput->nDiagnosticCount >= pOutput->nDiagnosticCapacity ) {
		pOutput->bTruncated = true;
		pState->eFirstError = SIRLangSemanticError::LangSemanticCapacity;
		return;
	}
	uint32_t iToken = 0;
	if ( iNode < pState->pTree->nNodeCount ) {
		iToken = pState->pTree->pNodes[iNode].nStartToken;
	}
	const SIRLangToken& token = pState->pTree->pTokens[iToken < pState->pTree->nTokenCount ? iToken : 0];
	pOutput->pDiagnostics[pOutput->nDiagnosticCount++] = { eError, iNode, token.nOffset, token.nLine, token.nColumn };
}

static void sirLangRecordReference( SIRLangSemanticState *pState, uint32_t iNode, uint32_t iDeclaration, SIRLangValueKind eValue ) noexcept
{
	SIRLangSemanticOutput *pOutput = pState->pOutput;
	if ( pOutput->nReferenceCount >= pOutput->nReferenceCapacity ) {
		pOutput->bTruncated = true;
		pState->eFirstError = SIRLangSemanticError::LangSemanticCapacity;
		return;
	}
	pOutput->pReferences[pOutput->nReferenceCount++] = { iNode, iDeclaration, eValue };
	++pOutput->nResolvedReferences;
}

static bool sirLangPushScope( SIRLangSemanticState *pState, uint32_t iScope ) noexcept
{
	if ( pState->nScopeDepth >= SIR_LANG_MAX_SEMANTIC_DEPTH ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticDepthLimit, iScope );
		return false;
	}
	pState->szScopes[pState->nScopeDepth++] = iScope;
	return true;
}

static bool sirLangEnterNode( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( ++pState->nDepth > SIR_LANG_MAX_SEMANTIC_DEPTH ) {
		--pState->nDepth;
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticDepthLimit, iNode );
		return false;
	}
	return true;
}

static SIRLangValueKind sirLangPrimitiveType( const SIRLangSyntaxTree *pTree, uint32_t iToken ) noexcept
{
	static constexpr struct
	{
		const char *pszName;
		SIRLangValueKind eKind;
	} s_szTypes[] = { { "void", SIRLangValueKind::LangValueVoid },
		{ "bool", SIRLangValueKind::LangValueBool },
		{ "i8", SIRLangValueKind::LangValueI8 },
		{ "u8", SIRLangValueKind::LangValueU8 },
		{ "i16", SIRLangValueKind::LangValueI16 },
		{ "u16", SIRLangValueKind::LangValueU16 },
		{ "i32", SIRLangValueKind::LangValueI32 },
		{ "u32", SIRLangValueKind::LangValueU32 },
		{ "i64", SIRLangValueKind::LangValueI64 },
		{ "u64", SIRLangValueKind::LangValueU64 },
		{ "f16", SIRLangValueKind::LangValueF16 },
		{ "f32", SIRLangValueKind::LangValueF32 },
		{ "f64", SIRLangValueKind::LangValueF64 },
		{ "atom", SIRLangValueKind::LangValueAtom } };

	for ( uint32_t iType = 0; iType < sizeof( s_szTypes ) / sizeof( s_szTypes[0] ); ++iType ) {
		if ( sirLangEqualToken( pTree, iToken, s_szTypes[iType].pszName ) ) {
			return s_szTypes[iType].eKind;
		}
	}
	return SIRLangValueKind::LangValueUnknown;
}

static bool sirLangGenericTypeName( const SIRLangSyntaxTree *pTree, uint32_t iToken ) noexcept
{
	static constexpr const char *s_pszGeneric[] = { "handle", "option", "result", "variant", "stack_list", "slice", "vec", "fixed", "fn" };
	for ( uint32_t iName = 0; iName < sizeof( s_pszGeneric ) / sizeof( s_pszGeneric[0] ); ++iName ) {
		if ( sirLangEqualToken( pTree, iToken, s_pszGeneric[iName] ) ) {
			return true;
		}
	}
	return false;
}

static bool sirLangOtherBuiltinType( const SIRLangSyntaxTree *pTree, uint32_t iToken ) noexcept
{
	static constexpr const char *s_pszTypes[] = {
		"vec2", "vec3", "vec4", "quat", "mat3", "mat4", "color", "color8", "text", "rune", "duration", "unorm8", "unorm16", "snorm8", "snorm16" };
	for ( uint32_t iName = 0; iName < sizeof( s_pszTypes ) / sizeof( s_pszTypes[0] ); ++iName ) {
		if ( sirLangEqualToken( pTree, iToken, s_pszTypes[iName] ) ) {
			return true;
		}
	}
	return false;
}

static bool sirLangMatchExternal( const SIRLangSemanticState *pState, uint32_t iToken, SIRLangSymbolKind eKind, SIRLangValueKind *pValue ) noexcept
{
	for ( uint32_t iItem = 0; iItem < pState->pOutput->nExternalCount; ++iItem ) {
		const SIRLangExternalSymbol& ext = pState->pOutput->pExternals[iItem];
		if ( ext.eKind == eKind && sirLangEqualToken( pState->pTree, iToken, ext.pszName ) ) {
			*pValue = ext.eValue;
			return true;
		}
	}
	return false;
}

static uint32_t sirLangDeclarationName( const SIRLangSyntaxTree *pTree, uint32_t iNode ) noexcept
{
	const SIRLangSyntaxNode& node = pTree->pNodes[iNode];
	const uint32_t iStart = node.nStartToken;
	if ( iStart >= node.nEndToken || iStart >= pTree->nTokenCount ) {
		return SIR_LANG_INVALID_INDEX;
	}
	uint32_t iToken = iStart;
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxConditionBank ) {
		iToken += 2;
	} else if ( node.eKind == SIRLangSyntaxKind::LangSyntaxEvent ) {
		// Legacy hand-authored AST fixtures use "on Name"; the modern parser
		// requires "on event Name". This does not accept legacy source syntax.
		iToken += sirLangEqualToken( pTree, iStart + 1, "event" ) ? 2 : 1;
	} else if ( node.eKind == SIRLangSyntaxKind::LangSyntaxParameter || node.eKind == SIRLangSyntaxKind::LangSyntaxField ) {
		const bool bFieldPrefix = sirLangEqualToken( pTree, iStart, "field" );
		if ( bFieldPrefix ) {
			iToken = iStart + 1;
		}
		// A typed declaration emitted by the C-style parser carries the type
		// as its first child and the name after that type. Older AST fixtures
		// may begin with the name and a colon instead.
		uint32_t iType = node.nFirstChild;
		for ( uint32_t n = 0; iType < pTree->nNodeCount && n < pTree->nNodeCount; iType = pTree->pNodes[iType].nNextSibling, ++n ) {
			const SIRLangSyntaxNode& child = pTree->pNodes[iType];
			if ( child.eKind == SIRLangSyntaxKind::LangSyntaxType && child.nStartToken == iToken ) {
				iToken = child.nEndToken;
				break;
			}
		}
	} else {
		++iToken;
	}
	return iToken < node.nEndToken && iToken < pTree->nTokenCount && pTree->pTokens[iToken].eKind == SIRLangTokenKind::LangTokenIdentifier
			   ? iToken
			   : SIR_LANG_INVALID_INDEX;
}

static SIRLangSemanticSymbol *sirLangFindSymbol( SIRLangSemanticState *pState, uint32_t iToken ) noexcept
{
	for ( uint32_t iDepth = pState->nScopeDepth; iDepth > 0; --iDepth ) {
		const uint32_t iScope = pState->szScopes[iDepth - 1];
		for ( uint32_t iSymbol = pState->pOutput->nSymbolCount; iSymbol > 0; --iSymbol ) {
			SIRLangSemanticSymbol& symbol = pState->pOutput->pSymbols[iSymbol - 1];
			if ( symbol.iScopeNode == iScope && sirLangSameTokens( pState->pTree, symbol.iNameToken, iToken ) ) {
				return &symbol;
			}
		}
	}
	return nullptr;
}

static SIRLangSemanticSymbol *sirLangFindInScope( SIRLangSemanticState *pState, uint32_t iToken, uint32_t iScope ) noexcept
{
	for ( uint32_t iSymbol = 0; iSymbol < pState->pOutput->nSymbolCount; ++iSymbol ) {
		SIRLangSemanticSymbol& symbol = pState->pOutput->pSymbols[iSymbol];
		if ( symbol.iScopeNode == iScope && sirLangSameTokens( pState->pTree, symbol.iNameToken, iToken ) ) {
			return &symbol;
		}
	}
	return nullptr;
}

static SIRLangSemanticSymbol *sirLangFindTypeDeclaration( SIRLangSemanticState *pState, uint32_t iToken ) noexcept
{
	for ( uint32_t iSymbol = 0; iSymbol < pState->pOutput->nSymbolCount; ++iSymbol ) {
		SIRLangSemanticSymbol& symbol = pState->pOutput->pSymbols[iSymbol];
		if ( symbol.iScopeNode == pState->pTree->nRoot &&
			 ( symbol.eKind == SIRLangSymbolKind::LangSymbolType || symbol.eKind == SIRLangSymbolKind::LangSymbolBehavior ) &&
			 sirLangSameTokens( pState->pTree, symbol.iNameToken, iToken ) ) {
			return &symbol;
		}
	}
	return nullptr;
}

static SIRLangSemanticSymbol *sirLangDeclare( SIRLangSemanticState *pState, uint32_t iNode, const SIRLangDeclarationSpec& spec ) noexcept
{
	const uint32_t iToken = sirLangDeclarationName( pState->pTree, iNode );
	if ( iToken == SIR_LANG_INVALID_INDEX ) {
		return nullptr;
	}
	SIRLangSemanticSymbol *pPrevious = sirLangFindInScope( pState, iToken, spec.iScope );
	if ( pPrevious != nullptr ) {
		if ( pPrevious->iDeclarationNode == iNode ) {
			return pPrevious;
		}
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticDuplicateSymbol, iNode );
		return nullptr;
	}
	if ( pState->pOutput->nSymbolCount >= pState->pOutput->nSymbolCapacity ) {
		pState->pOutput->bTruncated = true;
		pState->eFirstError = SIRLangSemanticError::LangSemanticCapacity;
		return nullptr;
	}
	SIRLangSemanticSymbol& symbol = pState->pOutput->pSymbols[pState->pOutput->nSymbolCount++];
	symbol = { iToken, iNode, spec.iScope, SIR_LANG_INVALID_INDEX, spec.eKind, spec.eValue };
	return &symbol;
}

static bool sirLangDeclarationKind( SIRLangSyntaxKind eSyntax, SIRLangSymbolKind *pKind ) noexcept
{
	switch ( eSyntax ) {
	case SIRLangSyntaxKind::LangSyntaxSchema:
	case SIRLangSyntaxKind::LangSyntaxInterface:
	case SIRLangSyntaxKind::LangSyntaxRecord:
	case SIRLangSyntaxKind::LangSyntaxEnum:
		*pKind = SIRLangSymbolKind::LangSymbolType;
		return true;
	case SIRLangSyntaxKind::LangSyntaxClass:
	case SIRLangSyntaxKind::LangSyntaxBehavior:
		*pKind = SIRLangSymbolKind::LangSymbolBehavior;
		return true;
	case SIRLangSyntaxKind::LangSyntaxFunction:
		*pKind = SIRLangSymbolKind::LangSymbolFunction;
		return true;
	case SIRLangSyntaxKind::LangSyntaxEvent:
		*pKind = SIRLangSymbolKind::LangSymbolEvent;
		return true;
	default:
		return false;
	}
}

static void sirLangPredeclare( SIRLangSemanticState *pState, uint32_t iScope ) noexcept
{
	uint32_t iChild = sirLangFirstChild( pState, iScope );
	for ( uint32_t nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount; ++nSteps ) {
		SIRLangSymbolKind eKind = SIRLangSymbolKind::LangSymbolLocal;
		const SIRLangSyntaxKind eSyntax = pState->pTree->pNodes[iChild].eKind;
		if ( sirLangDeclarationKind( eSyntax, &eKind ) ) {
			sirLangDeclare(
				pState,
				iChild,
				{ iScope,
					eKind,
					eKind == SIRLangSymbolKind::LangSymbolFunction || eKind == SIRLangSymbolKind::LangSymbolEvent ? SIRLangValueKind::LangValueFunction
																												  : SIRLangValueKind::LangValueOther }
			);
		}
		iChild = sirLangNextChild( pState, iChild );
	}
}

static SIRLangValueKind sirLangCheckType( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || !sirLangEnterNode( pState, iNode ) ) {
		return SIRLangValueKind::LangValueUnknown;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	const uint32_t iStart = node.nStartToken;
	SIRLangValueKind eValue = SIRLangValueKind::LangValueUnknown;
	if ( sirLangEqualToken( pState->pTree, iStart, "[" ) ) {
		eValue = SIRLangValueKind::LangValueOther;
	} else {
		eValue = sirLangPrimitiveType( pState->pTree, iStart );
		if ( eValue == SIRLangValueKind::LangValueUnknown &&
			 ( sirLangGenericTypeName( pState->pTree, iStart ) || sirLangOtherBuiltinType( pState->pTree, iStart ) ) ) {
			eValue = SIRLangValueKind::LangValueOther;
		}
		if ( eValue == SIRLangValueKind::LangValueUnknown ) {
			SIRLangSemanticSymbol *pDeclared = sirLangFindTypeDeclaration( pState, iStart );
			if ( pDeclared != nullptr ) {
				eValue = SIRLangValueKind::LangValueOther;
				sirLangRecordReference( pState, iNode, pDeclared->iDeclarationNode, eValue );
			}
		}
		if ( eValue == SIRLangValueKind::LangValueUnknown && sirLangMatchExternal( pState, iStart, SIRLangSymbolKind::LangSymbolType, &eValue ) ) {
			sirLangRecordReference( pState, iNode, SIR_LANG_INVALID_INDEX, eValue );
		}
	}
	if ( eValue == SIRLangValueKind::LangValueUnknown ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticUnknownType, iNode );
	}
	uint32_t iChild = node.nFirstChild;
	for ( uint32_t nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount; ++nSteps ) {
		if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
			sirLangCheckType( pState, iChild );
		}
		iChild = sirLangNextChild( pState, iChild );
	}
	--pState->nDepth;
	return eValue;
}

static uint64_t sirLangIntegerMaximum( SIRLangValueKind eKind ) noexcept
{
	switch ( eKind ) {
	case SIRLangValueKind::LangValueI8:
		return INT8_MAX;
	case SIRLangValueKind::LangValueU8:
		return UINT8_MAX;
	case SIRLangValueKind::LangValueI16:
		return INT16_MAX;
	case SIRLangValueKind::LangValueU16:
		return UINT16_MAX;
	case SIRLangValueKind::LangValueI32:
		return INT32_MAX;
	case SIRLangValueKind::LangValueU32:
		return UINT32_MAX;
	case SIRLangValueKind::LangValueI64:
		return INT64_MAX;
	case SIRLangValueKind::LangValueU64:
		return UINT64_MAX;
	default:
		return UINT64_MAX;
	}
}

static bool sirLangValidInteger( const uint8_t *pBytes, uint32_t nEnd, uint32_t nBase, SIRLangValueKind eKind ) noexcept
{
	const uint64_t nMaximum = sirLangIntegerMaximum( eKind );
	uint64_t nValue = 0;
	uint32_t iDigit = nBase == 10 ? 0 : 2;
	if ( iDigit >= nEnd ) {
		return false;
	}
	for ( ; iDigit < nEnd; ++iDigit ) {
		const uint8_t c = pBytes[iDigit];
		uint32_t nDigit = UINT32_MAX;
		if ( c >= '0' && c <= '9' ) {
			nDigit = c - '0';
		} else if ( c >= 'a' && c <= 'f' ) {
			nDigit = c - 'a' + 10;
		} else if ( c >= 'A' && c <= 'F' ) {
			nDigit = c - 'A' + 10;
		}
		if ( nDigit >= nBase || nValue > ( nMaximum - nDigit ) / nBase ) {
			return false;
		}
		nValue = nValue * nBase + nDigit;
	}
	return true;
}

static SIRLangValueKind sirLangLiteralType( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const uint32_t iToken = pState->pTree->pNodes[iNode].nStartToken;
	const SIRLangToken& token = pState->pTree->pTokens[iToken];
	if ( token.eKind == SIRLangTokenKind::LangTokenString ) {
		return SIRLangValueKind::LangValueAtom;
	}
	if ( sirLangEqualToken( pState->pTree, iToken, "true" ) || sirLangEqualToken( pState->pTree, iToken, "false" ) ||
		 sirLangEqualToken( pState->pTree, iToken, "ON" ) || sirLangEqualToken( pState->pTree, iToken, "OFF" ) ) {
		return SIRLangValueKind::LangValueBool;
	}
	if ( token.eKind != SIRLangTokenKind::LangTokenNumber ) {
		return SIRLangValueKind::LangValueUnknown;
	}
	const uint8_t *pBytes = pState->pTree->source.pBytes + token.nOffset;
	const uint32_t nBytes = token.nLength;
	uint32_t iSuffix = 0;
	bool bFloat = false;
	const bool bHex = nBytes > 2 && pBytes[0] == '0' && ( pBytes[1] == 'x' || pBytes[1] == 'b' );
	if ( bHex ) {
		iSuffix = 2;
		while ( iSuffix < nBytes ) {
			const uint8_t c = pBytes[iSuffix];
			if ( ( c >= '0' && c <= '9' && ( pBytes[1] == 'x' || c <= '1' ) ) ||
				 ( pBytes[1] == 'x' && ( ( c >= 'a' && c <= 'f' ) || ( c >= 'A' && c <= 'F' ) ) ) ) {
				++iSuffix;
			} else {
				break;
			}
		}
	} else {
		while ( iSuffix < nBytes && pBytes[iSuffix] >= '0' && pBytes[iSuffix] <= '9' ) {
			++iSuffix;
		}
		if ( iSuffix < nBytes && pBytes[iSuffix] == '.' ) {
			bFloat = true;
			++iSuffix;
			while ( iSuffix < nBytes && pBytes[iSuffix] >= '0' && pBytes[iSuffix] <= '9' ) {
				++iSuffix;
			}
		}
		if ( iSuffix < nBytes && ( pBytes[iSuffix] == 'e' || pBytes[iSuffix] == 'E' ) ) {
			uint32_t iPower = iSuffix + 1;
			if ( iPower < nBytes && ( pBytes[iPower] == '+' || pBytes[iPower] == '-' ) ) {
				++iPower;
			}
			if ( iPower < nBytes && pBytes[iPower] >= '0' && pBytes[iPower] <= '9' ) {
				bFloat = true;
				iSuffix = iPower + 1;
				while ( iSuffix < nBytes && pBytes[iSuffix] >= '0' && pBytes[iSuffix] <= '9' ) {
					++iSuffix;
				}
			}
		}
	}
	const uint32_t nBase = bHex ? ( pBytes[1] == 'b' ? 2U : 16U ) : 10U;
	if ( iSuffix == nBytes ) {
		if ( !bFloat && !sirLangValidInteger( pBytes, iSuffix, nBase, SIRLangValueKind::LangValueU64 ) ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iNode );
			return SIRLangValueKind::LangValueUnknown;
		}
		return bFloat ? SIRLangValueKind::LangValueF32 : SIRLangValueKind::LangValueI32;
	}

	static constexpr struct
	{
		const char *pszSuffix;
		SIRLangValueKind eValue;
	} s_szSuffixes[] = { { "i8", SIRLangValueKind::LangValueI8 },
		{ "u8", SIRLangValueKind::LangValueU8 },
		{ "i16", SIRLangValueKind::LangValueI16 },
		{ "u16", SIRLangValueKind::LangValueU16 },
		{ "i32", SIRLangValueKind::LangValueI32 },
		{ "u32", SIRLangValueKind::LangValueU32 },
		{ "i64", SIRLangValueKind::LangValueI64 },
		{ "u64", SIRLangValueKind::LangValueU64 },
		{ "f16", SIRLangValueKind::LangValueF16 },
		{ "f32", SIRLangValueKind::LangValueF32 },
		{ "f64", SIRLangValueKind::LangValueF64 } };

	for ( uint32_t iItem = 0; iItem < sizeof( s_szSuffixes ) / sizeof( s_szSuffixes[0] ); ++iItem ) {
		const size_t nSuffix = strlen( s_szSuffixes[iItem].pszSuffix );
		if ( nBytes - iSuffix == nSuffix && memcmp( pBytes + iSuffix, s_szSuffixes[iItem].pszSuffix, nSuffix ) == 0 ) {
			const SIRLangValueKind eLiteral = s_szSuffixes[iItem].eValue;
			if ( ( bFloat && eLiteral < SIRLangValueKind::LangValueF16 ) ||
				 ( eLiteral < SIRLangValueKind::LangValueF16 && !sirLangValidInteger( pBytes, iSuffix, nBase, eLiteral ) ) ) {
				sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iNode );
				return SIRLangValueKind::LangValueUnknown;
			}
			return eLiteral;
		}
	}
	sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iNode );
	return SIRLangValueKind::LangValueUnknown;
}

// Resolve a bare integral literal against a known scalar storage type. The
// literal's default i32 type does not constrain explicitly typed consumers.
static bool sirLangContextualInteger( const SIRLangSemanticState *pState, uint32_t iNode, SIRLangValueKind eExpected ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || eExpected < SIRLangValueKind::LangValueI8 || eExpected > SIRLangValueKind::LangValueU64 ) {
		return false;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxUnary && node.nStartToken < pState->pTree->nTokenCount ) {
		const SIRLangToken& sign = pState->pTree->pTokens[node.nStartToken];
		const uint8_t *pSign = pState->pTree->source.pBytes + sign.nOffset;
		if ( sign.nLength == 1 && pSign[0] == '+' ) {
			return sirLangContextualInteger( pState, node.nFirstChild, eExpected );
		}
		if ( sign.nLength == 1 && pSign[0] == '-' &&
			 ( eExpected == SIRLangValueKind::LangValueI8 || eExpected == SIRLangValueKind::LangValueI16 || eExpected == SIRLangValueKind::LangValueI32 ||
				 eExpected == SIRLangValueKind::LangValueI64 ) ) {
			uint32_t iChild = node.nFirstChild;
			while ( iChild < pState->pTree->nNodeCount && pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
				iChild = pState->pTree->pNodes[iChild].nFirstChild;
			}
			if ( iChild >= pState->pTree->nNodeCount || pState->pTree->pNodes[iChild].eKind != SIRLangSyntaxKind::LangSyntaxLiteral ) {
				return false;
			}
			const uint32_t iToken = pState->pTree->pNodes[iChild].nStartToken;
			if ( iToken >= pState->pTree->nTokenCount ) {
				return false;
			}
			const SIRLangToken& token = pState->pTree->pTokens[iToken];
			if ( token.eKind != SIRLangTokenKind::LangTokenNumber || token.nLength == 0 ) {
				return false;
			}
			const uint8_t *pData = pState->pTree->source.pBytes + token.nOffset;
			const bool bPrefix = token.nLength > 2 && pData[0] == '0' && ( pData[1] == 'x' || pData[1] == 'b' );
			const uint32_t nBase = bPrefix ? ( pData[1] == 'x' ? 16U : 2U ) : 10U;
			const uint64_t nLimit = sirLangIntegerMaximum( eExpected ) + 1;
			uint64_t nValue = 0;
			if ( !sirLangValidInteger( pData, token.nLength, nBase, SIRLangValueKind::LangValueU64 ) ) {
				return false;
			}
			for ( uint32_t i = bPrefix ? 2 : 0; i < token.nLength; ++i ) {
				const uint8_t c = pData[i];
				const uint32_t nDigit = c <= '9' ? c - '0' : c <= 'F' ? c - 'A' + 10 : c - 'a' + 10;
				if ( nValue > ( nLimit - nDigit ) / nBase ) {
					return false;
				}
				nValue = nValue * nBase + nDigit;
			}
			return true;
		}
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
		return sirLangContextualInteger( pState, node.nFirstChild, eExpected );
	}
	if ( node.eKind != SIRLangSyntaxKind::LangSyntaxLiteral || node.nStartToken >= pState->pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& token = pState->pTree->pTokens[node.nStartToken];
	if ( token.eKind != SIRLangTokenKind::LangTokenNumber || token.nLength == 0 ) {
		return false;
	}
	const uint8_t *pBytes = pState->pTree->source.pBytes + token.nOffset;
	const bool bPrefix = token.nLength > 2 && pBytes[0] == '0' && ( pBytes[1] == 'x' || pBytes[1] == 'b' );
	const uint32_t nBase = !bPrefix ? 10U : pBytes[1] == 'x' ? 16U : 2U;
	return sirLangValidInteger( pBytes, token.nLength, nBase, eExpected );
}

// Bare decimal fractions may adopt a known floating-point destination width.
// A suffix fixes the literal type and must never be reinterpreted.
static bool sirLangContextualFraction( const SIRLangSemanticState *pState, uint32_t iNode, SIRLangValueKind eExpected ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || ( eExpected != SIRLangValueKind::LangValueF32 && eExpected != SIRLangValueKind::LangValueF64 ) ) {
		return false;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxUnary && node.nStartToken < pState->pTree->nTokenCount ) {
		const SIRLangToken& sign = pState->pTree->pTokens[node.nStartToken];
		const uint8_t *pSign = pState->pTree->source.pBytes + sign.nOffset;
		if ( sign.nLength == 1 && ( pSign[0] == '-' || pSign[0] == '+' ) ) {
			return sirLangContextualFraction( pState, node.nFirstChild, eExpected );
		}
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
		return sirLangContextualFraction( pState, node.nFirstChild, eExpected );
	}
	if ( node.eKind != SIRLangSyntaxKind::LangSyntaxLiteral || node.nStartToken >= pState->pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& token = pState->pTree->pTokens[node.nStartToken];
	if ( token.eKind != SIRLangTokenKind::LangTokenNumber || token.nLength == 0 || token.nLength > 96 ) {
		return false;
	}
	const uint8_t *pData = pState->pTree->source.pBytes + token.nOffset;
	bool bFraction = false;
	for ( uint32_t i = 0; i < token.nLength; ++i ) {
		const uint8_t c = pData[i];
		if ( c == '.' || c == 'e' || c == 'E' ) {
			bFraction = true;
		} else if ( ( c < '0' || c > '9' ) && c != '+' && c != '-' ) {
			return false;
		}
	}
	return bFraction;
}

static bool sirLangNumeric( SIRLangValueKind eValue ) noexcept
{
	return eValue >= SIRLangValueKind::LangValueI8 && eValue <= SIRLangValueKind::LangValueF64;
}

static bool sirLangCompatible( SIRLangValueKind eLeft, SIRLangValueKind eRight ) noexcept
{
	return eLeft == SIRLangValueKind::LangValueUnknown || eRight == SIRLangValueKind::LangValueUnknown || eLeft == eRight ||
		   ( eLeft == SIRLangValueKind::LangValueOther && eRight == SIRLangValueKind::LangValueOther );
}

static bool sirLangBuiltinCall( const SIRLangSyntaxTree *pTree, uint32_t iToken ) noexcept
{
	static constexpr const char *s_pszBuiltins[] = { "abs",
		"min",
		"max",
		"clamp",
		"sign",
		"checked_add",
		"checked_sub",
		"checked_mul",
		"saturating_add",
		"saturating_sub",
		"saturating_mul",
		"wrapping_add",
		"wrapping_sub",
		"wrapping_mul",
		"popcount",
		"sqrt",
		"rsqrt",
		"sin",
		"cos",
		"tan",
		"atan2",
		"floor",
		"ceil",
		"round",
		"fma",
		"lerp",
		"smoothstep",
		"dot",
		"cross",
		"length",
		"distance",
		"normalize_checked",
		"len",
		"capacity",
		"contains",
		"is_empty" };
	for ( uint32_t iWord = 0; iWord < sizeof( s_pszBuiltins ) / sizeof( s_pszBuiltins[0] ); ++iWord ) {
		if ( sirLangEqualToken( pTree, iToken, s_pszBuiltins[iWord] ) ) {
			return true;
		}
	}
	return false;
}

static SIRLangValueKind sirLangInferExpression( SIRLangSemanticState *pState, uint32_t iNode ) noexcept;

static SIRLangValueKind sirLangInferName( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const uint32_t iToken = pState->pTree->pNodes[iNode].nStartToken;
	if ( sirLangEqualToken( pState->pTree, iToken, "this" ) && pState->iSchema != SIR_LANG_INVALID_INDEX ) {
		return SIRLangValueKind::LangValueOther;
	}
	SIRLangSemanticSymbol *pSymbol = sirLangFindSymbol( pState, iToken );
	if ( pSymbol != nullptr ) {
		sirLangRecordReference( pState, iNode, pSymbol->iDeclarationNode, pSymbol->eValue );
		return pSymbol->eValue;
	}
	SIRLangValueKind eValue = SIRLangValueKind::LangValueUnknown;
	if ( sirLangMatchExternal( pState, iToken, SIRLangSymbolKind::LangSymbolFunction, &eValue ) ||
		 sirLangMatchExternal( pState, iToken, SIRLangSymbolKind::LangSymbolLocal, &eValue ) || sirLangBuiltinCall( pState->pTree, iToken ) ) {
		sirLangRecordReference( pState, iNode, SIR_LANG_INVALID_INDEX, eValue );
		return eValue;
	}
	sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticUnknownSymbol, iNode );
	return SIRLangValueKind::LangValueUnknown;
}

static SIRLangValueKind sirLangInferMember( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	const uint32_t iChild = node.nFirstChild;
	if ( iChild == SIR_LANG_INVALID_INDEX ) {
		return SIRLangValueKind::LangValueUnknown;
	}
	const SIRLangSyntaxNode& object = pState->pTree->pNodes[iChild];
	if ( object.eKind == SIRLangSyntaxKind::LangSyntaxName && sirLangEqualToken( pState->pTree, object.nStartToken, "this" ) &&
		 pState->iSchema != SIR_LANG_INVALID_INDEX ) {
		const uint32_t iMemberToken = node.nEndToken > 0 ? node.nEndToken - 1 : SIR_LANG_INVALID_INDEX;
		for ( uint32_t iSymbol = 0; iSymbol < pState->pOutput->nSymbolCount; ++iSymbol ) {
			const SIRLangSemanticSymbol& symbol = pState->pOutput->pSymbols[iSymbol];
			if ( symbol.iScopeNode == pState->iSchema && symbol.eKind == SIRLangSymbolKind::LangSymbolField &&
				 sirLangSameTokens( pState->pTree, symbol.iNameToken, iMemberToken ) ) {
				sirLangRecordReference( pState, iNode, symbol.iDeclarationNode, symbol.eValue );
				return symbol.eValue;
			}
		}
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticUnknownField, iNode );
		return SIRLangValueKind::LangValueUnknown;
	}
	// The host binding registry supplies native member signatures in a later
	// integration stage. Unknown external member types remain conservative.
	sirLangInferExpression( pState, iChild );
	return SIRLangValueKind::LangValueUnknown;
}

static SIRLangValueKind sirLangInferBinary( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	const uint32_t iLeft = node.nFirstChild;
	const uint32_t iRight = sirLangNextChild( pState, iLeft );
	SIRLangValueKind eLeft = sirLangInferExpression( pState, iLeft );
	SIRLangValueKind eRight = sirLangInferExpression( pState, iRight );
	if ( eLeft != eRight && sirLangContextualInteger( pState, iRight, eLeft ) ) {
		eRight = eLeft;
	} else if ( eLeft != eRight && sirLangContextualInteger( pState, iLeft, eRight ) ) {
		eLeft = eRight;
	}
	const uint32_t iOperator = iLeft < pState->pTree->nNodeCount ? pState->pTree->pNodes[iLeft].nEndToken : node.nStartToken;
	const bool bLogical = sirLangEqualToken( pState->pTree, iOperator, "and" ) || sirLangEqualToken( pState->pTree, iOperator, "or" ) ||
						  sirLangEqualToken( pState->pTree, iOperator, "xor" );
	const bool bCompare = sirLangEqualToken( pState->pTree, iOperator, "<" ) || sirLangEqualToken( pState->pTree, iOperator, ">" ) ||
						  sirLangEqualToken( pState->pTree, iOperator, "=" ) || sirLangEqualToken( pState->pTree, iOperator, "!" );
	if ( ( sirLangContextualInteger( pState, iLeft, SIRLangValueKind::LangValueU64 ) && !sirLangContextualInteger( pState, iLeft, eRight ) ) ||
		 ( sirLangContextualInteger( pState, iRight, SIRLangValueKind::LangValueU64 ) && !sirLangContextualInteger( pState, iRight, eLeft ) ) ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iNode );
	}
	if ( !sirLangCompatible( eLeft, eRight ) || ( bLogical && eLeft != SIRLangValueKind::LangValueBool && eLeft != SIRLangValueKind::LangValueUnknown ) ||
		 ( bLogical && eRight != SIRLangValueKind::LangValueBool && eRight != SIRLangValueKind::LangValueUnknown ) ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
	}
	if ( bLogical || bCompare ) {
		return SIRLangValueKind::LangValueBool;
	}
	if ( eLeft != SIRLangValueKind::LangValueUnknown && !sirLangNumeric( eLeft ) ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
	}
	return eLeft;
}

static SIRLangValueKind sirLangInferExpression( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( iNode == SIR_LANG_INVALID_INDEX || iNode >= pState->pTree->nNodeCount || !sirLangEnterNode( pState, iNode ) ) {
		return SIRLangValueKind::LangValueUnknown;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	SIRLangValueKind eValue = SIRLangValueKind::LangValueUnknown;
	switch ( node.eKind ) {
	case SIRLangSyntaxKind::LangSyntaxLiteral:
		eValue = sirLangLiteralType( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxName:
		eValue = sirLangInferName( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxMember:
		eValue = sirLangInferMember( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxBinary:
		eValue = sirLangInferBinary( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxUnary:
	case SIRLangSyntaxKind::LangSyntaxGroup:
		eValue = sirLangInferExpression( pState, node.nFirstChild );
		if ( node.eKind == SIRLangSyntaxKind::LangSyntaxUnary && sirLangEqualToken( pState->pTree, node.nStartToken, "not" ) ) {
			if ( eValue != SIRLangValueKind::LangValueUnknown && eValue != SIRLangValueKind::LangValueBool ) {
				sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
			}
			eValue = SIRLangValueKind::LangValueBool;
		}
		break;
	case SIRLangSyntaxKind::LangSyntaxCall: {
		uint32_t iArgument = node.nFirstChild;
		const SIRLangValueKind eCallee = sirLangInferExpression( pState, iArgument );
		if ( eCallee != SIRLangValueKind::LangValueFunction && eCallee != SIRLangValueKind::LangValueUnknown ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
		}
		iArgument = sirLangNextChild( pState, iArgument );
		for ( uint32_t nSteps = 0; iArgument != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount; ++nSteps ) {
			const SIRLangSyntaxNode& argument = pState->pTree->pNodes[iArgument];
			if ( argument.eKind == SIRLangSyntaxKind::LangSyntaxNamedArgument ) {
				sirLangInferExpression( pState, argument.nFirstChild );
			} else {
				sirLangInferExpression( pState, iArgument );
			}
			iArgument = argument.nNextSibling;
		}
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxIndex:
		for ( uint32_t iChild = node.nFirstChild, nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount;
			iChild = sirLangNextChild( pState, iChild ), ++nSteps ) {
			sirLangInferExpression( pState, iChild );
		}
		break;
	default:
		break;
	}
	--pState->nDepth;
	return eValue;
}

static void sirLangCheckDeclarationType( SIRLangSemanticState *pState, uint32_t iNode, SIRLangSemanticSymbol *pSymbol ) noexcept
{
	if ( pSymbol == nullptr ) {
		return;
	}
	uint32_t iChild = sirLangFirstChild( pState, iNode );
	for ( uint32_t nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount; ++nSteps ) {
		if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
			if ( pSymbol->iTypeNode != iChild ) {
				pSymbol->iTypeNode = iChild;
				pSymbol->eValue = sirLangCheckType( pState, iChild );
			}
			return;
		}
		iChild = sirLangNextChild( pState, iChild );
	}
}

// Schema field declarations are registered before any behavior body is
// analyzed, so type ordering in a module does not affect this.Field lookup.
static void sirLangPredeclareFields( SIRLangSemanticState *pState, uint32_t iBlock ) noexcept
{
	for ( uint32_t iChild = sirLangFirstChild( pState, iBlock ), nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount;
		iChild = sirLangNextChild( pState, iChild ), ++nSteps ) {
		const SIRLangSyntaxKind eKind = pState->pTree->pNodes[iChild].eKind;
		if ( eKind == SIRLangSyntaxKind::LangSyntaxField ) {
			SIRLangSemanticSymbol *pSymbol = sirLangDeclare( pState, iChild, { iBlock, SIRLangSymbolKind::LangSymbolField, SIRLangValueKind::LangValueBool } );
			sirLangCheckDeclarationType( pState, iChild, pSymbol );
		} else if ( eKind == SIRLangSyntaxKind::LangSyntaxConditionBank ) {
			for ( uint32_t iFlag = sirLangFirstChild( pState, iChild ), nFlags = 0; iFlag != SIR_LANG_INVALID_INDEX && nFlags < pState->pTree->nNodeCount;
				iFlag = sirLangNextChild( pState, iFlag ), ++nFlags ) {
				if ( pState->pTree->pNodes[iFlag].eKind == SIRLangSyntaxKind::LangSyntaxField ) {
					sirLangDeclare( pState, iFlag, { iBlock, SIRLangSymbolKind::LangSymbolField, SIRLangValueKind::LangValueBool } );
				}
			}
		}
	}
}

static void sirLangPredeclareSchemaFields( SIRLangSemanticState *pState ) noexcept
{
	for ( uint32_t iSchema = sirLangFirstChild( pState, pState->pTree->nRoot ), nSchemas = 0;
		iSchema != SIR_LANG_INVALID_INDEX && nSchemas < pState->pTree->nNodeCount;
		iSchema = sirLangNextChild( pState, iSchema ), ++nSchemas ) {
		if ( pState->pTree->pNodes[iSchema].eKind != SIRLangSyntaxKind::LangSyntaxSchema ) {
			continue;
		}
		for ( uint32_t iBlock = sirLangFirstChild( pState, iSchema ); iBlock != SIR_LANG_INVALID_INDEX; iBlock = sirLangNextChild( pState, iBlock ) ) {
			if ( pState->pTree->pNodes[iBlock].eKind == SIRLangSyntaxKind::LangSyntaxBlock ) {
				sirLangPredeclareFields( pState, iBlock );
			}
		}
	}
}

static void sirLangAnalyzeNode( SIRLangSemanticState *pState, uint32_t iNode ) noexcept;

static void sirLangAnalyzeChildren( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	uint32_t iChild = sirLangFirstChild( pState, iNode );
	for ( uint32_t nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount; ++nSteps ) {
		sirLangAnalyzeNode( pState, iChild );
		iChild = sirLangNextChild( pState, iChild );
	}
}

static void sirLangAnalyzeBlock( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( !sirLangPushScope( pState, iNode ) ) {
		return;
	}
	sirLangPredeclare( pState, iNode );
	sirLangAnalyzeChildren( pState, iNode );
	--pState->nScopeDepth;
}

static void sirLangAnalyzeFunction( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const SIRLangValueKind ePreviousReturn = pState->eReturnType;
	pState->eReturnType = SIRLangValueKind::LangValueVoid;
	if ( !sirLangPushScope( pState, iNode ) ) {
		return;
	}
	uint32_t iChild = sirLangFirstChild( pState, iNode );
	for ( uint32_t nSteps = 0; iChild != SIR_LANG_INVALID_INDEX && nSteps < pState->pTree->nNodeCount; ++nSteps ) {
		const SIRLangSyntaxNode& child = pState->pTree->pNodes[iChild];
		if ( child.eKind == SIRLangSyntaxKind::LangSyntaxParameter ) {
			SIRLangSemanticSymbol *pSymbol =
				sirLangDeclare( pState, iChild, { iNode, SIRLangSymbolKind::LangSymbolParameter, SIRLangValueKind::LangValueUnknown } );
			sirLangCheckDeclarationType( pState, iChild, pSymbol );
		} else if ( child.eKind == SIRLangSyntaxKind::LangSyntaxType ) {
			pState->eReturnType = sirLangCheckType( pState, iChild );
		}
		iChild = child.nNextSibling;
	}
	for ( iChild = sirLangFirstChild( pState, iNode ); iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextChild( pState, iChild ) ) {
		if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxBlock ) {
			sirLangAnalyzeBlock( pState, iChild );
		}
	}
	--pState->nScopeDepth;
	pState->eReturnType = ePreviousReturn;
}

static void sirLangAnalyzeLet( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	if ( pState->nScopeDepth == 1 ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidGlobal, iNode );
	}
	uint32_t iType = SIR_LANG_INVALID_INDEX;
	uint32_t iExpression = SIR_LANG_INVALID_INDEX;
	for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextChild( pState, iChild ) ) {
		if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
			iType = iChild;
		} else {
			iExpression = iChild;
		}
	}
	const SIRLangValueKind eDeclared = iType != SIR_LANG_INVALID_INDEX ? sirLangCheckType( pState, iType ) : SIRLangValueKind::LangValueUnknown;
	const SIRLangValueKind eInferred =
		iExpression != SIR_LANG_INVALID_INDEX ? sirLangInferExpression( pState, iExpression ) : SIRLangValueKind::LangValueUnknown;
	if ( iType != SIR_LANG_INVALID_INDEX && iExpression != SIR_LANG_INVALID_INDEX ) {
		const bool bBareInteger = sirLangContextualInteger( pState, iExpression, SIRLangValueKind::LangValueU64 );
		const bool bFits = sirLangContextualInteger( pState, iExpression, eDeclared ) || sirLangContextualFraction( pState, iExpression, eDeclared );
		if ( bBareInteger && !bFits ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iExpression );
		} else if ( !sirLangCompatible( eDeclared, eInferred ) && !bFits ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
		}
	}
	if ( iType == SIR_LANG_INVALID_INDEX && iExpression != SIR_LANG_INVALID_INDEX && eInferred == SIRLangValueKind::LangValueI32 &&
		 sirLangContextualInteger( pState, iExpression, SIRLangValueKind::LangValueU64 ) &&
		 !sirLangContextualInteger( pState, iExpression, SIRLangValueKind::LangValueI32 ) ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iExpression );
	}
	const uint32_t iScope = pState->szScopes[pState->nScopeDepth - 1];
	SIRLangSemanticSymbol *pSymbol =
		sirLangDeclare( pState, iNode, { iScope, SIRLangSymbolKind::LangSymbolLocal, iType == SIR_LANG_INVALID_INDEX ? eInferred : eDeclared } );
	if ( pSymbol != nullptr ) {
		pSymbol->iTypeNode = iType;
	}
}

static void sirLangAnalyzeAssignment( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	const uint32_t iLeft = sirLangFirstChild( pState, iNode );
	const uint32_t iRight = sirLangNextChild( pState, iLeft );
	if ( iRight == SIR_LANG_INVALID_INDEX ) {
		return;
	}
	const SIRLangSyntaxKind eLeftNode = pState->pTree->pNodes[iLeft].eKind;
	if ( eLeftNode != SIRLangSyntaxKind::LangSyntaxName && eLeftNode != SIRLangSyntaxKind::LangSyntaxMember &&
		 eLeftNode != SIRLangSyntaxKind::LangSyntaxIndex ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidAssignment, iNode );
	}
	const SIRLangValueKind eLeft = sirLangInferExpression( pState, iLeft );
	const SIRLangValueKind eRight = sirLangInferExpression( pState, iRight );
	if ( sirLangContextualInteger( pState, iRight, SIRLangValueKind::LangValueU64 ) && !sirLangContextualInteger( pState, iRight, eLeft ) ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iRight );
	} else if ( !sirLangCompatible( eLeft, eRight ) && !sirLangContextualInteger( pState, iRight, eLeft ) ) {
		sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
	}
}

static void sirLangAnalyzeNode( SIRLangSemanticState *pState, uint32_t iNode ) noexcept
{
	if ( pState->pOutput->bTruncated || iNode >= pState->pTree->nNodeCount || !sirLangEnterNode( pState, iNode ) ) {
		return;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	switch ( node.eKind ) {
	case SIRLangSyntaxKind::LangSyntaxBlock:
		sirLangAnalyzeBlock( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxFunction:
	case SIRLangSyntaxKind::LangSyntaxEvent:
		sirLangAnalyzeFunction( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxSchema:
	case SIRLangSyntaxKind::LangSyntaxRecord:
	case SIRLangSyntaxKind::LangSyntaxInterface:
	case SIRLangSyntaxKind::LangSyntaxEnum:
	case SIRLangSyntaxKind::LangSyntaxClass:
	case SIRLangSyntaxKind::LangSyntaxBehavior: {
		const uint32_t iPreviousSchema = pState->iSchema;
		if ( node.eKind == SIRLangSyntaxKind::LangSyntaxBehavior || node.eKind == SIRLangSyntaxKind::LangSyntaxClass ) {
			for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextChild( pState, iChild ) ) {
				if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
					sirLangCheckType( pState, iChild );
					const uint32_t iNameToken = pState->pTree->pNodes[iChild].nStartToken;
					SIRLangSemanticSymbol *pSchema = sirLangFindTypeDeclaration( pState, iNameToken );
					pState->iSchema = SIR_LANG_INVALID_INDEX;
					if ( pSchema != nullptr && pState->pTree->pNodes[pSchema->iDeclarationNode].eKind == SIRLangSyntaxKind::LangSyntaxSchema ) {
						for ( uint32_t iFieldBlock = sirLangFirstChild( pState, pSchema->iDeclarationNode ); iFieldBlock != SIR_LANG_INVALID_INDEX;
							iFieldBlock = sirLangNextChild( pState, iFieldBlock ) ) {
							if ( pState->pTree->pNodes[iFieldBlock].eKind == SIRLangSyntaxKind::LangSyntaxBlock ) {
								pState->iSchema = iFieldBlock;
								break;
							}
						}
					}
				}
			}
		}
		for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextChild( pState, iChild ) ) {
			if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxBlock ) {
				sirLangAnalyzeBlock( pState, iChild );
			}
		}
		pState->iSchema = iPreviousSchema;
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxConditionBank:
		for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextChild( pState, iChild ) ) {
			if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
				sirLangCheckType( pState, iChild );
			} else if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxField ) {
				sirLangDeclare(
					pState, iChild, { pState->szScopes[pState->nScopeDepth - 1], SIRLangSymbolKind::LangSymbolField, SIRLangValueKind::LangValueBool }
				);
			}
		}
		break;
	case SIRLangSyntaxKind::LangSyntaxField: {
		const uint32_t iScope = pState->szScopes[pState->nScopeDepth - 1];
		SIRLangSemanticSymbol *pSymbol = sirLangDeclare( pState, iNode, { iScope, SIRLangSymbolKind::LangSymbolField, SIRLangValueKind::LangValueBool } );
		sirLangCheckDeclarationType( pState, iNode, pSymbol );
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxLet:
		sirLangAnalyzeLet( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxAssignment:
		sirLangAnalyzeAssignment( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxReturn: {
		const uint32_t iChild = node.nFirstChild;
		const SIRLangValueKind eActual = iChild != SIR_LANG_INVALID_INDEX ? sirLangInferExpression( pState, iChild ) : SIRLangValueKind::LangValueVoid;
		const bool bBareInteger = sirLangContextualInteger( pState, iChild, SIRLangValueKind::LangValueU64 );
		const bool bFits = sirLangContextualInteger( pState, iChild, pState->eReturnType ) || sirLangContextualFraction( pState, iChild, pState->eReturnType );
		if ( bBareInteger && !bFits ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iChild );
		} else if ( !sirLangCompatible( pState->eReturnType, eActual ) && !bFits ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidReturn, iNode );
		}
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxWhen:
	case SIRLangSyntaxKind::LangSyntaxFor:
	case SIRLangSyntaxKind::LangSyntaxMutate: {
		const bool bLoop = node.eKind == SIRLangSyntaxKind::LangSyntaxFor;
		if ( bLoop && !sirLangPushScope( pState, iNode ) ) {
			break;
		}
		if ( bLoop ) {
			sirLangDeclare( pState, iNode, { iNode, SIRLangSymbolKind::LangSymbolLocal, SIRLangValueKind::LangValueUnknown } );
		}
		const uint32_t iChild = node.nFirstChild;
		const SIRLangValueKind eCondition = sirLangInferExpression( pState, iChild );
		if ( node.eKind == SIRLangSyntaxKind::LangSyntaxWhen && eCondition != SIRLangValueKind::LangValueBool &&
			 eCondition != SIRLangValueKind::LangValueUnknown ) {
			sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iNode );
		}
		for ( uint32_t iOther = sirLangNextChild( pState, iChild ); iOther != SIR_LANG_INVALID_INDEX; iOther = sirLangNextChild( pState, iOther ) ) {
			sirLangAnalyzeNode( pState, iOther );
		}
		if ( bLoop ) {
			--pState->nScopeDepth;
		}
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxOtherwise:
		sirLangAnalyzeChildren( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxSwitch: {
		const uint32_t iSelector = node.nFirstChild;
		const SIRLangValueKind eSelector = sirLangInferExpression( pState, iSelector );
		for ( uint32_t iCase = sirLangNextChild( pState, iSelector ); iCase != SIR_LANG_INVALID_INDEX; iCase = sirLangNextChild( pState, iCase ) ) {
			const SIRLangSyntaxNode& branch = pState->pTree->pNodes[iCase];
			uint32_t iBlock = branch.nFirstChild;
			if ( branch.eKind == SIRLangSyntaxKind::LangSyntaxCase ) {
				const SIRLangValueKind eValue = sirLangInferExpression( pState, iBlock );
				const bool bBareInteger = sirLangContextualInteger( pState, iBlock, SIRLangValueKind::LangValueU64 );
				const bool bFits = sirLangContextualInteger( pState, iBlock, eSelector );
				if ( bBareInteger && !bFits ) {
					sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticInvalidLiteral, iBlock );
				} else if ( !sirLangCompatible( eSelector, eValue ) && !bFits ) {
					sirLangSemanticReport( pState, SIRLangSemanticError::LangSemanticTypeMismatch, iCase );
				}
				iBlock = sirLangNextChild( pState, iBlock );
			}
			if ( iBlock != SIR_LANG_INVALID_INDEX ) {
				sirLangAnalyzeNode( pState, iBlock );
			}
		}
		break;
	} break;
	case SIRLangSyntaxKind::LangSyntaxExpressionStatement:
	case SIRLangSyntaxKind::LangSyntaxEmit:
	case SIRLangSyntaxKind::LangSyntaxAfter:
	case SIRLangSyntaxKind::LangSyntaxSpawn:
	case SIRLangSyntaxKind::LangSyntaxDestroy:
	case SIRLangSyntaxKind::LangSyntaxTransition:
		for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextChild( pState, iChild ) ) {
			sirLangInferExpression( pState, iChild );
		}
		break;
	default:
		break;
	}
	--pState->nDepth;
}

static bool sirLangValidChildChains( const SIRLangSyntaxTree *pTree ) noexcept
{
	for ( uint32_t iParent = 0; iParent < pTree->nNodeCount; ++iParent ) {
		const SIRLangSyntaxNode& parent = pTree->pNodes[iParent];
		if ( ( parent.nFirstChild == SIR_LANG_INVALID_INDEX ) != ( parent.nLastChild == SIR_LANG_INVALID_INDEX ) ) {
			return false;
		}
		uint32_t iChild = parent.nFirstChild;
		uint32_t iLast = SIR_LANG_INVALID_INDEX;
		uint32_t nVisited = 0;
		while ( iChild != SIR_LANG_INVALID_INDEX && nVisited < pTree->nNodeCount ) {
			if ( iChild >= pTree->nNodeCount || iChild == iParent ) {
				return false;
			}
			iLast = iChild;
			iChild = pTree->pNodes[iChild].nNextSibling;
			++nVisited;
		}
		if ( iChild != SIR_LANG_INVALID_INDEX || iLast != parent.nLastChild ) {
			return false;
		}
	}
	return true;
}

SIRLangSemanticError SIRLangAnalyze( const SIRLangSyntaxTree *pTree, SIRLangSemanticOutput *pOutput ) noexcept
{
	if ( pTree == nullptr || pOutput == nullptr || pTree->pTokens == nullptr || pTree->pNodes == nullptr || pTree->nTokenCount == 0 || pTree->nNodeCount == 0 ||
		 pTree->nRoot >= pTree->nNodeCount || ( pTree->source.nBytes > 0 && pTree->source.pBytes == nullptr ) || pTree->pDiagnostics == nullptr ||
		 pTree->nDiagnosticCount != 0 || pTree->bTruncated || pOutput->pSymbols == nullptr || pOutput->nSymbolCapacity == 0 ||
		 pOutput->pDiagnostics == nullptr || pOutput->nDiagnosticCapacity == 0 || pOutput->pReferences == nullptr || pOutput->nReferenceCapacity == 0 ||
		 ( pOutput->nExternalCount > 0 && pOutput->pExternals == nullptr ) ) {
		return SIRLangSemanticError::LangSemanticInvalidInput;
	}
	pOutput->nSymbolCount = 0;
	pOutput->nDiagnosticCount = 0;
	pOutput->nResolvedReferences = 0;
	pOutput->nReferenceCount = 0;
	pOutput->bTruncated = false;
	for ( uint32_t iToken = 0; iToken < pTree->nTokenCount; ++iToken ) {
		const SIRLangToken& token = pTree->pTokens[iToken];
		if ( token.nOffset > pTree->source.nBytes || token.nLength > pTree->source.nBytes - token.nOffset || token.eKind == SIRLangTokenKind::LangTokenError ) {
			return SIRLangSemanticError::LangSemanticInvalidTree;
		}
	}
	for ( uint32_t iNode = 0; iNode < pTree->nNodeCount; ++iNode ) {
		const SIRLangSyntaxNode& node = pTree->pNodes[iNode];
		if ( node.nStartToken > node.nEndToken || node.nEndToken > pTree->nTokenCount ||
			 ( node.nFirstChild != SIR_LANG_INVALID_INDEX && node.nFirstChild >= pTree->nNodeCount ) ||
			 ( node.nNextSibling != SIR_LANG_INVALID_INDEX && node.nNextSibling >= pTree->nNodeCount ) ) {
			return SIRLangSemanticError::LangSemanticInvalidTree;
		}
	}
	if ( pTree->pNodes[pTree->nRoot].eKind != SIRLangSyntaxKind::LangSyntaxModule || !sirLangValidChildChains( pTree ) ) {
		return SIRLangSemanticError::LangSemanticInvalidTree;
	}
	SIRLangSemanticState state{};
	state.pTree = pTree;
	state.pOutput = pOutput;
	state.eFirstError = SIRLangSemanticError::LangSemanticOk;
	state.eReturnType = SIRLangValueKind::LangValueVoid;
	state.iSchema = SIR_LANG_INVALID_INDEX;
	if ( !sirLangPushScope( &state, pTree->nRoot ) ) {
		return state.eFirstError;
	}
	sirLangPredeclare( &state, pTree->nRoot );
	sirLangPredeclareSchemaFields( &state );
	sirLangAnalyzeChildren( &state, pTree->nRoot );
	return state.eFirstError;
}
