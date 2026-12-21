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

#include <Core/Algorithms/SIRStringBuilder.h>
#include <Core/Algorithms/SIRStringOps.h>

SIRStringBuilder::SIRStringBuilder( char *pszStorage, uint32_t nCapacity ) noexcept
	: m_pszStorage( pszStorage ),
	  m_nCapacity( pszStorage == nullptr ? 0 : nCapacity )
{
	clear();
}

bool SIRStringBuilder::tryAppendUnsigned( uint64_t nValue ) noexcept
{
	static constexpr uint64_t nPowers[]{ 1,
		10,
		100,
		1000,
		10000,
		100000,
		1000000,
		10000000,
		100000000,
		1000000000,
		UINT64_C( 10000000000 ),
		UINT64_C( 100000000000 ),
		UINT64_C( 1000000000000 ),
		UINT64_C( 10000000000000 ),
		UINT64_C( 100000000000000 ),
		UINT64_C( 1000000000000000 ),
		UINT64_C( 10000000000000000 ),
		UINT64_C( 100000000000000000 ),
		UINT64_C( 1000000000000000000 ),
		UINT64_C( 10000000000000000000 ) };
	uint32_t iLow = 0;
	uint32_t iHigh = 20;
	while ( iLow + 1 < iHigh ) {
		const uint32_t iMiddle = iLow + ( iHigh - iLow ) / 2;
		if ( nValue >= nPowers[iMiddle] ) {
			iLow = iMiddle;
		} else {
			iHigh = iMiddle;
		}
	}
	const uint32_t nDigits = iLow + 1;
	if ( nDigits > getRemainingCapacity() ) {
		return false;
	}
	char *pEnd = m_pszStorage + m_nLength + nDigits;
	static constexpr char szPairs[] = "000102030405060708091011121314151617181920212223242526272829303132333435363738394041424344454647484950515253545556575859"
									  "60616263646566676869707172737475767778798081828384858687888990919293949596979899";
	while ( nValue >= 100 ) {
		const uint64_t nQuotient = nValue / 100;
		const uint32_t iPair = static_cast<uint32_t>( nValue - nQuotient * 100 ) * 2;
		pEnd -= 2;
		memcpy( pEnd, szPairs + iPair, 2 );
		nValue = nQuotient;
	}
	if ( nValue >= 10 ) {
		pEnd -= 2;
		memcpy( pEnd, szPairs + nValue * 2, 2 );
	} else {
		*--pEnd = static_cast<char>( '0' + nValue );
	}
	m_nLength += nDigits;
	m_pszStorage[m_nLength] = '\0';
	return true;
}

bool SIRStringBuilder::tryAppendBatch( const SIRStringView *pViews, uint32_t nCount ) noexcept
{
	if ( pViews == nullptr && nCount != 0 ) {
		return false;
	}
	if ( m_nCapacity == 0 ) {
		return false;
	}
	if ( nCount > std::numeric_limits<uint32_t>::max() / sizeof( SIRStringView ) ) {
		return false;
	}
	if ( nCount == 1 ) {
		const SIRStringView view = pViews[0];
		if ( !SIRStringOps::isValid( view ) || view.getSize() > getRemainingCapacity() ) {
			return false;
		}
		const SIRStringView destination{ m_pszStorage + m_nLength, view.getSize() + 1 };
		const SIRStringView descriptors{ reinterpret_cast<const char *>( pViews ), sizeof( SIRStringView ) };
		if ( SIRStringOps::overlaps( destination, view ) || SIRStringOps::overlaps( destination, descriptors ) ) {
			return false;
		}
		if ( view.getSize() != 0 ) {
			memcpy( m_pszStorage + m_nLength, view.getData(), view.getSize() );
		}
		m_nLength += view.getSize();
		m_pszStorage[m_nLength] = '\0';
		return true;
	}
	uint32_t nTotal = 0;
	const uint32_t nAvailable = getRemainingCapacity();
	for ( uint32_t iView = 0; iView < nCount; ++iView ) {
		if ( !SIRStringOps::isValid( pViews[iView] ) ) {
			return false;
		}
		if ( pViews[iView].getSize() > nAvailable - nTotal ) {
			return false;
		}
		nTotal += pViews[iView].getSize();
	}
	const SIRStringView destination{ m_pszStorage + m_nLength, nTotal + 1 };
	for ( uint32_t iView = 0; iView < nCount; ++iView ) {
		if ( SIRStringOps::overlaps( destination, pViews[iView] ) ) {
			return false;
		}
	}
	if ( SIRStringOps::overlaps( destination, { reinterpret_cast<const char *>( pViews ), static_cast<uint32_t>( nCount * sizeof( SIRStringView ) ) } ) ) {
		return false;
	}
	for ( uint32_t iView = 0; iView < nCount; ++iView ) {
		if ( pViews[iView].getSize() != 0 ) {
			memcpy( m_pszStorage + m_nLength, pViews[iView].getData(), pViews[iView].getSize() );
		}
		m_nLength += pViews[iView].getSize();
	}
	m_pszStorage[m_nLength] = '\0';
	return true;
}

