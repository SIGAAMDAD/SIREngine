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

#include <Scripting/Language/SIRLangSignatures.h>
#include <string.h>

struct SIRLangSignatureState
{
	const SIRLangSyntaxTree *pTree;
	const SIRLangSemanticOutput *pSemantic;
	SIRLangSignatureOutput *pOutput;
	SIRLangSignatureError eFirstError;
	uint32_t nDepth;
};

static SIRLangTypeIdentity sirLangUnknownType( void ) noexcept
{
	return { 0, SIR_LANG_INVALID_INDEX, SIRLangValueKind::LangValueUnknown };
}

static SIRLangTypeIdentity sirLangScalarType( SIRLangValueKind eValue ) noexcept
{
	return { static_cast<uint64_t>( eValue ) + 1U, SIR_LANG_INVALID_INDEX, eValue };
}

static uint32_t sirLangNextNode( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	return iNode < pState->pTree->nNodeCount ? pState->pTree->pNodes[iNode].nNextSibling : SIR_LANG_INVALID_INDEX;
}

static uint32_t sirLangFirstNode( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	return iNode < pState->pTree->nNodeCount ? pState->pTree->pNodes[iNode].nFirstChild : SIR_LANG_INVALID_INDEX;
}

static bool sirLangTextIs( const SIRLangSignatureState *pState, uint32_t iToken, const char *pszText ) noexcept
{
	if ( pszText == nullptr || iToken >= pState->pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& token = pState->pTree->pTokens[iToken];
	const size_t nLength = strlen( pszText );
	return token.nLength == nLength && memcmp( pState->pTree->source.pBytes + token.nOffset, pszText, nLength ) == 0;
}

static bool sirLangTokensEqual( const SIRLangSignatureState *pState, uint32_t iLeft, uint32_t iRight ) noexcept
{
	if ( iLeft >= pState->pTree->nTokenCount || iRight >= pState->pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& left = pState->pTree->pTokens[iLeft];
	const SIRLangToken& right = pState->pTree->pTokens[iRight];
	return left.nLength == right.nLength &&
		   memcmp( pState->pTree->source.pBytes + left.nOffset, pState->pTree->source.pBytes + right.nOffset, left.nLength ) == 0;
}

static uint64_t sirLangMix( uint64_t nHash, uint8_t iByte ) noexcept
{
	return ( nHash ^ iByte ) * UINT64_C( 1099511628211 );
}

static uint64_t sirLangHashType( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	uint64_t nHash = UINT64_C( 14695981039346656037 );
	for ( uint32_t iToken = node.nStartToken; iToken < node.nEndToken; ++iToken ) {
		const SIRLangToken& token = pState->pTree->pTokens[iToken];
		if ( token.eKind == SIRLangTokenKind::LangTokenNewline ) {
			continue;
		}
		nHash = sirLangMix( nHash, 0xff );
		const uint8_t *pData = pState->pTree->source.pBytes + token.nOffset;
		for ( uint32_t iByte = 0; iByte < token.nLength; ++iByte ) {
			nHash = sirLangMix( nHash, pData[iByte] );
		}
	}
	return nHash;
}

static SIRLangTypeIdentity sirLangTypeNode( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || pState->pTree->pNodes[iNode].eKind != SIRLangSyntaxKind::LangSyntaxType ) {
		return sirLangUnknownType();
	}
	const uint32_t iToken = pState->pTree->pNodes[iNode].nStartToken;
	for ( uint32_t iSymbol = 0; iSymbol < pState->pSemantic->nSymbolCount; ++iSymbol ) {
		const SIRLangSemanticSymbol& symbol = pState->pSemantic->pSymbols[iSymbol];
		if ( symbol.iTypeNode == iNode ) {
			if ( symbol.eValue == SIRLangValueKind::LangValueOther ) {
				return { sirLangHashType( pState, iNode ), iNode, SIRLangValueKind::LangValueOther };
			}
			return sirLangScalarType( symbol.eValue );
		}
	}

	static constexpr struct
	{
		const char *pszText;
		SIRLangValueKind eValue;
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

	for ( uint32_t iItem = 0; iItem < sizeof( s_szTypes ) / sizeof( s_szTypes[0] ); ++iItem ) {
		if ( sirLangTextIs( pState, iToken, s_szTypes[iItem].pszText ) ) {
			return sirLangScalarType( s_szTypes[iItem].eValue );
		}
	}
	return { sirLangHashType( pState, iNode ), iNode, SIRLangValueKind::LangValueOther };
}

static bool sirLangTypeEqual( const SIRLangSignatureState *pState, SIRLangTypeIdentity left, SIRLangTypeIdentity right ) noexcept
{
	if ( left.eValue == SIRLangValueKind::LangValueUnknown || right.eValue == SIRLangValueKind::LangValueUnknown ) {
		return false;
	}
	if ( left.eValue != right.eValue || left.nFingerprint != right.nFingerprint ) {
		return false;
	}
	if ( left.eValue != SIRLangValueKind::LangValueOther ) {
		return true;
	}
	if ( left.iTypeNode == right.iTypeNode ) {
		return true;
	}
	if ( left.iTypeNode >= pState->pTree->nNodeCount || right.iTypeNode >= pState->pTree->nNodeCount ) {
		return false;
	}
	const SIRLangSyntaxNode& a = pState->pTree->pNodes[left.iTypeNode];
	const SIRLangSyntaxNode& b = pState->pTree->pNodes[right.iTypeNode];
	if ( a.nEndToken - a.nStartToken != b.nEndToken - b.nStartToken ) {
		return false;
	}
	for ( uint32_t iToken = 0; iToken < a.nEndToken - a.nStartToken; ++iToken ) {
		if ( !sirLangTokensEqual( pState, a.nStartToken + iToken, b.nStartToken + iToken ) ) {
			return false;
		}
	}
	return true;
}

static void sirLangSignatureReport( SIRLangSignatureState *pState, SIRLangSignatureError eError, uint32_t iNode ) noexcept
{
	if ( pState->eFirstError == SIRLangSignatureError::LangSignatureOk ) {
		pState->eFirstError = eError;
	}
	if ( pState->pOutput->nDiagnosticCount >= pState->pOutput->nDiagnosticCapacity ) {
		pState->pOutput->bTruncated = true;
		pState->eFirstError = SIRLangSignatureError::LangSignatureCapacity;
		return;
	}
	uint32_t iToken = 0;
	if ( iNode < pState->pTree->nNodeCount ) {
		iToken = pState->pTree->pNodes[iNode].nStartToken;
	}
	const SIRLangToken& token = pState->pTree->pTokens[iToken];
	pState->pOutput->pDiagnostics[pState->pOutput->nDiagnosticCount++] = { eError, iNode, token.nOffset, token.nLine, token.nColumn };
}

static const SIRLangSemanticSymbol *sirLangSymbolAt( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	for ( uint32_t iSymbol = 0; iSymbol < pState->pSemantic->nSymbolCount; ++iSymbol ) {
		const SIRLangSemanticSymbol& symbol = pState->pSemantic->pSymbols[iSymbol];
		if ( symbol.iDeclarationNode == iNode ) {
			return &symbol;
		}
	}
	return nullptr;
}

static const SIRLangResolvedReference *sirLangReferenceAt( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	for ( uint32_t iRef = 0; iRef < pState->pSemantic->nReferenceCount; ++iRef ) {
		if ( pState->pSemantic->pReferences[iRef].iUseNode == iNode ) {
			return &pState->pSemantic->pReferences[iRef];
		}
	}
	return nullptr;
}

static bool sirLangRegisterSignature( SIRLangSignatureState *pState, const SIRLangSemanticSymbol& symbol ) noexcept
{
	if ( pState->pOutput->nFunctionCount == pState->pOutput->nFunctionCapacity ) {
		pState->pOutput->bTruncated = true;
		pState->eFirstError = SIRLangSignatureError::LangSignatureCapacity;
		return false;
	}
	const uint32_t iFunction = symbol.iDeclarationNode;
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iFunction];
	SIRLangFunctionSignature signature{};
	signature.iDeclarationNode = iFunction;
	signature.iNameToken = symbol.iNameToken;
	signature.iFirstParameter = pState->pOutput->nParameterCount;
	signature.result = sirLangScalarType( SIRLangValueKind::LangValueVoid );
	for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextNode( pState, iChild ) ) {
		const SIRLangSyntaxNode& child = pState->pTree->pNodes[iChild];
		if ( child.eKind == SIRLangSyntaxKind::LangSyntaxType ) {
			signature.result = sirLangTypeNode( pState, iChild );
			continue;
		}
		if ( child.eKind != SIRLangSyntaxKind::LangSyntaxParameter ) {
			continue;
		}
		if ( signature.nParameterCount >= 32 ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureInvalidSignature, iFunction );
			return false;
		}
		const SIRLangSemanticSymbol *pSymbol = sirLangSymbolAt( pState, iChild );
		if ( pSymbol == nullptr || pSymbol->iTypeNode == SIR_LANG_INVALID_INDEX || pState->pOutput->nParameterCount >= pState->pOutput->nParameterCapacity ) {
			pState->pOutput->bTruncated = pState->pOutput->nParameterCount >= pState->pOutput->nParameterCapacity;
			sirLangSignatureReport(
				pState,
				pState->pOutput->bTruncated ? SIRLangSignatureError::LangSignatureCapacity : SIRLangSignatureError::LangSignatureInvalidSignature,
				iChild
			);
			return false;
		}
		SIRLangSignatureParameter& parameter = pState->pOutput->pParameters[pState->pOutput->nParameterCount++];
		parameter = { iChild, pSymbol->iNameToken, sirLangTypeNode( pState, pSymbol->iTypeNode ) };
		if ( parameter.type.eValue == SIRLangValueKind::LangValueUnknown ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureInvalidSignature, iChild );
			return false;
		}
		++signature.nParameterCount;
	}
	uint64_t nHash = UINT64_C( 14695981039346656037 );
	for ( uint32_t iToken = 0; iToken < pState->pTree->pTokens[signature.iNameToken].nLength; ++iToken ) {
		const SIRLangToken& name = pState->pTree->pTokens[signature.iNameToken];
		nHash = sirLangMix( nHash, pState->pTree->source.pBytes[name.nOffset + iToken] );
	}
	for ( uint32_t iParam = 0; iParam < signature.nParameterCount; ++iParam ) {
		const SIRLangSignatureParameter& param = pState->pOutput->pParameters[signature.iFirstParameter + iParam];
		const uint64_t nType = param.type.nFingerprint;
		for ( uint32_t iByte = 0; iByte < 8; ++iByte ) {
			nHash = sirLangMix( nHash, static_cast<uint8_t>( nType >> ( iByte * 8 ) ) );
		}
		const SIRLangToken& name = pState->pTree->pTokens[param.iNameToken];
		for ( uint32_t iByte = 0; iByte < name.nLength; ++iByte ) {
			nHash = sirLangMix( nHash, pState->pTree->source.pBytes[name.nOffset + iByte] );
		}
		nHash = sirLangMix( nHash, 0xff );
	}
	for ( uint32_t iByte = 0; iByte < 8; ++iByte ) {
		nHash = sirLangMix( nHash, static_cast<uint8_t>( signature.result.nFingerprint >> ( iByte * 8 ) ) );
	}
	signature.nFingerprint = nHash;
	pState->pOutput->pFunctions[pState->pOutput->nFunctionCount++] = signature;
	return true;
}

