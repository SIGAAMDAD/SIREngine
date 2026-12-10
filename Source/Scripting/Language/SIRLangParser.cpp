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

#include <Scripting/Language/SIRLangParser.h>
#include <Scripting/Language/SIRLangLexer.h>
#include <limits.h>
#include <string.h>

struct SIRLangParserState
{
	SIRLangSyntaxTree *pTree;
	uint32_t iToken;
	uint32_t nDepth;
	SIRLangParseError eFirstError;
};

static constexpr uint32_t SIR_LANG_NO_NODE = UINT32_MAX;
static constexpr uint32_t SIR_LANG_MAX_PARSE_DEPTH = 64;

struct SIRLangKeywordSyntax
{
	const char *pszText;
	SIRLangSyntaxKind eKind;
};

static constexpr SIRLangKeywordSyntax s_szHeaderKeywords[] = { { "schema", SIRLangSyntaxKind::LangSyntaxSchema },
	{ "behavior", SIRLangSyntaxKind::LangSyntaxBehavior },
	{ "class", SIRLangSyntaxKind::LangSyntaxClass },
	{ "interface", SIRLangSyntaxKind::LangSyntaxInterface },
	{ "record", SIRLangSyntaxKind::LangSyntaxRecord },
	{ "enum", SIRLangSyntaxKind::LangSyntaxEnum },
	{ "function", SIRLangSyntaxKind::LangSyntaxFunction },
	{ "on", SIRLangSyntaxKind::LangSyntaxEvent },
	{ "state", SIRLangSyntaxKind::LangSyntaxState },
	{ "condition", SIRLangSyntaxKind::LangSyntaxConditionBank } };
static constexpr SIRLangKeywordSyntax s_szSimpleKeywords[] = { { "return", SIRLangSyntaxKind::LangSyntaxReturn },
	{ "emit", SIRLangSyntaxKind::LangSyntaxEmit },
	{ "after", SIRLangSyntaxKind::LangSyntaxAfter },
	{ "spawn", SIRLangSyntaxKind::LangSyntaxSpawn },
	{ "destroy", SIRLangSyntaxKind::LangSyntaxDestroy },
	{ "transition", SIRLangSyntaxKind::LangSyntaxTransition },
	{ "break", SIRLangSyntaxKind::LangSyntaxBreak },
	{ "continue", SIRLangSyntaxKind::LangSyntaxContinue } };

static const SIRLangToken *sirLangCurrent( const SIRLangParserState *pState ) noexcept
{
	const uint32_t iToken = pState->iToken < pState->pTree->nTokenCount ? pState->iToken : pState->pTree->nTokenCount - 1;
	return &pState->pTree->pTokens[iToken];
}

static const SIRLangToken *sirLangLookahead( const SIRLangParserState *pState, uint32_t nAhead ) noexcept
{
	const uint64_t nIndex = static_cast<uint64_t>( pState->iToken ) + nAhead;
	const uint32_t iToken = nIndex < pState->pTree->nTokenCount ? static_cast<uint32_t>( nIndex ) : pState->pTree->nTokenCount - 1;
	return &pState->pTree->pTokens[iToken];
}

static bool sirLangTokenText( const SIRLangParserState *pState, uint32_t nAhead, const char *pszText ) noexcept
{
	const SIRLangToken *pToken = sirLangLookahead( pState, nAhead );
	const uint32_t nLength = static_cast<uint32_t>( strlen( pszText ) );
	return pToken->nLength == nLength && pToken->eKind != SIRLangTokenKind::LangTokenEnd &&
		   memcmp( pState->pTree->source.pBytes + pToken->nOffset, pszText, nLength ) == 0;
}

static bool sirLangAt( const SIRLangParserState *pState, SIRLangTokenKind eKind ) noexcept
{
	return sirLangCurrent( pState )->eKind == eKind;
}

static void sirLangAdvance( SIRLangParserState *pState ) noexcept
{
	if ( !sirLangAt( pState, SIRLangTokenKind::LangTokenEnd ) ) {
		++pState->iToken;
	}
}

static bool sirLangTake( SIRLangParserState *pState, const char *pszText ) noexcept
{
	if ( !sirLangTokenText( pState, 0, pszText ) ) {
		return false;
	}
	sirLangAdvance( pState );
	return true;
}

