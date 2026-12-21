#include "SIREditorNumericExpression.h"
#include <math.h>
#include <string.h>

struct SIREditorNumericParser
{
	const char *pszText;
	size_t nLength;
	size_t nPosition;
	uint32_t nDepth;
	uint32_t nOperations;
	SIREditorNumericExpressionResult eError;
	size_t nErrorOffset;
};

static void sirEditorNumericSkipSpace( SIREditorNumericParser *pParser ) noexcept
{
	while ( pParser->nPosition < pParser->nLength && ( pParser->pszText[pParser->nPosition] == ' ' || pParser->pszText[pParser->nPosition] == '\t' ) ) {
		++pParser->nPosition;
	}
}

static double sirEditorNumericParseSum( SIREditorNumericParser *pParser ) noexcept;

static double sirEditorNumericParsePrimary( SIREditorNumericParser *pParser ) noexcept
{
	sirEditorNumericSkipSpace( pParser );
	if ( pParser->nPosition >= pParser->nLength ) {
		pParser->eError = SIREditorNumericExpressionResult::InvalidSyntax;
		pParser->nErrorOffset = pParser->nPosition;
		return 0.0;
	}
	if ( pParser->pszText[pParser->nPosition] == '+' || pParser->pszText[pParser->nPosition] == '-' ) {
		const bool bNegative = pParser->pszText[pParser->nPosition++] == '-';
		++pParser->nOperations;
		const double fValue = sirEditorNumericParsePrimary( pParser );
		return bNegative ? -fValue : fValue;
	}
	if ( pParser->pszText[pParser->nPosition] == '(' ) {
		if ( pParser->nDepth >= 16 ) {
			pParser->eError = SIREditorNumericExpressionResult::TooComplex;
			pParser->nErrorOffset = pParser->nPosition;
			return 0.0;
		}
		++pParser->nPosition;
		++pParser->nDepth;
		const double fValue = sirEditorNumericParseSum( pParser );
		--pParser->nDepth;
		sirEditorNumericSkipSpace( pParser );
		if ( pParser->nPosition >= pParser->nLength || pParser->pszText[pParser->nPosition] != ')' ) {
			pParser->eError = SIREditorNumericExpressionResult::InvalidSyntax;
			pParser->nErrorOffset = pParser->nPosition;
			return 0.0;
		}
		++pParser->nPosition;
		return fValue;
	}
	const size_t nBegin = pParser->nPosition;
	double fValue = 0.0;
	double fScale = 0.1;
	bool bFraction = false;
	bool bDigit = false;
	while ( pParser->nPosition < pParser->nLength ) {
		const char c = pParser->pszText[pParser->nPosition];
		if ( c >= '0' && c <= '9' ) {
			bDigit = true;
			if ( bFraction ) {
				fValue += static_cast<double>( c - '0' ) * fScale;
				fScale *= 0.1;
			} else {
				fValue = fValue * 10.0 + static_cast<double>( c - '0' );
			}
			++pParser->nPosition;
		} else if ( c == '.' && !bFraction ) {
			bFraction = true;
			++pParser->nPosition;
		} else {
			break;
		}
		if ( !isfinite( fValue ) ) {
			pParser->eError = SIREditorNumericExpressionResult::Overflow;
			pParser->nErrorOffset = nBegin;
			return 0.0;
		}
	}
	if ( !bDigit ) {
		pParser->eError = SIREditorNumericExpressionResult::InvalidSyntax;
		pParser->nErrorOffset = nBegin;
		return 0.0;
	}
	return fValue;
}

static double sirEditorNumericParseProduct( SIREditorNumericParser *pParser ) noexcept
{
	double fValue = sirEditorNumericParsePrimary( pParser );
	while ( pParser->eError == SIREditorNumericExpressionResult::Ok ) {
		sirEditorNumericSkipSpace( pParser );
		if ( pParser->nPosition >= pParser->nLength ) {
			break;
		}
		const char op = pParser->pszText[pParser->nPosition];
		if ( op != '*' && op != '/' ) {
			break;
		}
		++pParser->nPosition;
		++pParser->nOperations;
		const double rhs = sirEditorNumericParsePrimary( pParser );
		if ( pParser->eError != SIREditorNumericExpressionResult::Ok ) {
			break;
		}
		if ( op == '/' && rhs == 0.0 ) {
			pParser->eError = SIREditorNumericExpressionResult::DivideByZero;
			pParser->nErrorOffset = pParser->nPosition;
			return 0.0;
		}
		fValue = op == '*' ? fValue * rhs : fValue / rhs;
		if ( !isfinite( fValue ) ) {
			pParser->eError = SIREditorNumericExpressionResult::Overflow;
			pParser->nErrorOffset = pParser->nPosition;
			return 0.0;
		}
	}
	return fValue;
}

static double sirEditorNumericParseSum( SIREditorNumericParser *pParser ) noexcept
{
	double fValue = sirEditorNumericParseProduct( pParser );
	while ( pParser->eError == SIREditorNumericExpressionResult::Ok ) {
		sirEditorNumericSkipSpace( pParser );
		if ( pParser->nPosition >= pParser->nLength ) {
			break;
		}
		const char op = pParser->pszText[pParser->nPosition];
		if ( op != '+' && op != '-' ) {
			break;
		}
		++pParser->nPosition;
		++pParser->nOperations;
		const double rhs = sirEditorNumericParseProduct( pParser );
		if ( pParser->eError != SIREditorNumericExpressionResult::Ok ) {
			break;
		}
		fValue = op == '+' ? fValue + rhs : fValue - rhs;
		if ( !isfinite( fValue ) ) {
			pParser->eError = SIREditorNumericExpressionResult::Overflow;
			pParser->nErrorOffset = pParser->nPosition;
			return 0.0;
		}
	}
	return fValue;
}

SIREditorNumericExpressionResult SIREditorNumericExpression::evaluate( const char *pszExpression, SIREditorNumericExpressionOutput *pOutput ) noexcept
{
	if ( pszExpression == nullptr || pOutput == nullptr ) {
		return SIREditorNumericExpressionResult::InvalidArgument;
	}
	const size_t nLength = strlen( pszExpression );
	if ( nLength == 0 || nLength > 256 ) {
		return SIREditorNumericExpressionResult::InvalidArgument;
	}
	SIREditorNumericParser parser = { pszExpression, nLength, 0, 0, 0, SIREditorNumericExpressionResult::Ok, 0 };
	const double fValue = sirEditorNumericParseSum( &parser );
	sirEditorNumericSkipSpace( &parser );
	if ( parser.eError == SIREditorNumericExpressionResult::Ok && parser.nPosition != nLength ) {
		parser.eError = SIREditorNumericExpressionResult::InvalidSyntax;
		parser.nErrorOffset = parser.nPosition;
	}
	if ( parser.eError != SIREditorNumericExpressionResult::Ok ) {
		pOutput->nErrorOffset = static_cast<uint32_t>( parser.nErrorOffset );
		pOutput->nOperationCount = parser.nOperations;
		return parser.eError;
	}
	pOutput->fValue = fValue;
	pOutput->nErrorOffset = 0;
	pOutput->nOperationCount = parser.nOperations;
	return SIREditorNumericExpressionResult::Ok;
}