static bool sirLangEnter( SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	if ( pState->nDepth >= 128 ) {
		sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureDepthLimit, iNode );
		return false;
	}
	++pState->nDepth;
	return true;
}

static SIRLangTypeIdentity sirLangInfer( SIRLangSignatureState *pState, uint32_t iNode ) noexcept;

static SIRLangTypeIdentity sirLangLiteral( const SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	const uint32_t iToken = pState->pTree->pNodes[iNode].nStartToken;
	const SIRLangToken& token = pState->pTree->pTokens[iToken];
	if ( token.eKind == SIRLangTokenKind::LangTokenString ) {
		return sirLangScalarType( SIRLangValueKind::LangValueAtom );
	}
	if ( sirLangTextIs( pState, iToken, "true" ) || sirLangTextIs( pState, iToken, "false" ) || sirLangTextIs( pState, iToken, "ON" ) ||
		 sirLangTextIs( pState, iToken, "OFF" ) ) {
		return sirLangScalarType( SIRLangValueKind::LangValueBool );
	}

	static constexpr struct
	{
		const char *pszSuffix;
		SIRLangValueKind eKind;
	} s_szNumeric[] = { { "u8", SIRLangValueKind::LangValueU8 },
		{ "i8", SIRLangValueKind::LangValueI8 },
		{ "u16", SIRLangValueKind::LangValueU16 },
		{ "i16", SIRLangValueKind::LangValueI16 },
		{ "u32", SIRLangValueKind::LangValueU32 },
		{ "i32", SIRLangValueKind::LangValueI32 },
		{ "u64", SIRLangValueKind::LangValueU64 },
		{ "i64", SIRLangValueKind::LangValueI64 },
		{ "f16", SIRLangValueKind::LangValueF16 },
		{ "f32", SIRLangValueKind::LangValueF32 },
		{ "f64", SIRLangValueKind::LangValueF64 } };

	const uint8_t *pData = pState->pTree->source.pBytes + token.nOffset;
	for ( uint32_t iType = 0; iType < sizeof( s_szNumeric ) / sizeof( s_szNumeric[0] ); ++iType ) {
		const size_t nLength = strlen( s_szNumeric[iType].pszSuffix );
		if ( token.nLength >= nLength && memcmp( pData + token.nLength - nLength, s_szNumeric[iType].pszSuffix, nLength ) == 0 ) {
			return sirLangScalarType( s_szNumeric[iType].eKind );
		}
	}
	const bool bBasePrefixed = token.nLength >= 2 && pData[0] == '0' && ( pData[1] == 'x' || pData[1] == 'b' );
	if ( !bBasePrefixed ) {
		for ( uint32_t iByte = 0; iByte < token.nLength; ++iByte ) {
			if ( pData[iByte] == '.' || pData[iByte] == 'e' || pData[iByte] == 'E' ) {
				return sirLangScalarType( SIRLangValueKind::LangValueF32 );
			}
		}
	}
	return sirLangScalarType( SIRLangValueKind::LangValueI32 );
}