bool SIRStringBuilder::tryAppendGenerated( uint32_t nBytes, void ( *pfnWrite )( char *, uint32_t, void * ) noexcept, void *pContext ) noexcept
{
	if ( pfnWrite == nullptr ) {
		return false;
	}
	if ( m_nCapacity == 0 || nBytes > getRemainingCapacity() ) {
		return false;
	}
	pfnWrite( m_pszStorage + m_nLength, nBytes, pContext );
	m_nLength += nBytes;
	m_pszStorage[m_nLength] = '\0';
	return true;
}

void SIRStringBuilder::appendTruncated( SIRStringView text ) noexcept
{
	static_cast<void>( tryAppend( text.substr( 0, getRemainingCapacity() ) ) );
}

void SIRStringBuilder::appendRepeated( char nByte, uint32_t nCount ) noexcept
{
	const uint32_t nRemaining = getRemainingCapacity();
	nCount = nCount < nRemaining ? nCount : nRemaining;
	if ( nCount != 0 ) {
		memset( m_pszStorage + m_nLength, nByte, nCount );
		m_nLength += nCount;
		m_pszStorage[m_nLength] = '\0';
	}
}

void SIRStringBuilder::appendNumber( uint64_t nValue, uint8_t nBase ) noexcept
{
	char szNumber[64];
	const std::to_chars_result result = std::to_chars( szNumber, szNumber + sizeof( szNumber ), nValue, nBase );
	if ( result.ec == std::errc{} ) {
		appendTruncated( { szNumber, static_cast<uint32_t>( result.ptr - szNumber ) } );
	}
}

class SIRBoundedFormat final
{
public:
	explicit SIRBoundedFormat( void ) = delete;
	explicit SIRBoundedFormat( const SIRBoundedFormat& ) = delete;
	explicit SIRBoundedFormat( SIRBoundedFormat&& ) = delete;

	SIRBoundedFormat& operator=( const SIRBoundedFormat& ) = delete;
	SIRBoundedFormat& operator=( SIRBoundedFormat&& ) = delete;

	static void append( SIRStringBuilder& output, const char *pszFormat, va_list& args ) noexcept;

private:
	enum class SIRLength : uint8_t
	{
		LengthDefault,
		LengthHh,
		LengthH,
		LengthL,
		LengthLl,
		LengthJ,
		LengthZ,
		LengthT
	};

	enum class SIRFormatFlag : uint8_t
	{
		FormatLeft = 1,
		FormatPlus = 2,
		FormatSpace = 4,
		FormatZero = 8,
		FormatAlternate = 16
	};

	struct SIRFormat
	{
		SIRLength eLength;
		uint8_t nFlags;
		uint32_t nWidth;
		int32_t nPrecision;
		char nConversion;
	};

	struct SIRField
	{
		const char *pText;
		uint32_t nSize;
		uint32_t nZeros;
		char szPrefix[4];
	};

	static constexpr int32_t s_nMaxWidth = 384;
	static constexpr int32_t s_nMaxFloatPrecision = 64;