static void sirLangReport( SIRLangParserState *pState, SIRLangParseError eError ) noexcept
{
	if ( pState->eFirstError == SIRLangParseError::LangParseOk ) {
		pState->eFirstError = eError;
	}
	SIRLangSyntaxTree *pTree = pState->pTree;
	if ( pTree->nDiagnosticCount >= pTree->nDiagnosticCapacity ) {
		pTree->bTruncated = true;
		return;
	}
	const SIRLangToken *pToken = sirLangCurrent( pState );
	pTree->pDiagnostics[pTree->nDiagnosticCount++] = { eError,
		pToken->eKind == SIRLangTokenKind::LangTokenError ? pToken->eError : SIRLangLexError::LangLexOk,
		pToken->nOffset,
		pToken->nLength,
		pToken->nLine,
		pToken->nColumn };
}

static uint32_t sirLangNewNode( SIRLangParserState *pState, SIRLangSyntaxKind eKind, uint32_t iStart ) noexcept
{
	SIRLangSyntaxTree *pTree = pState->pTree;
	if ( pTree->nNodeCount >= pTree->nNodeCapacity ) {
		pTree->bTruncated = true;
		if ( pState->eFirstError == SIRLangParseError::LangParseOk ) {
			pState->eFirstError = SIRLangParseError::LangParseCapacity;
		}
		return SIR_LANG_NO_NODE;
	}
	const uint32_t iNode = pTree->nNodeCount++;
	pTree->pNodes[iNode] = { eKind, iStart, iStart, SIR_LANG_NO_NODE, SIR_LANG_NO_NODE, SIR_LANG_NO_NODE };
	return iNode;
}

static void sirLangFinishNode( SIRLangParserState *pState, uint32_t iNode ) noexcept
{
	if ( iNode != SIR_LANG_NO_NODE ) {
		pState->pTree->pNodes[iNode].nEndToken = pState->iToken;
	}
}

static void sirLangAppend( SIRLangParserState *pState, uint32_t iParent, uint32_t iChild ) noexcept
{
	if ( iParent == SIR_LANG_NO_NODE || iChild == SIR_LANG_NO_NODE ) {
		return;
	}
	SIRLangSyntaxNode *pParent = &pState->pTree->pNodes[iParent];
	if ( pParent->nLastChild == SIR_LANG_NO_NODE ) {
		pParent->nFirstChild = iChild;
	} else {
		pState->pTree->pNodes[pParent->nLastChild].nNextSibling = iChild;
	}
	pParent->nLastChild = iChild;
}

static void sirLangRecoverLine( SIRLangParserState *pState ) noexcept
{
	while ( !sirLangAt( pState, SIRLangTokenKind::LangTokenEnd ) && !sirLangTokenText( pState, 0, "}" ) && !sirLangTokenText( pState, 0, ";" ) ) {
		sirLangAdvance( pState );
	}
	sirLangTake( pState, ";" );
}