// A literal without a width suffix is a compile-time value. Retyping is
// limited to the locally expected integral type; never perform implicit casts
// on named values or explicitly suffixed literals.
static bool sirLangRetypeIntegralLiteral( SIRLangSignatureState *pState, uint32_t iNode, SIRLangTypeIdentity expected, bool bApply = true ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || expected.eValue < SIRLangValueKind::LangValueI8 || expected.eValue > SIRLangValueKind::LangValueU64 ) {
		return false;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	bool bNegative = false;
	uint32_t iLiteral = iNode;
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxUnary && node.nStartToken < pState->pTree->nTokenCount ) {
		const SIRLangToken& sign = pState->pTree->pTokens[node.nStartToken];
		const uint8_t *pSign = pState->pTree->source.pBytes + sign.nOffset;
		if ( sign.nLength != 1 || ( pSign[0] != '-' && pSign[0] != '+' ) ) {
			return false;
		}
		bNegative = pSign[0] == '-';
		if ( bNegative && expected.eValue != SIRLangValueKind::LangValueI8 && expected.eValue != SIRLangValueKind::LangValueI16 &&
			 expected.eValue != SIRLangValueKind::LangValueI32 && expected.eValue != SIRLangValueKind::LangValueI64 ) {
			return false;
		}
		iLiteral = node.nFirstChild;
		while ( iLiteral < pState->pTree->nNodeCount && pState->pTree->pNodes[iLiteral].eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
			iLiteral = pState->pTree->pNodes[iLiteral].nFirstChild;
		}
		if ( iLiteral >= pState->pTree->nNodeCount ) {
			return false;
		}
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
		if ( sirLangRetypeIntegralLiteral( pState, node.nFirstChild, expected, bApply ) ) {
			if ( bApply ) {
				pState->pOutput->pNodeTypes[iNode] = expected;
			}
			return true;
		}
		return false;
	}
	const SIRLangSyntaxNode& literal = pState->pTree->pNodes[iLiteral];
	if ( literal.eKind != SIRLangSyntaxKind::LangSyntaxLiteral || literal.nStartToken >= pState->pTree->nTokenCount ) {
		return false;
	}
	const SIRLangToken& token = pState->pTree->pTokens[literal.nStartToken];
	if ( token.eKind != SIRLangTokenKind::LangTokenNumber || token.nLength == 0 ) {
		return false;
	}
	const uint8_t *pData = pState->pTree->source.pBytes + token.nOffset;
	const bool bPrefixed = token.nLength > 2 && pData[0] == '0' && ( pData[1] == 'x' || pData[1] == 'b' );
	const uint32_t nBase = bPrefixed ? ( pData[1] == 'x' ? 16U : 2U ) : 10U;
	uint32_t iDigit = bPrefixed ? 2 : 0;
	uint64_t nValue = 0;
	if ( iDigit == token.nLength ) {
		return false;
	}
	for ( ; iDigit < token.nLength; ++iDigit ) {
		const uint8_t nByte = pData[iDigit];
		uint32_t nDigit = UINT32_MAX;
		if ( nByte >= '0' && nByte <= '9' ) {
			nDigit = nByte - '0';
		} else if ( nByte >= 'a' && nByte <= 'f' ) {
			nDigit = nByte - 'a' + 10;
		} else if ( nByte >= 'A' && nByte <= 'F' ) {
			nDigit = nByte - 'A' + 10;
		}
		if ( nDigit >= nBase || nValue > ( UINT64_MAX - nDigit ) / nBase ) {
			return false;
		}
		nValue = nValue * nBase + nDigit;
	}
	uint64_t nMaximum = UINT64_MAX;
	switch ( expected.eValue ) {
	case SIRLangValueKind::LangValueI8:
		nMaximum = INT8_MAX;
		break;
	case SIRLangValueKind::LangValueU8:
		nMaximum = UINT8_MAX;
		break;
	case SIRLangValueKind::LangValueI16:
		nMaximum = INT16_MAX;
		break;
	case SIRLangValueKind::LangValueU16:
		nMaximum = UINT16_MAX;
		break;
	case SIRLangValueKind::LangValueI32:
		nMaximum = INT32_MAX;
		break;
	case SIRLangValueKind::LangValueU32:
		nMaximum = UINT32_MAX;
		break;
	case SIRLangValueKind::LangValueI64:
		nMaximum = INT64_MAX;
		break;
	case SIRLangValueKind::LangValueU64:
		break;
	default:
		return false;
	}
	if ( bNegative ) {
		++nMaximum;
	}
	if ( nValue > nMaximum ) {
		return false;
	}
	if ( bApply ) {
		pState->pOutput->pNodeTypes[iNode] = expected;
		pState->pOutput->pNodeTypes[iLiteral] = expected;
	}
	return true;
}