	[[nodiscard]] static bool hasFlag( const SIRFormat& format, SIRFormatFlag eFlag ) noexcept;
	[[nodiscard]] static SIRFormat parseFormat( const char *& pCursor, va_list& args ) noexcept;
	[[nodiscard]] static int32_t parseNumber( const char *& pCursor ) noexcept;
	[[nodiscard]] static int64_t readSigned( SIRLength eLength, va_list& args ) noexcept;
	[[nodiscard]] static uint64_t readUnsigned( SIRLength eLength, va_list& args ) noexcept;
	static void writeField( SIRStringBuilder& output, const SIRFormat& format, const SIRField& field ) noexcept;
	static void formatInteger( SIRStringBuilder& output, SIRFormat format, va_list& args ) noexcept;
	[[nodiscard]] static bool formatFloat( SIRStringBuilder& output, const SIRFormat& format, va_list& args ) noexcept;
	[[nodiscard]] static bool formatField( SIRStringBuilder& output, const SIRFormat& format, va_list& args ) noexcept;
};

bool SIRBoundedFormat::hasFlag( const SIRFormat& format, const SIRFormatFlag eFlag ) noexcept
{
	return ( format.nFlags & static_cast<uint8_t>( eFlag ) ) != 0;
}

int32_t SIRBoundedFormat::parseNumber( const char *& pCursor ) noexcept
{
	int32_t nValue = 0;
	while ( *pCursor >= '0' && *pCursor <= '9' ) {
		const int32_t nNext = nValue * 10 + ( *pCursor++ - '0' );
		nValue = nNext > s_nMaxWidth ? s_nMaxWidth : nNext;
	}
	return nValue;
}

SIRBoundedFormat::SIRFormat SIRBoundedFormat::parseFormat( const char *& pCursor, va_list& args ) noexcept
{
	SIRFormat format{};
	format.nPrecision = -1;
	for ( bool bFlags = true; bFlags; ) {
		switch ( *pCursor ) {
		case '-':
			format.nFlags |= static_cast<uint8_t>( SIRFormatFlag::FormatLeft );
			break;
		case '+':
			format.nFlags |= static_cast<uint8_t>( SIRFormatFlag::FormatPlus );
			break;
		case ' ':
			format.nFlags |= static_cast<uint8_t>( SIRFormatFlag::FormatSpace );
			break;
		case '0':
			format.nFlags |= static_cast<uint8_t>( SIRFormatFlag::FormatZero );
			break;
		case '#':
			format.nFlags |= static_cast<uint8_t>( SIRFormatFlag::FormatAlternate );
			break;
		default:
			bFlags = false;
			continue;
		}
		++pCursor;
	}
	if ( *pCursor == '*' ) {
		++pCursor;
		const int64_t nWidth = va_arg( args, int32_t );
		if ( nWidth < 0 ) {
			format.nFlags |= static_cast<uint8_t>( SIRFormatFlag::FormatLeft );
		}
		const int64_t nMagnitude = nWidth < 0 ? -nWidth : nWidth;
		format.nWidth = static_cast<uint32_t>( nMagnitude > s_nMaxWidth ? s_nMaxWidth : nMagnitude );
	} else {
		format.nWidth = static_cast<uint32_t>( parseNumber( pCursor ) );
	}
	if ( *pCursor == '.' ) {
		++pCursor;
		if ( *pCursor == '*' ) {
			++pCursor;
			const int32_t nPrecision = va_arg( args, int32_t );
			format.nPrecision = nPrecision > s_nMaxWidth ? s_nMaxWidth : nPrecision;
		} else {
			format.nPrecision = parseNumber( pCursor );
		}
	}
	switch ( *pCursor ) {
	case 'h':
		++pCursor;
		format.eLength = SIRLength::LengthH;
		if ( *pCursor == 'h' ) {
			++pCursor;
			format.eLength = SIRLength::LengthHh;
		}
		break;
	case 'l':
		++pCursor;
		format.eLength = SIRLength::LengthL;
		if ( *pCursor == 'l' ) {
			++pCursor;
			format.eLength = SIRLength::LengthLl;
		}
		break;
	case 'j':
		++pCursor;
		format.eLength = SIRLength::LengthJ;
		break;
	case 'z':
		++pCursor;
		format.eLength = SIRLength::LengthZ;
		break;
	case 't':
		++pCursor;
		format.eLength = SIRLength::LengthT;
		break;
	default:
		break;
	}
	format.nConversion = *pCursor;
	if ( *pCursor != '\0' ) {
		++pCursor;
	}
	return format;
}