static void sirLangRequire( SIRLangParserState *pState, const char *pszToken ) noexcept
{
	if ( !sirLangTake( pState, pszToken ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
	}
}

static void sirLangRequireSemicolon( SIRLangParserState *pState ) noexcept
{
	if ( !sirLangTake( pState, ";" ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
		sirLangRecoverLine( pState );
	}
}

static bool sirLangTakeName( SIRLangParserState *pState ) noexcept
{
	if ( !sirLangAt( pState, SIRLangTokenKind::LangTokenIdentifier ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedName );
		return false;
	}
	sirLangAdvance( pState );
	return true;
}

static bool sirLangTakeDottedName( SIRLangParserState *pState ) noexcept
{
	if ( !sirLangTakeName( pState ) ) {
		return false;
	}
	while ( sirLangTake( pState, "." ) ) {
		if ( !sirLangTakeName( pState ) ) {
			return false;
		}
	}
	return true;
}

static uint32_t sirLangParseType( SIRLangParserState *pState ) noexcept;
static uint32_t sirLangParseExpression( SIRLangParserState *pState, uint32_t nMinPrecedence ) noexcept;
static uint32_t sirLangParseStatement( SIRLangParserState *pState ) noexcept;

static bool sirLangEnter( SIRLangParserState *pState ) noexcept
{
	if ( pState->nDepth >= SIR_LANG_MAX_PARSE_DEPTH ) {
		sirLangReport( pState, SIRLangParseError::LangParseNestingLimit );
		return false;
	}
	++pState->nDepth;
	return true;
}

static void sirLangExit( SIRLangParserState *pState ) noexcept
{
	--pState->nDepth;
}

static uint32_t sirLangParseType( SIRLangParserState *pState ) noexcept
{
	const uint32_t iStart = pState->iToken;
	if ( !sirLangEnter( pState ) ) {
		return SIR_LANG_NO_NODE;
	}
	const uint32_t iType = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxType, iStart );
	if ( sirLangTake( pState, "[" ) ) {
		sirLangAppend( pState, iType, sirLangParseType( pState ) );
		if ( !sirLangTake( pState, ";" ) ) {
			sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
		}
		if ( !sirLangAt( pState, SIRLangTokenKind::LangTokenNumber ) ) {
			sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
		} else {
			sirLangAdvance( pState );
		}
		if ( !sirLangTake( pState, "]" ) ) {
			sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
		}
	} else if ( sirLangAt( pState, SIRLangTokenKind::LangTokenIdentifier ) || sirLangTokenText( pState, 0, "void" ) ) {
		sirLangAdvance( pState );
		while ( sirLangTake( pState, "." ) ) {
			sirLangTakeName( pState );
		}
		if ( sirLangTake( pState, "<" ) ) {
			if ( !sirLangTokenText( pState, 0, ">" ) ) {
				for ( ;; ) {
					if ( sirLangAt( pState, SIRLangTokenKind::LangTokenNumber ) ) {
						sirLangAdvance( pState );
					} else {
						sirLangAppend( pState, iType, sirLangParseType( pState ) );
					}
					if ( !sirLangTake( pState, "," ) ) {
						break;
					}
				}
			}
			if ( !sirLangTake( pState, ">" ) ) {
				sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
			}
		}
	} else {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedType );
	}
	sirLangFinishNode( pState, iType );
	sirLangExit( pState );
	return iType;
}

static uint32_t sirLangParseArguments( SIRLangParserState *pState, uint32_t iCall ) noexcept
{
	if ( !sirLangTake( pState, "(" ) ) {
		return iCall;
	}
	if ( !sirLangTokenText( pState, 0, ")" ) ) {
		for ( ;; ) {
			const uint32_t iBefore = pState->iToken;
			if ( sirLangAt( pState, SIRLangTokenKind::LangTokenIdentifier ) && sirLangTokenText( pState, 1, ":" ) ) {
				const uint32_t iNamed = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxNamedArgument, pState->iToken );
				sirLangAdvance( pState );
				sirLangAdvance( pState );
				sirLangAppend( pState, iNamed, sirLangParseExpression( pState, 1 ) );
				sirLangFinishNode( pState, iNamed );
				sirLangAppend( pState, iCall, iNamed );
			} else {
				sirLangAppend( pState, iCall, sirLangParseExpression( pState, 1 ) );
			}
			if ( pState->iToken == iBefore || !sirLangTake( pState, "," ) ) {
				break;
			}
		}
	}
	if ( !sirLangTake( pState, ")" ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
	}
	return iCall;
}