static bool sirLangRetypeFraction( SIRLangSignatureState *pState, uint32_t iNode, SIRLangTypeIdentity expected ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || ( expected.eValue != SIRLangValueKind::LangValueF32 && expected.eValue != SIRLangValueKind::LangValueF64 ) ) {
		return false;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxUnary && node.nStartToken < pState->pTree->nTokenCount ) {
		const SIRLangToken& sign = pState->pTree->pTokens[node.nStartToken];
		const uint8_t *pSign = pState->pTree->source.pBytes + sign.nOffset;
		if ( sign.nLength == 1 && ( pSign[0] == '-' || pSign[0] == '+' ) ) {
			if ( sirLangRetypeFraction( pState, node.nFirstChild, expected ) ) {
				pState->pOutput->pNodeTypes[iNode] = expected;
				return true;
			}
			return false;
		}
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxGroup ) {
		if ( sirLangRetypeFraction( pState, node.nFirstChild, expected ) ) {
			pState->pOutput->pNodeTypes[iNode] = expected;
			return true;
		}
		return false;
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
	if ( !bFraction ) {
		return false;
	}
	pState->pOutput->pNodeTypes[iNode] = expected;
	return true;
}

static const SIRLangFunctionSignature *sirLangFindFunction( const SIRLangSignatureState *pState, uint32_t iDeclaration ) noexcept
{
	for ( uint32_t iFunction = 0; iFunction < pState->pOutput->nFunctionCount; ++iFunction ) {
		const SIRLangFunctionSignature& function = pState->pOutput->pFunctions[iFunction];
		if ( function.iDeclarationNode == iDeclaration ) {
			return &function;
		}
	}
	return nullptr;
}

static const SIRLangExternalSignature *sirLangFindExternal( const SIRLangSignatureState *pState, uint32_t iToken ) noexcept
{
	for ( uint32_t iExtern = 0; iExtern < pState->pOutput->nExternalCount; ++iExtern ) {
		if ( sirLangTextIs( pState, iToken, pState->pOutput->pExternals[iExtern].pszName ) ) {
			return &pState->pOutput->pExternals[iExtern];
		}
	}
	return nullptr;
}

static uint32_t sirLangMatchParameter( const SIRLangSignatureState *pState, const SIRLangFunctionSignature *pFunction, uint32_t iName ) noexcept
{
	for ( uint32_t iParam = 0; iParam < pFunction->nParameterCount; ++iParam ) {
		if ( sirLangTokensEqual( pState, iName, pState->pOutput->pParameters[pFunction->iFirstParameter + iParam].iNameToken ) ) {
			return iParam;
		}
	}
	return SIR_LANG_INVALID_INDEX;
}

