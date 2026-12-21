/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
===========================================================================
*/

#include "SIREditorSearchService.h"
#include <string.h>
#include <time.h>

SIREditorSearchService::SIREditorSearchService( void ) noexcept
	: m_nProjectEpoch( 0 ),
	  m_nProviderGeneration( 1 ),
	  m_nNextRequestId( 1 ),
	  m_nActiveRequestId( 0 ),
	  m_nActiveRevision( 0 ),
	  m_pHits( nullptr ),
	  m_nCapacity( 0 ),
	  m_nHitCount( 0 ),
	  m_bComplete( false )
{
}

SIREditorServiceResult SIREditorSearchService::initialize( uint64_t nProjectEpoch, SIREditorSearchHit *pHits, uint32_t nCapacity ) noexcept
{
	if ( m_pHits != nullptr || nProjectEpoch == 0 || pHits == nullptr || nCapacity == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_nProjectEpoch = nProjectEpoch;
	m_nProviderGeneration = 1;
	m_nNextRequestId = 1;
	m_nActiveRequestId = 0;
	m_nActiveRevision = 0;
	m_pHits = pHits;
	m_nCapacity = nCapacity;
	m_nHitCount = 0;
	m_bComplete = false;
	memset( pHits, 0, sizeof( *pHits ) * nCapacity );
	return SIREditorServiceResult::Ok;
}

void SIREditorSearchService::shutdown( void ) noexcept
{
	m_nProjectEpoch = 0;
	m_nProviderGeneration = 1;
	m_nNextRequestId = 1;
	m_nActiveRequestId = 0;
	m_nActiveRevision = 0;
	m_pHits = nullptr;
	m_nCapacity = 0;
	m_nHitCount = 0;
	m_bComplete = false;
}

namespace
{
enum class SearchFieldKind : uint8_t
{
	Text,
	FoldedText,
	Size,
	Dimension,
	Date,
	Flag
};

struct SearchField
{
	const char *pszName;
	SearchFieldKind eKind;
	SIREditorSearchOperator eDefaultOperator;
};

const SearchField g_SearchFields[] = { { "any", SearchFieldKind::Text, SIREditorSearchOperator::Contains },
	{ "text", SearchFieldKind::Text, SIREditorSearchOperator::Contains },
	{ "name", SearchFieldKind::Text, SIREditorSearchOperator::Contains },
	{ "path", SearchFieldKind::Text, SIREditorSearchOperator::Contains },
	{ "type", SearchFieldKind::FoldedText, SIREditorSearchOperator::Exact },
	{ "tag", SearchFieldKind::Text, SIREditorSearchOperator::Exact },
	{ "size", SearchFieldKind::Size, SIREditorSearchOperator::Exact },
	{ "width", SearchFieldKind::Dimension, SIREditorSearchOperator::Exact },
	{ "height", SearchFieldKind::Dimension, SIREditorSearchOperator::Exact },
	{ "modified", SearchFieldKind::Date, SIREditorSearchOperator::Exact },
	{ "import", SearchFieldKind::FoldedText, SIREditorSearchOperator::Exact },
	{ "is", SearchFieldKind::Flag, SIREditorSearchOperator::Exact } };

bool sirSearchSpace( char c ) noexcept
{
	return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool sirSearchDigit( char c ) noexcept
{
	return c >= '0' && c <= '9';
}

char sirSearchLower( char c ) noexcept
{
	return c >= 'A' && c <= 'Z' ? static_cast<char>( c - 'A' + 'a' ) : c;
}

bool sirSearchEquals( const char *pText, size_t nLength, const char *pszLower ) noexcept
{
	if ( nLength != strlen( pszLower ) ) {
		return false;
	}
	for ( size_t i = 0; i < nLength; ++i ) {
		if ( sirSearchLower( pText[i] ) != pszLower[i] ) {
			return false;
		}
	}
	return true;
}

const SearchField *sirFindSearchField( const char *pText, size_t nLength ) noexcept
{
	for ( const SearchField& field : g_SearchFields ) {
		if ( sirSearchEquals( pText, nLength, field.pszName ) ) {
			return &field;
		}
	}
	return nullptr;
}

bool sirSearchOperatorStart( const char *pText ) noexcept
{
	const char c = *pText;
	return c == ':' || c == '=' || c == '<' || c == '>' || ( ( c == '^' || c == '~' || c == '!' ) && pText[1] == '=' );
}

SIREditorServiceResult sirSearchError( SIREditorSearchParseError *pError, SIREditorSearchParseErrorCode eCode, size_t nOffset ) noexcept
{
	if ( pError != nullptr ) {
		*pError = { eCode, static_cast<uint32_t>( nOffset ) };
	}
	switch ( eCode ) {
	case SIREditorSearchParseErrorCode::QueryTooLong:
	case SIREditorSearchParseErrorCode::TooManyTokens:
	case SIREditorSearchParseErrorCode::ValueTooLong:
		return SIREditorServiceResult::CapacityExceeded;
	case SIREditorSearchParseErrorCode::UnknownField:
	case SIREditorSearchParseErrorCode::UnsupportedOperator:
		return SIREditorServiceResult::Unsupported;
	default:
		return SIREditorServiceResult::InvalidArgument;
	}
}

SIREditorSearchParseErrorCode sirReadSearchValue( const char *pszText, size_t& i, char *pszValue, size_t nCapacity ) noexcept
{
	const bool bQuoted = pszText[i] == '"';
	size_t nCount = 0;
	const size_t nBegin = i;
	if ( bQuoted ) {
		++i;
	}
	while ( pszText[i] != '\0' ) {
		char c = pszText[i];
		if ( bQuoted ) {
			if ( c == '"' ) {
				break;
			}
			if ( c == '\\' && ( pszText[i + 1] == '"' || pszText[i + 1] == '\\' ) ) {
				c = pszText[++i];
			}
		} else {
			if ( sirSearchSpace( c ) ) {
				break;
			}
			if ( c == '"' ) {
				return SIREditorSearchParseErrorCode::UnexpectedCharacter;
			}
		}
		if ( nCount == nCapacity - 1 ) {
			return SIREditorSearchParseErrorCode::ValueTooLong;
		}
		pszValue[nCount++] = c;
		++i;
	}
	if ( bQuoted ) {
		if ( pszText[i] != '"' ) {
			i = nBegin;
			return SIREditorSearchParseErrorCode::UnterminatedQuote;
		}
		++i;
		if ( pszText[i] != '\0' && !sirSearchSpace( pszText[i] ) ) {
			return SIREditorSearchParseErrorCode::UnexpectedCharacter;
		}
	}
	if ( nCount == 0 ) {
		i = nBegin;
		return SIREditorSearchParseErrorCode::MissingValue;
	}
	pszValue[nCount] = '\0';
	return SIREditorSearchParseErrorCode::None;
}

bool sirReadSearchUnsigned( const char *& pText, uint64_t& nValue ) noexcept
{
	if ( !sirSearchDigit( *pText ) ) {
		return false;
	}
	nValue = 0;
	while ( sirSearchDigit( *pText ) ) {
		const uint64_t nDigit = static_cast<uint64_t>( *pText - '0' );
		if ( nValue > ( UINT64_MAX - nDigit ) / 10 ) {
			return false;
		}
		nValue = nValue * 10 + nDigit;
		++pText;
	}
	return true;
}

bool sirReadSearchSize( const char *pszText, uint64_t& nValue ) noexcept
{
	if ( !sirReadSearchUnsigned( pszText, nValue ) ) {
		return false;
	}
	const size_t nLength = strlen( pszText );
	if ( nLength == 0 || sirSearchEquals( pszText, nLength, "b" ) ) {
		return true;
	}
	const char cPrefix = sirSearchLower( pszText[0] );
	const char prefixes[] = "kmgtpe";
	const char *pPrefix = strchr( prefixes, cPrefix );
	if ( pPrefix == nullptr ) {
		return false;
	}
	const bool bBinary = sirSearchEquals( pszText + 1, nLength - 1, "ib" );
	if ( !bBinary && !sirSearchEquals( pszText + 1, nLength - 1, "b" ) ) {
		return false;
	}
	const uint64_t nBase = bBinary ? 1024 : 1000;
	for ( const char *p = prefixes; p <= pPrefix; ++p ) {
		if ( nValue > UINT64_MAX / nBase ) {
			return false;
		}
		nValue *= nBase;
	}
	return true;
}

bool sirReadSearchDate( const char *pszText, uint64_t& nValue ) noexcept
{
	if ( strlen( pszText ) != 10 || pszText[4] != '-' || pszText[7] != '-' ) {
		return false;
	}
	const char *p = pszText;
	uint64_t nYear = 0, nMonth = 0, nDay = 0;
	if ( !sirReadSearchUnsigned( p, nYear ) || p != pszText + 4 || nYear == 0 ) {
		return false;
	}
	++p;
	if ( !sirReadSearchUnsigned( p, nMonth ) || p != pszText + 7 || nMonth < 1 || nMonth > 12 ) {
		return false;
	}
	++p;
	if ( !sirReadSearchUnsigned( p, nDay ) || p != pszText + 10 || nDay == 0 ) {
		return false;
	}
	const uint8_t daysPerMonth[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	const bool bLeapYear = nYear % 4 == 0 && ( nYear % 100 != 0 || nYear % 400 == 0 );
	const uint64_t nMaxDay = daysPerMonth[nMonth - 1] + ( nMonth == 2 && bLeapYear ? 1 : 0 );
	if ( nDay > nMaxDay ) {
		return false;
	}
	nValue = nYear * 10000 + nMonth * 100 + nDay;
	return true;
}

bool sirSetSearchLiteral( SearchFieldKind eKind, SIREditorSearchToken& token ) noexcept
{
	switch ( eKind ) {
	case SearchFieldKind::Size:
		token.eLiteral = SIREditorSearchLiteral::Unsigned;
		return sirReadSearchSize( token.szValue, token.nLiteral );
	case SearchFieldKind::Dimension: {
		token.eLiteral = SIREditorSearchLiteral::Unsigned;
		const char *pValue = token.szValue;
		return sirReadSearchUnsigned( pValue, token.nLiteral ) && *pValue == '\0' && token.nLiteral <= UINT32_MAX;
	}
	case SearchFieldKind::Date:
		if ( strcmp( token.szValue, "today" ) == 0 ) {
			token.eLiteral = SIREditorSearchLiteral::Today;
			return true;
		}
		token.eLiteral = SIREditorSearchLiteral::Date;
		return sirReadSearchDate( token.szValue, token.nLiteral );
	case SearchFieldKind::Flag:
		token.eLiteral = SIREditorSearchLiteral::Flag;
		if ( strcmp( token.szValue, "pinned" ) == 0 ) {
			token.eFlag = SIREditorSearchFlag::Pinned;
		} else if ( strcmp( token.szValue, "symlink" ) == 0 ) {
			token.eFlag = SIREditorSearchFlag::Symlink;
		} else if ( strcmp( token.szValue, "unused" ) == 0 ) {
			token.eFlag = SIREditorSearchFlag::Unused;
		} else {
			return false;
		}
		return true;
	default:
		return true;
	}
}

bool sirSearchLocalDate( uint64_t& nDate ) noexcept
{
	const time_t now = time( nullptr );
	if ( now == static_cast<time_t>( -1 ) ) {
		return false;
	}
	struct tm local = {};
#if defined( _WIN32 )
	if ( localtime_s( &local, &now ) != 0 ) {
		return false;
	}
#else
	if ( localtime_r( &now, &local ) == nullptr ) {
		return false;
	}
#endif
	nDate = ( local.tm_year + 1900 ) * 10000ULL + ( local.tm_mon + 1 ) * 100ULL + local.tm_mday;
	return true;
}
}

SIREditorServiceResult SIREditorSearchService::parse( const char *pszText, SIREditorSearchQuery& query, SIREditorSearchParseError *pError ) const noexcept
{
	if ( pError != nullptr ) {
		*pError = {};
	}
	if ( pszText == nullptr ) {
		return sirSearchError( pError, SIREditorSearchParseErrorCode::NullInput, 0 );
	}
	SIREditorSearchQuery staged = {};
	const size_t nLength = strlen( pszText );
	if ( nLength >= sizeof( staged.szNormalized ) ) {
		return sirSearchError( pError, SIREditorSearchParseErrorCode::QueryTooLong, sizeof( staged.szNormalized ) - 1 );
	}

	size_t i = 0;
	size_t nNormalized = 0;
	while ( i < nLength ) {
		while ( sirSearchSpace( pszText[i] ) ) {
			++i;
		}
		if ( i == nLength ) {
			break;
		}
		if ( staged.nTokenCount == sizeof( staged.tokens ) / sizeof( staged.tokens[0] ) ) {
			return sirSearchError( pError, SIREditorSearchParseErrorCode::TooManyTokens, i );
		}

		SIREditorSearchToken& token = staged.tokens[staged.nTokenCount];
		const size_t nTokenBegin = i;
		token.nOffset = static_cast<uint32_t>( nTokenBegin );
		if ( pszText[i] == '-' ) {
			token.bNegated = true;
			++i;
		}
		const size_t nFieldBegin = i;
		while ( pszText[i] != '\0' && pszText[i] != '"' && !sirSearchSpace( pszText[i] ) && !sirSearchOperatorStart( pszText + i ) ) {
			++i;
		}

		const size_t nOperator = i;
		const bool bExplicitField = sirSearchOperatorStart( pszText + i );
		const SearchField *pField = &g_SearchFields[0];
		token.eOperator = pField->eDefaultOperator;
		if ( bExplicitField ) {
			if ( i == nFieldBegin ) {
				return sirSearchError( pError, SIREditorSearchParseErrorCode::MissingField, i );
			}
			pField = sirFindSearchField( pszText + nFieldBegin, i - nFieldBegin );
			if ( pField == nullptr ) {
				return sirSearchError( pError, SIREditorSearchParseErrorCode::UnknownField, nFieldBegin );
			}

			const char cOperator = pszText[i++];
			const bool bInclusive = pszText[i] == '=';
			switch ( cOperator ) {
			case ':':
				token.eOperator = pField->eDefaultOperator;
				break;
			case '=':
				token.eOperator = SIREditorSearchOperator::Exact;
				break;
			case '^':
				token.eOperator = SIREditorSearchOperator::Prefix;
				++i;
				break;
			case '~':
				token.eOperator = SIREditorSearchOperator::Contains;
				++i;
				break;
			case '<':
				token.eOperator = bInclusive ? SIREditorSearchOperator::LessEqual : SIREditorSearchOperator::Less;
				if ( bInclusive ) {
					++i;
				}
				break;
			case '>':
				token.eOperator = bInclusive ? SIREditorSearchOperator::GreaterEqual : SIREditorSearchOperator::Greater;
				if ( bInclusive ) {
					++i;
				}
				break;
			default:
				return sirSearchError( pError, SIREditorSearchParseErrorCode::UnsupportedOperator, nOperator );
			}

			const bool bOrdered = token.eOperator >= SIREditorSearchOperator::Less;
			const bool bNumeric =
				pField->eKind == SearchFieldKind::Size || pField->eKind == SearchFieldKind::Dimension || pField->eKind == SearchFieldKind::Date;
			const bool bPartial = token.eOperator == SIREditorSearchOperator::Prefix || token.eOperator == SIREditorSearchOperator::Contains;
			if ( ( bOrdered && !bNumeric ) || ( bPartial && ( bNumeric || pField->eKind == SearchFieldKind::Flag ) ) ) {
				return sirSearchError( pError, SIREditorSearchParseErrorCode::UnsupportedOperator, nOperator );
			}
			if ( sirSearchOperatorStart( pszText + i ) ) {
				return sirSearchError( pError, SIREditorSearchParseErrorCode::UnexpectedCharacter, i );
			}
		} else {
			i = nFieldBegin;
		}

		const size_t nValueBegin = i;
		const SIREditorSearchParseErrorCode eValue = sirReadSearchValue( pszText, i, token.szValue, sizeof( token.szValue ) );
		if ( eValue != SIREditorSearchParseErrorCode::None ) {
			return sirSearchError( pError, eValue, i );
		}
		const bool bFold = pField->eKind == SearchFieldKind::FoldedText || pField->eKind == SearchFieldKind::Flag || pField->eKind == SearchFieldKind::Date;
		if ( bFold ) {
			for ( char *p = token.szValue; *p != '\0'; ++p ) {
				*p = sirSearchLower( *p );
			}
		}
		if ( !sirSetSearchLiteral( pField->eKind, token ) ) {
			return sirSearchError( pError, SIREditorSearchParseErrorCode::InvalidValue, nValueBegin );
		}

		strcpy( token.szField, strcmp( pField->pszName, "text" ) == 0 ? "any" : pField->pszName );
		if ( nNormalized != 0 ) {
			staged.szNormalized[nNormalized++] = ' ';
		}
		for ( size_t j = nTokenBegin; j < i; ++j ) {
			const bool bField = bExplicitField && j >= nFieldBegin && j < nOperator;
			staged.szNormalized[nNormalized++] = bField || ( bFold && j >= nValueBegin ) ? sirSearchLower( pszText[j] ) : pszText[j];
		}
		++staged.nTokenCount;
	}

	staged.bValid = true;
	query = staged;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorSearchService::start(
	const SIREditorSearchQuery& query,
	uint32_t nScope,
	uint32_t nLimit,
	uint64_t nSourceRevision,
	SIREditorSearchRequest& request
) noexcept
{
	if ( m_pHits == nullptr || !query.bValid || nLimit == 0 || nLimit > m_nCapacity ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( m_nNextRequestId == 0 ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	if ( query.nTokenCount > sizeof( query.tokens ) / sizeof( query.tokens[0] ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	SIREditorSearchRequest staged = {};
	staged.query = query;
	uint64_t nToday = 0;
	for ( uint32_t i = 0; i < staged.query.nTokenCount; ++i ) {
		SIREditorSearchToken& token = staged.query.tokens[i];
		if ( token.eLiteral != SIREditorSearchLiteral::Today ) {
			continue;
		}
		if ( nToday == 0 && !sirSearchLocalDate( nToday ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		token.eLiteral = SIREditorSearchLiteral::Date;
		token.nLiteral = nToday;
	}
	staged.nProjectEpoch = m_nProjectEpoch;
	staged.nProviderGeneration = m_nProviderGeneration;
	staged.nRequestId = m_nNextRequestId++;
	staged.nSourceRevision = nSourceRevision;
	staged.nScope = nScope;
	staged.nLimit = nLimit;
	m_nActiveRequestId = staged.nRequestId;
	m_nActiveRevision = nSourceRevision;
	m_nHitCount = 0;
	m_bComplete = false;
	memset( m_pHits, 0, sizeof( *m_pHits ) * m_nCapacity );
	request = staged;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorSearchService::cancel( uint64_t nRequestId ) noexcept
{
	if ( nRequestId == 0 || nRequestId != m_nActiveRequestId ) {
		return SIREditorServiceResult::Stale;
	}
	if ( m_nProviderGeneration == UINT64_MAX ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	++m_nProviderGeneration;
	m_nActiveRequestId = 0;
	m_nHitCount = 0;
	m_bComplete = false;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorSearchService::accept( const SIREditorSearchResult& result ) noexcept
{
	if ( m_pHits == nullptr || result.pHits == nullptr && result.nHitCount != 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( result.nProjectEpoch != m_nProjectEpoch || result.nProviderGeneration != m_nProviderGeneration || result.nRequestId != m_nActiveRequestId ||
		 result.nSourceRevision != m_nActiveRevision ) {
		return SIREditorServiceResult::Stale;
	}
	if ( result.nHitCount > m_nCapacity ) {
		return SIREditorServiceResult::CapacityExceeded;
	}
	for ( uint32_t i = 0; i < result.nHitCount; ++i ) {
		if ( !result.pHits[i].bOccupied ) {
			return SIREditorServiceResult::InvalidArgument;
		}
	}
	if ( result.nHitCount != 0 ) {
		memcpy( m_pHits, result.pHits, sizeof( *m_pHits ) * result.nHitCount );
	}
	m_nHitCount = result.nHitCount;
	m_bComplete = result.bComplete;
	return result.eResult;
}

const SIREditorSearchHit *SIREditorSearchService::results( uint32_t *pOutCount, bool *pOutComplete ) const noexcept
{
	if ( pOutCount != nullptr ) {
		*pOutCount = m_nHitCount;
	}
	if ( pOutComplete != nullptr ) {
		*pOutComplete = m_bComplete;
	}
	return m_pHits;
}

uint64_t SIREditorSearchService::getProviderGeneration( void ) const noexcept
{
	return m_nProviderGeneration;
}