static uint32_t sirLangParseAtom( SIRLangParserState *pState ) noexcept
{
	const uint32_t iStart = pState->iToken;
	if ( sirLangTokenText( pState, 0, "self" ) || sirLangTokenText( pState, 0, "let" ) || sirLangTokenText( pState, 0, "fn" ) ||
		 sirLangTokenText( pState, 0, "match" ) || sirLangTokenText( pState, 0, "when" ) || sirLangTokenText( pState, 0, "otherwise" ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseUnexpectedToken );
		return SIR_LANG_NO_NODE;
	}
	uint32_t iNode = SIR_LANG_NO_NODE;
	if ( sirLangTake( pState, "(" ) ) {
		iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxGroup, iStart );
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
		if ( !sirLangTake( pState, ")" ) ) {
			sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
		}
	} else if ( sirLangTokenText( pState, 0, "not" ) || sirLangTokenText( pState, 0, "-" ) || sirLangTokenText( pState, 0, "+" ) ||
				sirLangTokenText( pState, 0, "!" ) ) {
		iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxUnary, iStart );
		sirLangAdvance( pState );
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 8 ) );
	} else if ( sirLangAt( pState, SIRLangTokenKind::LangTokenIdentifier ) || sirLangTokenText( pState, 0, "this" ) ) {
		iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxName, iStart );
		sirLangAdvance( pState );
	} else if ( sirLangAt( pState, SIRLangTokenKind::LangTokenNumber ) || sirLangAt( pState, SIRLangTokenKind::LangTokenString ) ||
				sirLangTokenText( pState, 0, "true" ) || sirLangTokenText( pState, 0, "false" ) || sirLangTokenText( pState, 0, "ON" ) ||
				sirLangTokenText( pState, 0, "OFF" ) ) {
		iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxLiteral, iStart );
		sirLangAdvance( pState );
	} else {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedExpression );
		return SIR_LANG_NO_NODE;
	}
	sirLangFinishNode( pState, iNode );
	while ( !pState->pTree->bTruncated ) {
		if ( sirLangTokenText( pState, 0, "." ) ) {
			const uint32_t iParent = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxMember, iStart );
			sirLangAdvance( pState );
			sirLangTakeName( pState );
			sirLangAppend( pState, iParent, iNode );
			iNode = iParent;
		} else if ( sirLangTokenText( pState, 0, "(" ) ) {
			const uint32_t iParent = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxCall, iStart );
			sirLangAppend( pState, iParent, iNode );
			sirLangParseArguments( pState, iParent );
			iNode = iParent;
		} else if ( sirLangTake( pState, "[" ) ) {
			const uint32_t iParent = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxIndex, iStart );
			sirLangAppend( pState, iParent, iNode );
			sirLangAppend( pState, iParent, sirLangParseExpression( pState, 1 ) );
			if ( !sirLangTake( pState, "]" ) ) {
				sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
			}
			iNode = iParent;
		} else {
			break;
		}
		sirLangFinishNode( pState, iNode );
	}
	return iNode;
}

static uint32_t sirLangBinaryPrecedence( const SIRLangParserState *pState ) noexcept
{
	if ( sirLangTokenText( pState, 0, "or" ) ) {
		return 1;
	}
	if ( sirLangTokenText( pState, 0, "xor" ) ) {
		return 2;
	}
	if ( sirLangTokenText( pState, 0, "and" ) ) {
		return 3;
	}
	if ( sirLangTokenText( pState, 1, "=" ) && ( sirLangTokenText( pState, 0, "=" ) || sirLangTokenText( pState, 0, "!" ) ) ) {
		return 4;
	}
	if ( sirLangTokenText( pState, 0, "<" ) || sirLangTokenText( pState, 0, ">" ) ) {
		return 5;
	}
	if ( sirLangTokenText( pState, 0, "+" ) || sirLangTokenText( pState, 0, "-" ) ) {
		return 6;
	}
	if ( sirLangTokenText( pState, 0, "*" ) || sirLangTokenText( pState, 0, "/" ) || sirLangTokenText( pState, 0, "%" ) ) {
		return 7;
	}
	return 0;
}

static uint32_t sirLangParseExpression( SIRLangParserState *pState, uint32_t nMinPrecedence ) noexcept
{
	if ( !sirLangEnter( pState ) ) {
		return SIR_LANG_NO_NODE;
	}
	const uint32_t iStart = pState->iToken;
	uint32_t iLeft = sirLangParseAtom( pState );
	while ( iLeft != SIR_LANG_NO_NODE && !pState->pTree->bTruncated ) {
		const uint32_t nPrecedence = sirLangBinaryPrecedence( pState );
		if ( nPrecedence == 0 || nPrecedence < nMinPrecedence ) {
			break;
		}
		const bool bCompoundOperator = sirLangTokenText( pState, 1, "=" ) && ( sirLangTokenText( pState, 0, "=" ) || sirLangTokenText( pState, 0, "!" ) ||
																				 sirLangTokenText( pState, 0, "<" ) || sirLangTokenText( pState, 0, ">" ) );
		const uint32_t iParent = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxBinary, iStart );
		sirLangAdvance( pState );
		if ( bCompoundOperator ) {
			sirLangAdvance( pState );
		}
		sirLangAppend( pState, iParent, iLeft );
		sirLangAppend( pState, iParent, sirLangParseExpression( pState, nPrecedence + 1 ) );
		sirLangFinishNode( pState, iParent );
		iLeft = iParent;
	}
	sirLangExit( pState );
	return iLeft;
}