static uint32_t sirLangMatchExternalParameter( const SIRLangSignatureState *pState, const SIRLangExternalSignature *pFunction, uint32_t iName ) noexcept
{
	for ( uint32_t iParam = 0; iParam < pFunction->nParameterCount; ++iParam ) {
		if ( sirLangTextIs( pState, iName, pFunction->ppszParameterNames[iParam] ) ) {
			return iParam;
		}
	}
	return SIR_LANG_INVALID_INDEX;
}

static SIRLangTypeIdentity sirLangInferCall( SIRLangSignatureState *pState, uint32_t iCall ) noexcept
{
	const uint32_t iCallee = sirLangFirstNode( pState, iCall );
	if ( iCallee >= pState->pTree->nNodeCount || pState->pTree->pNodes[iCallee].eKind != SIRLangSyntaxKind::LangSyntaxName ) {
		sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureUntypedCallee, iCall );
		return sirLangUnknownType();
	}
	const uint32_t iName = pState->pTree->pNodes[iCallee].nStartToken;
	const SIRLangResolvedReference *pRef = sirLangReferenceAt( pState, iCallee );
	const SIRLangFunctionSignature *pFunction = pRef != nullptr ? sirLangFindFunction( pState, pRef->iDeclarationNode ) : nullptr;
	// A resolved local declaration always wins over an external with the same
	// spelling, even when the local declaration is not callable.
	const bool bLocal = pRef != nullptr && pRef->iDeclarationNode != SIR_LANG_INVALID_INDEX;
	const SIRLangExternalSignature *pExternal = pFunction == nullptr && !bLocal ? sirLangFindExternal( pState, iName ) : nullptr;
	if ( pFunction == nullptr && pExternal == nullptr ) {
		sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureUntypedCallee, iCall );
		return sirLangUnknownType();
	}
	const uint32_t nParams = pFunction != nullptr ? pFunction->nParameterCount : pExternal->nParameterCount;
	if ( nParams > 32 ) {
		sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureInvalidSignature, iCall );
		return sirLangUnknownType();
	}
	bool szUsed[32];
	memset( szUsed, 0, sizeof( szUsed ) );
	uint32_t nPosition = 0;
	uint32_t nActual = 0;
	bool bNamed = false;
	for ( uint32_t iArg = sirLangNextNode( pState, iCallee ); iArg != SIR_LANG_INVALID_INDEX; iArg = sirLangNextNode( pState, iArg ) ) {
		const SIRLangSyntaxNode& arg = pState->pTree->pNodes[iArg];
		const bool bIsNamed = arg.eKind == SIRLangSyntaxKind::LangSyntaxNamedArgument;
		uint32_t iParam = nPosition;
		if ( bIsNamed ) {
			bNamed = true;
			iParam = pFunction != nullptr ? sirLangMatchParameter( pState, pFunction, arg.nStartToken )
										  : sirLangMatchExternalParameter( pState, pExternal, arg.nStartToken );
		} else if ( bNamed ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignaturePositionalAfterNamed, iArg );
		}
		if ( iParam >= nParams ) {
			sirLangSignatureReport(
				pState, bIsNamed ? SIRLangSignatureError::LangSignatureUnknownArgument : SIRLangSignatureError::LangSignatureArgumentCount, iArg
			);
		} else if ( szUsed[iParam] ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureDuplicateArgument, iArg );
		} else {
			szUsed[iParam] = true;
			const uint32_t iExpression = bIsNamed ? arg.nFirstChild : iArg;
			const SIRLangTypeIdentity actual = sirLangInfer( pState, iExpression );
			const SIRLangTypeIdentity expected = pFunction != nullptr ? pState->pOutput->pParameters[pFunction->iFirstParameter + iParam].type
																	  : sirLangScalarType( pExternal->pParameterTypes[iParam] );
			const bool bBare = sirLangRetypeIntegralLiteral( pState, iExpression, sirLangScalarType( SIRLangValueKind::LangValueU64 ), false );
			const bool bRetyped = sirLangRetypeIntegralLiteral( pState, iExpression, expected ) || sirLangRetypeFraction( pState, iExpression, expected );
			if ( ( bBare && !bRetyped ) || ( !bRetyped && !sirLangTypeEqual( pState, actual, expected ) ) ) {
				sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iArg );
			}
		}
		if ( !bIsNamed ) {
			++nPosition;
		}
		++nActual;
	}
	for ( uint32_t iParam = 0; iParam < nParams; ++iParam ) {
		if ( !szUsed[iParam] ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentCount, iCall );
			break;
		}
	}
	if ( nActual != nParams ) {
		sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentCount, iCall );
	}
	if ( pState->pOutput->nCallCount >= pState->pOutput->nCallCapacity ) {
		pState->pOutput->bTruncated = true;
		pState->eFirstError = SIRLangSignatureError::LangSignatureCapacity;
		return sirLangUnknownType();
	}
	const SIRLangTypeIdentity result = pFunction != nullptr ? pFunction->result : sirLangScalarType( pExternal->eReturnType );
	pState->pOutput->pCalls[pState->pOutput->nCallCount++] = { iCall,
		pFunction != nullptr ? pFunction->iDeclarationNode : SIR_LANG_INVALID_INDEX,
		pFunction != nullptr ? 0 : pExternal->nFunctionId,
		pFunction != nullptr ? pFunction->nFingerprint : pExternal->nSignatureId,
		result };
	return result;
}