int64_t SIRBoundedFormat::readSigned( const SIRLength eLength, va_list& args ) noexcept
{
	// The ellipsis requires the native printf ABI types even when, for
	// example, native long and the fixed-width type have the same size.
	switch ( eLength ) {
	case SIRLength::LengthHh:
		return static_cast<int8_t>( va_arg( args, int32_t ) );
	case SIRLength::LengthH:
		return static_cast<int16_t>( va_arg( args, int32_t ) );
	case SIRLength::LengthL:
		return va_arg( args, decltype( 0L ) );
	case SIRLength::LengthLl:
		return va_arg( args, decltype( 0LL ) );
	case SIRLength::LengthJ:
		return va_arg( args, intmax_t );
	case SIRLength::LengthZ:
		return va_arg( args, std::make_signed_t<size_t> );
	case SIRLength::LengthT:
		return va_arg( args, ptrdiff_t );
	default:
		return va_arg( args, int32_t );
	}
}

uint64_t SIRBoundedFormat::readUnsigned( const SIRLength eLength, va_list& args ) noexcept
{
	switch ( eLength ) {
	case SIRLength::LengthHh:
		return static_cast<uint8_t>( va_arg( args, int32_t ) );
	case SIRLength::LengthH:
		return static_cast<uint16_t>( va_arg( args, int32_t ) );
	case SIRLength::LengthL:
		return va_arg( args, decltype( 0UL ) );
	case SIRLength::LengthLl:
		return va_arg( args, decltype( 0ULL ) );
	case SIRLength::LengthJ:
		return va_arg( args, uintmax_t );
	case SIRLength::LengthZ:
		return va_arg( args, size_t );
	case SIRLength::LengthT:
		return va_arg( args, std::make_unsigned_t<ptrdiff_t> );
	default:
		return va_arg( args, uint32_t );
	}
}

void SIRBoundedFormat::writeField( SIRStringBuilder& output, const SIRFormat& format, const SIRField& field ) noexcept
{
	const uint32_t nPrefix = static_cast<uint32_t>( strlen( field.szPrefix ) );
	const uint32_t nTotal = nPrefix + field.nZeros + field.nSize;
	const uint32_t nPadding = format.nWidth > nTotal ? format.nWidth - nTotal : 0;
	const bool bLeft = hasFlag( format, SIRFormatFlag::FormatLeft );
	const bool bZero = hasFlag( format, SIRFormatFlag::FormatZero );
	if ( !bLeft && !bZero ) {
		output.appendRepeated( ' ', nPadding );
	}
	output.appendTruncated( SIRStringView::fromCString( field.szPrefix, nPrefix ) );
	if ( !bLeft && bZero ) {
		output.appendRepeated( '0', nPadding );
	}
	output.appendRepeated( '0', field.nZeros );
	output.appendTruncated( { field.pText, field.nSize } );
	if ( bLeft ) {
		output.appendRepeated( ' ', nPadding );
	}
}