static uint32_t sirLangParseParameter( SIRLangParserState *pState ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxParameter, pState->iToken );
	sirLangAppend( pState, iNode, sirLangParseType( pState ) );
	sirLangTakeName( pState );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static void sirLangParseParameters( SIRLangParserState *pState, uint32_t iParent ) noexcept
{
	sirLangRequire( pState, "(" );
	if ( !sirLangTokenText( pState, 0, ")" ) ) {
		for ( ;; ) {
			const uint32_t iBefore = pState->iToken;
			sirLangAppend( pState, iParent, sirLangParseParameter( pState ) );
			if ( pState->iToken == iBefore || !sirLangTake( pState, "," ) ) {
				break;
			}
		}
	}
	sirLangRequire( pState, ")" );
}

static uint32_t sirLangParseBlock( SIRLangParserState *pState ) noexcept
{
	const uint32_t iBlock = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxBlock, pState->iToken );
	if ( !sirLangTake( pState, "{" ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseExpectedToken );
		sirLangRecoverLine( pState );
		sirLangFinishNode( pState, iBlock );
		return iBlock;
	}
	if ( !sirLangEnter( pState ) ) {
		sirLangRecoverLine( pState );
	} else {
		while ( !sirLangAt( pState, SIRLangTokenKind::LangTokenEnd ) && !sirLangTokenText( pState, 0, "}" ) && !pState->pTree->bTruncated ) {
			const uint32_t iBefore = pState->iToken;
			sirLangAppend( pState, iBlock, sirLangParseStatement( pState ) );
			if ( iBefore == pState->iToken ) {
				sirLangReport( pState, SIRLangParseError::LangParseUnexpectedToken );
				sirLangAdvance( pState );
			}
		}
		sirLangExit( pState );
	}
	sirLangRequire( pState, "}" );
	sirLangFinishNode( pState, iBlock );
	return iBlock;
}