static SIRLangTypeIdentity sirLangInfer( SIRLangSignatureState *pState, uint32_t iNode ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || !sirLangEnter( pState, iNode ) ) {
		return sirLangUnknownType();
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	SIRLangTypeIdentity result = sirLangUnknownType();
	switch ( node.eKind ) {
	case SIRLangSyntaxKind::LangSyntaxLiteral:
		result = sirLangLiteral( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxName:
	case SIRLangSyntaxKind::LangSyntaxMember: {
		const SIRLangResolvedReference *pRef = sirLangReferenceAt( pState, iNode );
		if ( pRef != nullptr ) {
			result = sirLangScalarType( pRef->eValue );
			const SIRLangSemanticSymbol *pSymbol = sirLangSymbolAt( pState, pRef->iDeclarationNode );
			if ( pSymbol != nullptr && pSymbol->iTypeNode < pState->pTree->nNodeCount ) {
				result = sirLangTypeNode( pState, pSymbol->iTypeNode );
			} else if ( pSymbol != nullptr && pSymbol->eKind == SIRLangSymbolKind::LangSymbolLocal &&
						pState->pOutput->pNodeTypes[pRef->iDeclarationNode].eValue != SIRLangValueKind::LangValueUnknown ) {
				result = pState->pOutput->pNodeTypes[pRef->iDeclarationNode];
			}
		}
		break;
	}
	case SIRLangSyntaxKind::LangSyntaxCall:
		result = sirLangInferCall( pState, iNode );
		break;
	case SIRLangSyntaxKind::LangSyntaxGroup:
		result = sirLangInfer( pState, node.nFirstChild );
		break;
	case SIRLangSyntaxKind::LangSyntaxUnary:
		result = sirLangInfer( pState, node.nFirstChild );
		if ( sirLangTextIs( pState, node.nStartToken, "not" ) || sirLangTextIs( pState, node.nStartToken, "!" ) ) {
			if ( result.eValue != SIRLangValueKind::LangValueUnknown && result.eValue != SIRLangValueKind::LangValueBool ) {
				sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iNode );
			}
			result = sirLangScalarType( SIRLangValueKind::LangValueBool );
		}
		break;
	case SIRLangSyntaxKind::LangSyntaxBinary: {
		const uint32_t iLeft = node.nFirstChild;
		const SIRLangTypeIdentity left = sirLangInfer( pState, iLeft );
		const uint32_t iRight = sirLangNextNode( pState, iLeft );
		const SIRLangTypeIdentity right = sirLangInfer( pState, iRight );
		if ( !sirLangTypeEqual( pState, left, right ) ) {
			if ( sirLangRetypeIntegralLiteral( pState, iRight, left ) ) {
				result = left;
			} else if ( sirLangRetypeIntegralLiteral( pState, iLeft, right ) ) {
				result = right;
			}
		}
		const SIRLangTypeIdentity resolvedLeft = pState->pOutput->pNodeTypes[iLeft];
		const SIRLangTypeIdentity resolvedRight = pState->pOutput->pNodeTypes[iRight];
		result = resolvedLeft;
		const uint32_t iOperator = pState->pTree->pNodes[iLeft].nEndToken;
		const bool bLogical =
			sirLangTextIs( pState, iOperator, "and" ) || sirLangTextIs( pState, iOperator, "or" ) || sirLangTextIs( pState, iOperator, "xor" );
		const bool bArithmetic = sirLangTextIs( pState, iOperator, "+" ) || sirLangTextIs( pState, iOperator, "-" ) ||
								 sirLangTextIs( pState, iOperator, "*" ) || sirLangTextIs( pState, iOperator, "/" );
		const bool bOrdered = sirLangTextIs( pState, iOperator, "<" ) || sirLangTextIs( pState, iOperator, ">" );
		const bool bEquality = sirLangTextIs( pState, iOperator, "!" ) || sirLangTextIs( pState, iOperator, "=" );
		const bool bBothKnown = resolvedLeft.eValue != SIRLangValueKind::LangValueUnknown && resolvedRight.eValue != SIRLangValueKind::LangValueUnknown;
		const bool bIntegerOperands = resolvedLeft.eValue >= SIRLangValueKind::LangValueI8 && resolvedLeft.eValue <= SIRLangValueKind::LangValueU64 &&
									  resolvedRight.eValue >= SIRLangValueKind::LangValueI8 && resolvedRight.eValue <= SIRLangValueKind::LangValueU64;
		if ( bLogical && bBothKnown && ( resolvedLeft.eValue != SIRLangValueKind::LangValueBool || resolvedRight.eValue != SIRLangValueKind::LangValueBool ) ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iNode );
		}
		if ( bBothKnown && ( bArithmetic || bOrdered ) && ( !bIntegerOperands || !sirLangTypeEqual( pState, resolvedLeft, resolvedRight ) ) ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iNode );
		}
		if ( bBothKnown && bEquality ) {
			const bool bComparable =
				bIntegerOperands || ( resolvedLeft.eValue == SIRLangValueKind::LangValueBool && resolvedRight.eValue == SIRLangValueKind::LangValueBool );
			if ( !bComparable || !sirLangTypeEqual( pState, resolvedLeft, resolvedRight ) ) {
				sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iNode );
			}
		}
		if ( bLogical || bOrdered || bEquality ) {
			result = sirLangScalarType( SIRLangValueKind::LangValueBool );
		}
		break;
	}
	default:
		break;
	}
	pState->pOutput->pNodeTypes[iNode] = result;
	--pState->nDepth;
	return result;
}