void SIRBoundedFormat::formatInteger( SIRStringBuilder& output, SIRFormat format, va_list& args ) noexcept
{
	const char nConversion = format.nConversion;
	const bool bSigned = nConversion == 'd' || nConversion == 'i';
	const bool bPointer = nConversion == 'p';
	const bool bHex = bPointer || nConversion == 'x' || nConversion == 'X';
	const uint8_t nBase = bHex ? 16 : ( nConversion == 'o' ? 8 : 10 );
	uint64_t nValue = 0;
	SIRField field{};
	if ( bSigned ) {
		const int64_t nSigned = readSigned( format.eLength, args );
		nValue = static_cast<uint64_t>( nSigned );
		if ( nSigned < 0 ) {
			nValue = UINT64_C( 0 ) - nValue;
			field.szPrefix[0] = '-';
		} else if ( hasFlag( format, SIRFormatFlag::FormatPlus ) ) {
			field.szPrefix[0] = '+';
		} else if ( hasFlag( format, SIRFormatFlag::FormatSpace ) ) {
			field.szPrefix[0] = ' ';
		}
	} else if ( bPointer ) {
		nValue = reinterpret_cast<uintptr_t>( va_arg( args, void * ) ); // Native printf pointer representation.
	} else {
		nValue = readUnsigned( format.eLength, args );
	}
	char szDigits[32]{};
	const std::to_chars_result result = std::to_chars( szDigits, szDigits + sizeof( szDigits ), nValue, nBase );
	field.pText = szDigits;
	if ( nValue != 0 || format.nPrecision != 0 || bPointer ) {
		field.nSize = static_cast<uint32_t>( result.ptr - szDigits );
	}
	if ( nConversion == 'X' ) {
		for ( uint32_t i = 0; i < field.nSize; ++i ) {
			if ( szDigits[i] >= 'a' && szDigits[i] <= 'f' ) {
				szDigits[i] = static_cast<char>( szDigits[i] - 'a' + 'A' );
			}
		}
	}
	if ( bPointer || ( bHex && nValue != 0 && hasFlag( format, SIRFormatFlag::FormatAlternate ) ) ) {
		field.szPrefix[0] = '0';
		field.szPrefix[1] = nConversion == 'X' ? 'X' : 'x';
	}
	if ( format.nPrecision >= 0 ) {
		format.nFlags &= static_cast<uint8_t>( ~static_cast<uint8_t>( SIRFormatFlag::FormatZero ) );
		const uint32_t nPrecision = static_cast<uint32_t>( format.nPrecision );
		field.nZeros = nPrecision > field.nSize ? nPrecision - field.nSize : 0;
	}
	if ( nBase == 8 && field.nZeros == 0 && hasFlag( format, SIRFormatFlag::FormatAlternate ) ) {
		if ( nValue != 0 || field.nSize == 0 ) {
			field.nZeros = 1;
		}
	}
	writeField( output, format, field );
}

bool SIRBoundedFormat::formatFloat( SIRStringBuilder& output, const SIRFormat& format, va_list& args ) noexcept
{
	if ( format.eLength != SIRLength::LengthDefault && format.eLength != SIRLength::LengthL ) {
		return false;
	}
	const char nConversion = format.nConversion;
	const bool bUpper = nConversion >= 'A' && nConversion <= 'Z';
	const char nLower = bUpper ? static_cast<char>( nConversion - 'A' + 'a' ) : nConversion;
	// C varargs promote printf floating-point arguments to double.
	const double fValue = va_arg( args, double );
	const bool bNegative = std::signbit( fValue );
	const double fMagnitude = bNegative ? -fValue : fValue;
	std::chars_format eStyle = std::chars_format::general;
	if ( nLower == 'a' ) {
		eStyle = std::chars_format::hex;
	} else if ( nLower == 'e' ) {
		eStyle = std::chars_format::scientific;
	} else if ( nLower == 'f' ) {
		eStyle = std::chars_format::fixed;
	}
	int32_t nPrecision = format.nPrecision < 0 ? 6 : format.nPrecision;
	if ( nLower == 'g' && nPrecision == 0 ) {
		nPrecision = 1;
	}
	if ( nPrecision > s_nMaxFloatPrecision ) {
		nPrecision = s_nMaxFloatPrecision;
	}
	char szDigits[384]{};
	const std::to_chars_result result = nLower == 'a' && format.nPrecision < 0
											? std::to_chars( szDigits, szDigits + sizeof( szDigits ), fMagnitude, eStyle )
											: std::to_chars( szDigits, szDigits + sizeof( szDigits ), fMagnitude, eStyle, nPrecision );
	if ( result.ec != std::errc{} ) {
		return false;
	}
	SIRField field{};
	field.pText = szDigits;
	field.nSize = static_cast<uint32_t>( result.ptr - szDigits );
	uint32_t nPrefix = 0;
	if ( bNegative ) {
		field.szPrefix[nPrefix++] = '-';
	} else if ( hasFlag( format, SIRFormatFlag::FormatPlus ) ) {
		field.szPrefix[nPrefix++] = '+';
	} else if ( hasFlag( format, SIRFormatFlag::FormatSpace ) ) {
		field.szPrefix[nPrefix++] = ' ';
	}
	if ( nLower == 'a' && std::isfinite( fMagnitude ) ) {
		field.szPrefix[nPrefix++] = '0';
		field.szPrefix[nPrefix] = bUpper ? 'X' : 'x';
	}
	if ( bUpper ) {
		for ( uint32_t i = 0; i < field.nSize; ++i ) {
			if ( szDigits[i] >= 'a' && szDigits[i] <= 'z' ) {
				szDigits[i] = static_cast<char>( szDigits[i] - 'a' + 'A' );
			}
		}
	}
	writeField( output, format, field );
	return true;
}