static uint32_t sirLangParseHeader( SIRLangParserState *pState, SIRLangSyntaxKind eKind ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, eKind, pState->iToken );
	sirLangAdvance( pState );
	if ( eKind == SIRLangSyntaxKind::LangSyntaxEvent ) {
		sirLangRequire( pState, "event" );
	} else if ( eKind == SIRLangSyntaxKind::LangSyntaxConditionBank ) {
		sirLangRequire( pState, "bank" );
	}
	sirLangTakeName( pState );
	if ( sirLangTake( pState, "uses" ) ) {
		sirLangAppend( pState, iNode, sirLangParseType( pState ) );
	}
	if ( eKind == SIRLangSyntaxKind::LangSyntaxFunction || eKind == SIRLangSyntaxKind::LangSyntaxEvent ) {
		sirLangParseParameters( pState, iNode );
		sirLangRequire( pState, "returns" );
		sirLangAppend( pState, iNode, sirLangParseType( pState ) );
	}
	if ( eKind == SIRLangSyntaxKind::LangSyntaxConditionBank ) {
		sirLangRequire( pState, ":" );
		sirLangAppend( pState, iNode, sirLangParseType( pState ) );
		sirLangRequire( pState, "{" );
		while ( !sirLangAt( pState, SIRLangTokenKind::LangTokenEnd ) && !sirLangTokenText( pState, 0, "}" ) && !pState->pTree->bTruncated ) {
			const uint32_t iBefore = pState->iToken;
			const uint32_t iField = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxField, pState->iToken );
			sirLangTakeName( pState );
			sirLangRequireSemicolon( pState );
			sirLangFinishNode( pState, iField );
			sirLangAppend( pState, iNode, iField );
			if ( pState->iToken == iBefore ) {
				sirLangAdvance( pState );
			}
		}
		sirLangRequire( pState, "}" );
	} else {
		sirLangAppend( pState, iNode, sirLangParseBlock( pState ) );
	}
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseField( SIRLangParserState *pState ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxField, pState->iToken );
	sirLangAdvance( pState );
	sirLangAppend( pState, iNode, sirLangParseType( pState ) );
	sirLangTakeName( pState );
	sirLangRequireSemicolon( pState );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseLet( SIRLangParserState *pState, bool bExplicit ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxLet, pState->iToken );
	if ( bExplicit ) {
		sirLangAppend( pState, iNode, sirLangParseType( pState ) );
	} else {
		sirLangAdvance( pState );
	}
	sirLangTakeName( pState );
	sirLangRequire( pState, "=" );
	sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	sirLangRequireSemicolon( pState );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseExpressionLine( SIRLangParserState *pState, SIRLangSyntaxKind eKind ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, eKind, pState->iToken );
	sirLangAdvance( pState );
	if ( !sirLangTokenText( pState, 0, ";" ) && !sirLangAt( pState, SIRLangTokenKind::LangTokenEnd ) ) {
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	}
	if ( eKind == SIRLangSyntaxKind::LangSyntaxSpawn && sirLangTake( pState, "at" ) ) {
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	}
	if ( eKind == SIRLangSyntaxKind::LangSyntaxAfter && sirLangTake( pState, "emit" ) ) {
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	}
	sirLangRequireSemicolon( pState );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseConditional( SIRLangParserState *pState, SIRLangSyntaxKind eKind ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, eKind, pState->iToken );
	sirLangAdvance( pState );
	if ( eKind == SIRLangSyntaxKind::LangSyntaxFor ) {
		sirLangRequire( pState, "(" );
		sirLangTakeName( pState );
		sirLangRequire( pState, "in" );
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
		sirLangRequire( pState, ")" );
	} else if ( eKind != SIRLangSyntaxKind::LangSyntaxOtherwise ) {
		if ( eKind == SIRLangSyntaxKind::LangSyntaxWhen ) {
			sirLangRequire( pState, "(" );
		}
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
		if ( eKind == SIRLangSyntaxKind::LangSyntaxWhen ) {
			sirLangRequire( pState, ")" );
		}
	}
	sirLangAppend( pState, iNode, sirLangParseBlock( pState ) );
	if ( eKind == SIRLangSyntaxKind::LangSyntaxWhen && sirLangTake( pState, "else" ) ) {
		if ( sirLangTokenText( pState, 0, "if" ) ) {
			sirLangAppend( pState, iNode, sirLangParseConditional( pState, SIRLangSyntaxKind::LangSyntaxWhen ) );
		} else {
			// The else keyword has already been consumed; retain the existing
			// internal OTHERWISE syntax kind for the semantic analyzer.
			const uint32_t iOther = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxOtherwise, pState->iToken );
			sirLangAppend( pState, iOther, sirLangParseBlock( pState ) );
			sirLangFinishNode( pState, iOther );
			sirLangAppend( pState, iNode, iOther );
		}
	}
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseSwitch( SIRLangParserState *pState ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxSwitch, pState->iToken );
	sirLangAdvance( pState );
	sirLangRequire( pState, "(" );
	sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	sirLangRequire( pState, ")" );
	sirLangRequire( pState, "{" );
	while ( !sirLangAt( pState, SIRLangTokenKind::LangTokenEnd ) && !sirLangTokenText( pState, 0, "}" ) && !pState->pTree->bTruncated ) {
		const uint32_t iBefore = pState->iToken;
		bool bCase = sirLangTokenText( pState, 0, "case" );
		bool bDefault = sirLangTokenText( pState, 0, "default" );
		if ( !bCase && !bDefault ) {
			sirLangReport( pState, SIRLangParseError::LangParseUnexpectedToken );
			sirLangRecoverLine( pState );
			if ( iBefore == pState->iToken ) {
				sirLangAdvance( pState );
			}
			continue;
		}
		const uint32_t iBranch = sirLangNewNode( pState, bCase ? SIRLangSyntaxKind::LangSyntaxCase : SIRLangSyntaxKind::LangSyntaxDefault, pState->iToken );
		sirLangAdvance( pState );
		if ( bCase ) {
			sirLangAppend( pState, iBranch, sirLangParseExpression( pState, 1 ) );
		}
		sirLangRequire( pState, ":" );
		sirLangAppend( pState, iBranch, sirLangParseBlock( pState ) );
		sirLangFinishNode( pState, iBranch );
		sirLangAppend( pState, iNode, iBranch );
	}
	sirLangRequire( pState, "}" );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseGenericLine( SIRLangParserState *pState ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxExpressionStatement, pState->iToken );
	sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	const bool bDirectAssign = sirLangTake( pState, "=" );
	const bool bReducerAssign = !bDirectAssign && sirLangTokenText( pState, 1, "=" ) &&
								( sirLangTokenText( pState, 0, "sum" ) || sirLangTokenText( pState, 0, "min" ) || sirLangTokenText( pState, 0, "max" ) );
	if ( bDirectAssign || bReducerAssign ) {
		if ( iNode != SIR_LANG_NO_NODE ) {
			pState->pTree->pNodes[iNode].eKind = SIRLangSyntaxKind::LangSyntaxAssignment;
		}
		if ( bReducerAssign ) {
			sirLangAdvance( pState );
			sirLangTake( pState, "=" );
		}
		sirLangAppend( pState, iNode, sirLangParseExpression( pState, 1 ) );
	}
	sirLangRequireSemicolon( pState );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseImport( SIRLangParserState *pState ) noexcept
{
	const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxImport, pState->iToken );
	sirLangAdvance( pState );
	sirLangTakeDottedName( pState );
	if ( sirLangTake( pState, "as" ) ) {
		sirLangTakeName( pState );
	}
	sirLangRequireSemicolon( pState );
	sirLangFinishNode( pState, iNode );
	return iNode;
}