static void sirLangVisit( SIRLangSignatureState *pState, uint32_t iNode, SIRLangTypeIdentity eReturn ) noexcept
{
	if ( iNode >= pState->pTree->nNodeCount || pState->pOutput->bTruncated || !sirLangEnter( pState, iNode ) ) {
		return;
	}
	const SIRLangSyntaxNode& node = pState->pTree->pNodes[iNode];
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxFunction || node.eKind == SIRLangSyntaxKind::LangSyntaxEvent ) {
		const SIRLangFunctionSignature *pFunction = sirLangFindFunction( pState, iNode );
		if ( pFunction != nullptr ) {
			eReturn = pFunction->result;
		}
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxCall ) {
		sirLangInfer( pState, iNode );
		--pState->nDepth;
		return;
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxType ) {
		pState->pOutput->pNodeTypes[iNode] = sirLangTypeNode( pState, iNode );
		--pState->nDepth;
		return;
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxLet || node.eKind == SIRLangSyntaxKind::LangSyntaxAssignment ||
		 node.eKind == SIRLangSyntaxKind::LangSyntaxReturn ) {
		uint32_t iType = SIR_LANG_INVALID_INDEX;
		uint32_t iExpression = SIR_LANG_INVALID_INDEX;
		for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextNode( pState, iChild ) ) {
			if ( pState->pTree->pNodes[iChild].eKind == SIRLangSyntaxKind::LangSyntaxType ) {
				iType = iChild;
			} else {
				iExpression = iChild;
			}
		}
		if ( node.eKind == SIRLangSyntaxKind::LangSyntaxAssignment ) {
			iType = node.nFirstChild;
			iExpression = sirLangNextNode( pState, iType );
		}
		const SIRLangTypeIdentity expected = node.eKind == SIRLangSyntaxKind::LangSyntaxReturn ? eReturn
											 : node.eKind == SIRLangSyntaxKind::LangSyntaxLet && iType != SIR_LANG_INVALID_INDEX
												 ? sirLangTypeNode( pState, iType )
											 : node.eKind == SIRLangSyntaxKind::LangSyntaxAssignment ? sirLangInfer( pState, iType )
																									 : sirLangUnknownType();
		const SIRLangTypeIdentity actual =
			iExpression != SIR_LANG_INVALID_INDEX ? sirLangInfer( pState, iExpression ) : sirLangScalarType( SIRLangValueKind::LangValueVoid );
		const bool bBare = iExpression != SIR_LANG_INVALID_INDEX &&
						   sirLangRetypeIntegralLiteral( pState, iExpression, sirLangScalarType( SIRLangValueKind::LangValueU64 ), false );
		const bool bRetyped = iExpression != SIR_LANG_INVALID_INDEX &&
							  ( sirLangRetypeIntegralLiteral( pState, iExpression, expected ) || sirLangRetypeFraction( pState, iExpression, expected ) );
		if ( expected.eValue != SIRLangValueKind::LangValueUnknown &&
			 ( ( bBare && !bRetyped ) ||
				 ( !bRetyped && actual.eValue != SIRLangValueKind::LangValueUnknown && !sirLangTypeEqual( pState, expected, actual ) ) ) ) {
			sirLangSignatureReport(
				pState,
				node.eKind == SIRLangSyntaxKind::LangSyntaxReturn ? SIRLangSignatureError::LangSignatureReturnType
																  : SIRLangSignatureError::LangSignatureArgumentType,
				iNode
			);
		}
		pState->pOutput->pNodeTypes[iNode] = expected.eValue == SIRLangValueKind::LangValueUnknown ? actual : expected;
		--pState->nDepth;
		return;
	}
	if ( node.eKind == SIRLangSyntaxKind::LangSyntaxSwitch ) {
		const uint32_t iSelector = node.nFirstChild;
		const SIRLangTypeIdentity selector = sirLangInfer( pState, iSelector );
		for ( uint32_t iBranch = sirLangNextNode( pState, iSelector ); iBranch != SIR_LANG_INVALID_INDEX; iBranch = sirLangNextNode( pState, iBranch ) ) {
			sirLangVisit( pState, iBranch, eReturn );
			const SIRLangSyntaxNode& branch = pState->pTree->pNodes[iBranch];
			if ( branch.eKind == SIRLangSyntaxKind::LangSyntaxCase && branch.nFirstChild != SIR_LANG_INVALID_INDEX ) {
				const uint32_t iCaseValue = branch.nFirstChild;
				const SIRLangTypeIdentity actual = pState->pOutput->pNodeTypes[iCaseValue];
				const bool bBare = sirLangRetypeIntegralLiteral( pState, iCaseValue, sirLangScalarType( SIRLangValueKind::LangValueU64 ), false );
				const bool bFits = sirLangRetypeIntegralLiteral( pState, iCaseValue, selector );
				if ( ( bBare && !bFits ) ||
					 ( !bFits && actual.eValue != SIRLangValueKind::LangValueUnknown && !sirLangTypeEqual( pState, actual, selector ) ) ) {
					sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iCaseValue );
				}
			}
		}
	} else if ( node.eKind == SIRLangSyntaxKind::LangSyntaxCase ) {
		const uint32_t iValue = node.nFirstChild;
		if ( iValue != SIR_LANG_INVALID_INDEX ) {
			sirLangInfer( pState, iValue );
		}
		for ( uint32_t iChild = sirLangNextNode( pState, iValue ); iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextNode( pState, iChild ) ) {
			sirLangVisit( pState, iChild, eReturn );
		}
	} else if ( node.eKind == SIRLangSyntaxKind::LangSyntaxWhen ) {
		const uint32_t iCondition = node.nFirstChild;
		const SIRLangTypeIdentity condition = sirLangInfer( pState, iCondition );
		if ( condition.eValue != SIRLangValueKind::LangValueUnknown && condition.eValue != SIRLangValueKind::LangValueBool ) {
			sirLangSignatureReport( pState, SIRLangSignatureError::LangSignatureArgumentType, iCondition );
		}
		for ( uint32_t iChild = sirLangNextNode( pState, iCondition ); iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextNode( pState, iChild ) ) {
			sirLangVisit( pState, iChild, eReturn );
		}
	} else {
		for ( uint32_t iChild = node.nFirstChild; iChild != SIR_LANG_INVALID_INDEX; iChild = sirLangNextNode( pState, iChild ) ) {
			sirLangVisit( pState, iChild, eReturn );
		}
	}
	--pState->nDepth;
}