bool SIRBoundedFormat::formatField( SIRStringBuilder& output, const SIRFormat& format, va_list& args ) noexcept
{
	switch ( format.nConversion ) {
	case 'd':
	case 'i':
	case 'u':
	case 'o':
	case 'x':
	case 'X':
	case 'p':
		formatInteger( output, format, args );
		return true;
	case 'a':
	case 'A':
	case 'e':
	case 'E':
	case 'f':
	case 'F':
	case 'g':
	case 'G':
		if ( hasFlag( format, SIRFormatFlag::FormatAlternate ) ) {
			return false;
		}
		return formatFloat( output, format, args );
	case 'c':
	case 's':
		if ( format.eLength != SIRLength::LengthDefault ) {
			return false;
		}
		break;
	default:
		return false;
	}
	SIRField field{};
	SIRFormat textFormat = format;
	textFormat.nFlags &= static_cast<uint8_t>( ~static_cast<uint8_t>( SIRFormatFlag::FormatZero ) );
	if ( format.nConversion == 'c' ) {
		const char nByte = static_cast<char>( va_arg( args, int32_t ) );
		field.pText = &nByte;
		field.nSize = 1;
		writeField( output, textFormat, field );
		return true;
	}
	field.pText = va_arg( args, const char * );
	if ( field.pText == nullptr ) {
		field.pText = "(null)";
	}
	const uint32_t nLimit = format.nPrecision < 0 ? output.getCapacity() : static_cast<uint32_t>( format.nPrecision );
	while ( field.nSize < nLimit && field.pText[field.nSize] != '\0' ) {
		++field.nSize;
	}
	writeField( output, textFormat, field );
	return true;
}

void SIRBoundedFormat::append( SIRStringBuilder& output, const char *pszFormat, va_list& args ) noexcept
{
	if ( pszFormat == nullptr ) {
		return;
	}
	// Use bounded conversions in place of CRT printf, which can allocate or
	// consult locale state. Unsupported directives end formatting before
	// reading their value, including positional, wide, long double and %n.
	const char *pCursor = pszFormat;
	while ( *pCursor != '\0' && output.getRemainingCapacity() != 0 ) {
		const char nByte = *pCursor++;
		if ( nByte != '%' ) {
			output.appendRepeated( nByte, 1 );
		} else if ( *pCursor == '%' ) {
			output.appendRepeated( *pCursor++, 1 );
		} else if ( !formatField( output, parseFormat( pCursor, args ), args ) ) {
			output.appendTruncated( SIRStringView::fromCString( "<unsupported format>" ) );
			break;
		}
	}
}

void SIRStringBuilder::appendFormatted( const char *pszFormat, va_list& args ) noexcept
{
	SIRBoundedFormat::append( *this, pszFormat, args );
}