static uint32_t sirLangParseStatement( SIRLangParserState *pState ) noexcept
{
	if ( sirLangAt( pState, SIRLangTokenKind::LangTokenError ) ) {
		const uint32_t iNode = sirLangNewNode( pState, SIRLangSyntaxKind::LangSyntaxError, pState->iToken );
		sirLangAdvance( pState );
		sirLangFinishNode( pState, iNode );
		return iNode;
	}
	if ( sirLangTokenText( pState, 0, "import" ) ) {
		return sirLangParseImport( pState );
	}
	for ( uint32_t iKeyword = 0; iKeyword < sizeof( s_szHeaderKeywords ) / sizeof( s_szHeaderKeywords[0] ); ++iKeyword ) {
		if ( sirLangTokenText( pState, 0, s_szHeaderKeywords[iKeyword].pszText ) ) {
			return sirLangParseHeader( pState, s_szHeaderKeywords[iKeyword].eKind );
		}
	}
	if ( sirLangTokenText( pState, 0, "field" ) ) {
		return sirLangParseField( pState );
	}
	if ( sirLangTokenText( pState, 0, "var" ) ) {
		return sirLangParseLet( pState, false );
	}
	// Retired user-facing forms cannot fall through to expression parsing.
	if ( sirLangTokenText( pState, 0, "fn" ) || sirLangTokenText( pState, 0, "let" ) || sirLangTokenText( pState, 0, "when" ) ||
		 sirLangTokenText( pState, 0, "otherwise" ) || sirLangTokenText( pState, 0, "match" ) || sirLangTokenText( pState, 0, "else" ) ) {
		sirLangReport( pState, SIRLangParseError::LangParseUnexpectedToken );
		sirLangRecoverLine( pState );
		return SIR_LANG_NO_NODE;
	}
	if ( sirLangAt( pState, SIRLangTokenKind::LangTokenIdentifier ) && sirLangLookahead( pState, 1 )->eKind == SIRLangTokenKind::LangTokenIdentifier ) {
		return sirLangParseLet( pState, true );
	}
	for ( uint32_t iKeyword = 0; iKeyword < sizeof( s_szSimpleKeywords ) / sizeof( s_szSimpleKeywords[0] ); ++iKeyword ) {
		if ( sirLangTokenText( pState, 0, s_szSimpleKeywords[iKeyword].pszText ) ) {
			return sirLangParseExpressionLine( pState, s_szSimpleKeywords[iKeyword].eKind );
		}
	}
	if ( sirLangTokenText( pState, 0, "if" ) ) {
		return sirLangParseConditional( pState, SIRLangSyntaxKind::LangSyntaxWhen );
	}
	if ( sirLangTokenText( pState, 0, "switch" ) ) {
		return sirLangParseSwitch( pState );
	}
	if ( sirLangTokenText( pState, 0, "for" ) ) {
		return sirLangParseConditional( pState, SIRLangSyntaxKind::LangSyntaxFor );
	}
	if ( sirLangTokenText( pState, 0, "mutate" ) ) {
		return sirLangParseConditional( pState, SIRLangSyntaxKind::LangSyntaxMutate );
	}
	return sirLangParseGenericLine( pState );
}