SIRLangSignatureError SIRLangResolveSignatures(
	const SIRLangSyntaxTree *pTree,
	const SIRLangSemanticOutput *pSemantic,
	SIRLangSignatureOutput *pOutput
) noexcept
{
	if ( pTree == nullptr || pSemantic == nullptr || pOutput == nullptr || pTree->pNodes == nullptr || pTree->pTokens == nullptr || pTree->nNodeCount == 0 ||
		 pTree->nTokenCount == 0 || pTree->nRoot >= pTree->nNodeCount || pSemantic->pSymbols == nullptr || pSemantic->pReferences == nullptr ||
		 pSemantic->nSymbolCount > pSemantic->nSymbolCapacity || pSemantic->nReferenceCount > pSemantic->nReferenceCapacity ||
		 pSemantic->nDiagnosticCount != 0 || pSemantic->bTruncated || pOutput->pFunctions == nullptr || pOutput->pParameters == nullptr ||
		 pOutput->pCalls == nullptr || pOutput->pNodeTypes == nullptr || pOutput->nNodeTypeCapacity < pTree->nNodeCount || pOutput->pDiagnostics == nullptr ||
		 pOutput->nDiagnosticCapacity == 0 || ( pOutput->nExternalCount > 0 && pOutput->pExternals == nullptr ) ) {
		return SIRLangSignatureError::LangSignatureInvalidInput;
	}
	pOutput->nFunctionCount = 0;
	pOutput->nParameterCount = 0;
	pOutput->nCallCount = 0;
	pOutput->nDiagnosticCount = 0;
	pOutput->bTruncated = false;
	for ( uint32_t iNode = 0; iNode < pTree->nNodeCount; ++iNode ) {
		pOutput->pNodeTypes[iNode] = sirLangUnknownType();
	}
	SIRLangSignatureState state = { pTree, pSemantic, pOutput, SIRLangSignatureError::LangSignatureOk, 0 };
	for ( uint32_t iSymbol = 0; iSymbol < pSemantic->nSymbolCount; ++iSymbol ) {
		const SIRLangSemanticSymbol& symbol = pSemantic->pSymbols[iSymbol];
		if ( ( symbol.eKind == SIRLangSymbolKind::LangSymbolFunction || symbol.eKind == SIRLangSymbolKind::LangSymbolEvent ) &&
			 symbol.iDeclarationNode < pTree->nNodeCount ) {
			sirLangRegisterSignature( &state, symbol );
		}
	}
	for ( uint32_t iExtern = 0; iExtern < pOutput->nExternalCount && state.eFirstError == SIRLangSignatureError::LangSignatureOk; ++iExtern ) {
		const SIRLangExternalSignature& ext = pOutput->pExternals[iExtern];
		if ( ext.pszName == nullptr || ext.nFunctionId == 0 || ext.nSignatureId == 0 || ext.nParameterCount > 32 ||
			 ( ext.nParameterCount > 0 && ( ext.pParameterTypes == nullptr || ext.ppszParameterNames == nullptr ) ) ||
			 ext.eReturnType == SIRLangValueKind::LangValueUnknown || ext.eReturnType >= SIRLangValueKind::LangValueOther ) {
			sirLangSignatureReport( &state, SIRLangSignatureError::LangSignatureInvalidSignature, pTree->nRoot );
			continue;
		}
		for ( uint32_t iPrevious = 0; iPrevious < iExtern; ++iPrevious ) {
			if ( strcmp( ext.pszName, pOutput->pExternals[iPrevious].pszName ) == 0 ) {
				sirLangSignatureReport( &state, SIRLangSignatureError::LangSignatureInvalidSignature, pTree->nRoot );
			}
		}
		for ( uint32_t iParam = 0; iParam < ext.nParameterCount; ++iParam ) {
			if ( ext.ppszParameterNames[iParam] == nullptr || ext.pParameterTypes[iParam] <= SIRLangValueKind::LangValueVoid ||
				 ext.pParameterTypes[iParam] >= SIRLangValueKind::LangValueOther ) {
				sirLangSignatureReport( &state, SIRLangSignatureError::LangSignatureInvalidSignature, pTree->nRoot );
				break;
			}
			for ( uint32_t iEarlier = 0; iEarlier < iParam; ++iEarlier ) {
				if ( strcmp( ext.ppszParameterNames[iParam], ext.ppszParameterNames[iEarlier] ) == 0 ) {
					sirLangSignatureReport( &state, SIRLangSignatureError::LangSignatureInvalidSignature, pTree->nRoot );
				}
			}
		}
	}
	if ( state.eFirstError == SIRLangSignatureError::LangSignatureOk && !pOutput->bTruncated ) {
		sirLangVisit( &state, pTree->nRoot, sirLangScalarType( SIRLangValueKind::LangValueVoid ) );
	}
	return state.eFirstError;
}