SIRLangParseError SIRLangParse( const SIRLangSourceView& source, SIRLangSyntaxTree *pTree ) noexcept
{
	if ( pTree == nullptr || pTree->pTokens == nullptr || pTree->pNodes == nullptr || pTree->pDiagnostics == nullptr || pTree->nTokenCapacity == 0 ||
		 pTree->nNodeCapacity == 0 || pTree->nDiagnosticCapacity == 0 || ( source.nBytes > 0 && source.pBytes == nullptr ) ) {
		return SIRLangParseError::LangParseInvalidInput;
	}
	pTree->source = source;
	pTree->nTokenCount = 0;
	pTree->nNodeCount = 0;
	pTree->nDiagnosticCount = 0;
	pTree->nRoot = SIR_LANG_NO_NODE;
	pTree->bTruncated = false;

	SIRLangLexer lexer{};
	SIRLangLexerInit( &lexer, source );
	for ( ;; ) {
		if ( pTree->nTokenCount == pTree->nTokenCapacity ) {
			pTree->bTruncated = true;
			return SIRLangParseError::LangParseCapacity;
		}
		const SIRLangToken token = SIRLangLexerNext( &lexer );
		pTree->pTokens[pTree->nTokenCount++] = token;
		if ( token.eKind == SIRLangTokenKind::LangTokenEnd ) {
			break;
		}
	}

	SIRLangParserState state = { pTree, 0, 0, SIRLangParseError::LangParseOk };
	for ( uint32_t iToken = 0; iToken < pTree->nTokenCount; ++iToken ) {
		if ( pTree->pTokens[iToken].eKind == SIRLangTokenKind::LangTokenError ) {
			state.iToken = iToken;
			sirLangReport( &state, SIRLangParseError::LangParseLexicalError );
		}
	}
	state.iToken = 0;
	pTree->nRoot = sirLangNewNode( &state, SIRLangSyntaxKind::LangSyntaxModule, 0 );
	while ( !sirLangAt( &state, SIRLangTokenKind::LangTokenEnd ) && !pTree->bTruncated ) {
		const uint32_t iBefore = state.iToken;
		sirLangAppend( &state, pTree->nRoot, sirLangParseStatement( &state ) );
		if ( state.iToken == iBefore ) {
			sirLangReport( &state, SIRLangParseError::LangParseUnexpectedToken );
			sirLangRecoverLine( &state );
			if ( state.iToken == iBefore ) {
				sirLangAdvance( &state );
			}
		}
	}
	sirLangFinishNode( &state, pTree->nRoot );
	if ( pTree->bTruncated ) {
		return SIRLangParseError::LangParseCapacity;
	}
	return state.eFirstError;
}

bool SIRLangSyntaxSpan( const SIRLangSyntaxTree *pTree, uint32_t iNode, SIRLangSourceSpan *pSpan ) noexcept
{
	if ( pTree == nullptr || pSpan == nullptr || pTree->pNodes == nullptr || pTree->pTokens == nullptr || iNode >= pTree->nNodeCount ||
		 pTree->nTokenCount == 0 ) {
		return false;
	}
	if ( iNode == pTree->nRoot ) {
		*pSpan = { 0, pTree->source.nBytes };
		return true;
	}
	const SIRLangSyntaxNode& node = pTree->pNodes[iNode];
	if ( node.nStartToken >= pTree->nTokenCount || node.nEndToken > pTree->nTokenCount || node.nStartToken > node.nEndToken ) {
		return false;
	}
	const uint32_t nStart = pTree->pTokens[node.nStartToken].nOffset;
	if ( nStart > pTree->source.nBytes ) {
		return false;
	}
	uint32_t nEnd = nStart;
	if ( node.nEndToken > node.nStartToken ) {
		const SIRLangToken& last = pTree->pTokens[node.nEndToken - 1];
		if ( last.nOffset < nStart || last.nOffset > pTree->source.nBytes || last.nLength > pTree->source.nBytes - last.nOffset ) {
			return false;
		}
		nEnd = last.nOffset + last.nLength;
	}
	*pSpan = { nStart, nEnd - nStart };
	return true;
}
