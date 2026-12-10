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

#include <Core/Hashing/SIRHashOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Strings/SIRStringOps.h>
#include <Core/SIMD/SIRSIMD.h>

bool SIRStringOps::isValid( SIRStringView view ) noexcept
{
	return view.getData() != nullptr || view.getSize() == 0;
}

bool SIRStringOps::overlaps( SIRStringView left, SIRStringView right ) noexcept
{
	return SIRMemoryOps::rangesOverlap( left.getData(), left.getSize(), right.getData(), right.getSize() );
}

bool SIRStringOps::copyTerminated( SIRStringView view, char *pszOutput, uint32_t nCapacity ) noexcept
{
	if ( !isValid( view ) || pszOutput == nullptr ) {
		return false;
	}
	if ( view.getSize() >= nCapacity ) {
		return false;
	}
	if ( view.getSize() != 0 ) {
		SIRMemoryOps::moveBytes( pszOutput, view.getData(), view.getSize() );
	}
	pszOutput[view.getSize()] = '\0';
	return true;
}

bool SIRStringOps::equals( SIRStringView left, SIRStringView right ) noexcept
{
	if ( left.getSize() != right.getSize() || !isValid( left ) || !isValid( right ) ) {
		return false;
	}
	return SIRMemoryOps::equalBytes( left.getData(), right.getData(), left.getSize() );
}

bool SIRStringOps::equalsAsciiInsensitive( SIRStringView left, SIRStringView right ) noexcept
{
	if ( left.getSize() != right.getSize() || !isValid( left ) || !isValid( right ) ) {
		return false;
	}
	if ( left.getSize() < 16 ) {
		for ( uint32_t i = 0; i < left.getSize(); ++i ) {
			if ( foldAscii( static_cast<uint8_t>( left.at( i ) ) ) != foldAscii( static_cast<uint8_t>( right.at( i ) ) ) ) {
				return false;
			}
		}
		return true;
	}
	return SIRSIMD::getKernels().equalsAsciiInsensitive(
		reinterpret_cast<const uint8_t *>( left.getData() ), reinterpret_cast<const uint8_t *>( right.getData() ), left.getSize()
	);
}

int SIRStringOps::compare( SIRStringView left, SIRStringView right ) noexcept
{
	const uint32_t nShared = left.getSize() < right.getSize() ? left.getSize() : right.getSize();
	const int nDifference = nShared != 0 ? memcmp( left.getData(), right.getData(), nShared ) : 0;
	return nDifference != 0 ? ( nDifference < 0 ? -1 : 1 ) : ( left.getSize() == right.getSize() ? 0 : ( left.getSize() < right.getSize() ? -1 : 1 ) );
}

uint32_t SIRStringOps::findByte( SIRStringView input, char nByte ) noexcept
{
	if ( !isValid( input ) || input.getSize() == 0 ) {
		return UINT32_MAX;
	}
	return SIRSIMD::getKernels().findByte( reinterpret_cast<const uint8_t *>( input.getData() ), input.getSize(), static_cast<uint8_t>( nByte ) );
}

uint32_t SIRStringOps::find( SIRStringView input, SIRStringView pattern ) noexcept
{
	if ( !isValid( input ) || !isValid( pattern ) || pattern.getSize() > input.getSize() ) {
		return UINT32_MAX;
	}
	if ( pattern.getSize() == 0 ) {
		return 0;
	}
	if ( pattern.getSize() == 1 ) {
		return findByte( input, pattern.getData()[0] );
	}

	// Bounded needles admit SIMD first-byte filtering, followed by exact verification.
	if ( pattern.getSize() <= 8 && input.getSize() >= 64 ) {
		const uint32_t nLast = input.getSize() - pattern.getSize();
		uint32_t iStart = 0;
		uint32_t nMismatches = 0;
		while ( iStart <= nLast ) {
			const uint32_t iNext =
				SIRSIMD::getKernels().findByte( ( const uint8_t * )input.getData() + iStart, nLast - iStart + 1, ( uint8_t )pattern.getData()[0] );
			if ( iNext == UINT32_MAX ) {
				return UINT32_MAX;
			}

			iStart += iNext;
			if ( SIRMemoryOps::equalBytes( input.getData() + iStart + 1, pattern.getData() + 1, pattern.getSize() - 1 ) ) {
				return iStart;
			}
			++iStart;
		}
		return UINT32_MAX;
	}
	uint32_t iFallbackStart = 0;
	// When the final pattern byte occurs nowhere earlier in the pattern, a
	// terminal-byte scan avoids repeated-prefix comparisons completely.
	if ( pattern.getSize() >= 9 && input.getSize() / 2 >= pattern.getSize() &&
		 SIRSIMD::getKernels().findByte(
			 reinterpret_cast<const uint8_t *>( pattern.getData() ), pattern.getSize() - 1, static_cast<uint8_t>( pattern.getData()[pattern.getSize() - 1] )
		 ) == UINT32_MAX ) {
		const uint32_t nPrefix = pattern.getSize() - 1;
		const uint32_t nLast = input.getSize() - pattern.getSize();
		uint32_t iStart = 0;
		uint32_t nMismatches = 0;
		while ( iStart <= nLast ) {
			const uint32_t iTail = SIRSIMD::getKernels().findByte(
				reinterpret_cast<const uint8_t *>( input.getData() + iStart + nPrefix ), nLast - iStart + 1, static_cast<uint8_t>( pattern.getData()[nPrefix] )
			);
			if ( iTail == UINT32_MAX ) {
				return UINT32_MAX;
			}
			iStart += iTail;
			if ( SIRMemoryOps::equalBytes( input.getData() + iStart, pattern.getData(), nPrefix ) ) {
				return iStart;
			}
			++iStart;
			++nMismatches;
			if ( nMismatches >= 16 ) {
				iFallbackStart = iStart;
				break;
			}
		}
		if ( iFallbackStart == 0 ) {
			return UINT32_MAX;
		}
	}

	// Two-character hashed Horspool skip table. The bounded candidate-verification
	// budget returns to the linear-time Two-Way matcher on adversarial inputs.
	if ( iFallbackStart == 0 && pattern.getSize() >= 33 && pattern.getSize() <= 256 && input.getSize() / 2 >= pattern.getSize() ) {
		uint16_t szShifts[256];
		const uint32_t nDefault = pattern.getSize() - 1;
		for ( uint32_t iSlot = 0; iSlot < 256; ++iSlot ) {
			szShifts[iSlot] = ( uint16_t )nDefault;
		}
		for ( uint32_t iByte = 1; iByte + 1 < pattern.getSize(); ++iByte ) {
			const uint32_t nHash =
				SIRHashOps::bytePair( static_cast<uint8_t>( pattern.getData()[iByte - 1] ), static_cast<uint8_t>( pattern.getData()[iByte] ) );
			szShifts[nHash] = ( uint16_t )( nDefault - iByte );
		}

		const uint32_t nLastHash = SIRHashOps::bytePair(
			static_cast<uint8_t>( pattern.getData()[pattern.getSize() - 2] ), static_cast<uint8_t>( pattern.getData()[pattern.getSize() - 1] )
		);
		const uint32_t nRecoveryShift = szShifts[nLastHash];
		szShifts[nLastHash] = 0;
		const uint32_t nLast = input.getSize() - pattern.getSize();
		uint32_t iStart = 0;
		uint32_t nMismatches = 0;
		while ( iStart <= nLast ) {
			const uint32_t iPair = iStart + pattern.getSize() - 2;
			const uint32_t nHash = SIRHashOps::bytePair( static_cast<uint8_t>( input.getData()[iPair] ), static_cast<uint8_t>( input.getData()[iPair + 1] ) );
			const uint32_t nSkip = szShifts[nHash];
			if ( nSkip != 0 ) {
				iStart += nSkip;
				continue;
			}
			if ( SIRMemoryOps::equalBytes( input.getData() + iStart, pattern.getData(), pattern.getSize() ) ) {
				return iStart;
			}
			iStart += nRecoveryShift > 0 ? nRecoveryShift : 1;
			++nMismatches;
			if ( nMismatches >= 16 ) {
				iFallbackStart = iStart;
				break;
			}
		}
		if ( iFallbackStart == 0 ) {
			return UINT32_MAX;
		}
	}

	uint32_t nPeriodA = 0;
	uint32_t nPeriodB = 0;
	const uint32_t nA = maximalSuffix( pattern, false, nPeriodA );
	const uint32_t nB = maximalSuffix( pattern, true, nPeriodB );
	const uint32_t nSplit = nA > nB ? nA : nB;
	uint32_t nPeriod = nA > nB ? nPeriodA : nPeriodB;
	uint32_t nMemoryAfterShift = 0;
	if ( nPeriod <= pattern.getSize() - nSplit && ( nSplit == 0 || SIRMemoryOps::equalBytes( pattern.getData(), pattern.getData() + nPeriod, nSplit ) ) ) {
		nMemoryAfterShift = pattern.getSize() - nPeriod;
	} else {
		const uint32_t nLeft = nSplit == 0 ? 0 : nSplit - 1;
		const uint32_t nRight = pattern.getSize() - nSplit;
		nPeriod = ( nLeft > nRight ? nLeft : nRight ) + 1;
	}
	const uint32_t nLast = input.getSize() - pattern.getSize();
	uint32_t iStart = iFallbackStart;
	uint32_t nMemory = 0;
	while ( iStart <= nLast ) {
		uint32_t iMatch = nSplit > nMemory ? nSplit : nMemory;
		while ( iMatch < pattern.getSize() && pattern.getData()[iMatch] == input.getData()[iStart + iMatch] ) {
			++iMatch;
		}
		if ( iMatch < pattern.getSize() ) {
			const uint32_t nShift = iMatch - nSplit + 1;
			if ( nShift > nLast - iStart ) {
				return UINT32_MAX;
			}
			iStart += nShift;
			nMemory = 0;
			continue;
		}
		iMatch = nSplit;
		while ( iMatch > nMemory && pattern.getData()[iMatch - 1] == input.getData()[iStart + iMatch - 1] ) {
			--iMatch;
		}
		if ( iMatch <= nMemory ) {
			return iStart;
		}
		if ( nPeriod > nLast - iStart ) {
			return UINT32_MAX;
		}
		iStart += nPeriod;
		nMemory = nMemoryAfterShift;
	}
	return UINT32_MAX;
}

bool SIRStringOps::matchesCookedLZ( SIRStringView query, const uint8_t *pEncoded, uint32_t nEncoded ) noexcept
{
	if ( !isValid( query ) || ( pEncoded == nullptr && nEncoded != 0 ) ) {
		return false;
	}
	uint32_t iInput = 0;
	uint32_t iOutput = 0;
	while ( iInput < nEncoded ) {
		const uint8_t nToken = pEncoded[iInput++];
		if ( nToken < 128 ) {
			const uint32_t nLength = static_cast<uint32_t>( nToken ) + 1;
			if ( nLength > nEncoded - iInput || nLength > query.getSize() - iOutput ) {
				return false;
			}
			if ( !SIRMemoryOps::equalBytes( query.getData() + iOutput, pEncoded + iInput, nLength ) ) {
				return false;
			}
			iInput += nLength;
			iOutput += nLength;
		} else {
			const uint32_t nLength = ( nToken & 127u ) + 3u;
			if ( iInput == nEncoded || nLength > query.getSize() - iOutput ) {
				return false;
			}
			const uint32_t nDistance = pEncoded[iInput++];
			if ( nDistance == 0 || nDistance > iOutput ) {
				return false;
			}
			// Prior prefix already matches. Overlapping backreferences are periodic in the query itself.
			if ( !SIRMemoryOps::equalBytes( query.getData() + iOutput, query.getData() + iOutput - nDistance, nLength ) ) {
				return false;
			}
			iOutput += nLength;
		}
	}
	return iOutput == query.getSize();
}

uint32_t SIRStringOps::maximalSuffix( SIRStringView pattern, bool bReverse, uint32_t& nPeriod ) noexcept
{
	// Index iSplit represents maximal-suffix index plus one (zero is the -1 sentinel).
	uint32_t iSplit = 0;
	uint32_t iCandidate = 0;
	uint32_t nMatched = 1;
	nPeriod = 1;
	while ( nMatched < pattern.getSize() - iCandidate ) {
		const uint8_t nLeft = static_cast<uint8_t>( pattern.getData()[iSplit + nMatched - 1] );
		const uint8_t nRight = static_cast<uint8_t>( pattern.getData()[iCandidate + nMatched] );
		if ( nLeft == nRight ) {
			if ( nMatched == nPeriod ) {
				iCandidate += nPeriod;
				nMatched = 1;
			} else {
				++nMatched;
			}
		} else if ( bReverse ? nRight > nLeft : nRight < nLeft ) {
			iCandidate += nMatched;
			nMatched = 1;
			nPeriod = iCandidate - iSplit + 1;
		} else {
			iSplit = iCandidate + 1;
			iCandidate = iSplit;
			nMatched = 1;
			nPeriod = 1;
		}
	}
	return iSplit;
}

uint32_t SIRStringOps::rfind( SIRStringView input, SIRStringView pattern, uint32_t iLast ) noexcept
{
	const char *pHaystack = input.getData();
	const uint32_t nHaystack = input.getSize();
	const char *pNeedle = pattern.getData();
	const uint32_t nNeedle = pattern.getSize();
	if ( nNeedle > nHaystack || ( pNeedle == nullptr && nNeedle != 0 ) || ( pHaystack == nullptr && nHaystack != 0 ) ) {
		return UINT32_MAX;
	}
	if ( nNeedle == 0 ) {
		const uint32_t nLast = iLast < nHaystack ? iLast : nHaystack;
		return nLast;
	}

	const uint32_t nLast = nHaystack - nNeedle;
	const uint32_t iCandidateMax = iLast < nLast ? iLast : nLast;
	uint32_t nSearchBytes = iCandidateMax + nNeedle;
	while ( nSearchBytes >= nNeedle ) {
		const uint32_t iTail = findLastByte( { pHaystack, nSearchBytes }, pNeedle[nNeedle - 1] );
		if ( iTail == UINT32_MAX || iTail + 1 < nNeedle ) {
			return UINT32_MAX;
		}
		const uint32_t iCandidate = iTail + 1 - nNeedle;
		if ( nNeedle == 1 || SIRMemoryOps::equalBytes( pHaystack + iCandidate, pNeedle, nNeedle - 1 ) ) {
			return iCandidate;
		}
		nSearchBytes = iTail;
	}
	return UINT32_MAX;
}

uint32_t SIRStringOps::findLastByte( SIRStringView input, char nByte ) noexcept
{
	if ( !isValid( input ) || input.isEmpty() ) {
		return UINT32_MAX;
	}
	return SIRSIMD::getKernels().findLastByte( ( const uint8_t * )input.getData(), input.getSize(), ( uint8_t )nByte );
}

uint32_t SIRStringOps::findEitherByte( SIRStringView input, char nFirst, char nSecond ) noexcept
{
	if ( !isValid( input ) || input.isEmpty() ) {
		return UINT32_MAX;
	}
	return SIRSIMD::getKernels().findEitherByte( ( const uint8_t * )input.getData(), input.getSize(), ( uint8_t )nFirst, ( uint8_t )nSecond );
}

bool SIRStringOps::asciiLowercase( SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept
{
	if ( nCapacity < input.getSize() || !isValid( input ) ) {
		return false;
	}
	if ( input.isEmpty() ) {
		return true;
	}
	if ( pOutput == nullptr ) {
		return false;
	}
	SIRSIMD::getKernels().lowerAscii( reinterpret_cast<uint8_t *>( pOutput ), reinterpret_cast<const uint8_t *>( input.getData() ), input.getSize() );
	return true;
}

bool SIRStringOps::asciiUppercase( SIRStringView input, char *pOutput, uint32_t nCapacity ) noexcept
{
	if ( nCapacity < input.getSize() || !isValid( input ) ) {
		return false;
	}
	if ( input.isEmpty() ) {
		return true;
	}
	if ( pOutput == nullptr ) {
		return false;
	}
	SIRSIMD::getKernels().upperAscii( reinterpret_cast<uint8_t *>( pOutput ), reinterpret_cast<const uint8_t *>( input.getData() ), input.getSize() );
	return true;
}

uint64_t SIRStringOps::packCodes( uint64_t nCodes ) noexcept
{
	return SIRSIMD::getBitManipulationKernels().extractBits( nCodes, UINT64_C( 0x3f3f3f3f3f3f3f3f ) );
}

uint64_t SIRStringOps::unpackCodes( uint64_t nPacked ) noexcept
{
	return SIRSIMD::getBitManipulationKernels().depositBits( nPacked, UINT64_C( 0x3f3f3f3f3f3f3f3f ) );
}

uint32_t SIRStringOps::asciiPrefix( SIRStringView input ) noexcept
{
	return !isValid( input ) || input.isEmpty() ? 0 : SIRSIMD::getKernels().asciiPrefix( ( const uint8_t * )input.getData(), input.getSize() );
}

bool SIRStringOps::isValidUtf8( const char *pText, size_t nBytes ) noexcept
{
	if ( pText == nullptr ) {
		return nBytes == 0;
	}
	for ( size_t i = 0; i < nBytes; ) {
		const uint8_t c = static_cast<uint8_t>( pText[i] );
		if ( c < 0x80 ) {
			const size_t nRemaining = nBytes - i;
			i += nRemaining >= 32
					 ? SIRSIMD::getKernels().asciiPrefix(
						   reinterpret_cast<const uint8_t *>( pText + i ), static_cast<uint32_t>( nRemaining > UINT32_MAX ? UINT32_MAX : nRemaining )
					   )
					 : 1;
			continue;
		}
		uint32_t cp = 0, more = 0;
		if ( c >= 0xc2 && c <= 0xdf ) {
			cp = c & 0x1f;
			more = 1;
		} else if ( c >= 0xe0 && c <= 0xef ) {
			cp = c & 0x0f;
			more = 2;
		} else if ( c >= 0xf0 && c <= 0xf4 ) {
			cp = c & 7;
			more = 3;
		} else {
			return false;
		}
		if ( more > nBytes - i - 1 ) {
			return false;
		}
		for ( uint32_t j = 0; j < more; ++j ) {
			const uint8_t d = static_cast<uint8_t>( pText[i + j + 1] );
			if ( ( d & 0xc0 ) != 0x80 ) {
				return false;
			}
			cp = ( cp << 6 ) | ( d & 0x3f );
		}
		if ( ( more == 2 && cp < 0x800 ) || ( more == 3 && cp < 0x10000 ) || ( cp >= 0xd800 && cp <= 0xdfff ) || cp > 0x10ffff ) {
			return false;
		}
		i += more + 1;
	}
	return true;
}

bool SIRStringOps::isValidUtf8( SIRStringView input ) noexcept
{
	return isValidUtf8( input.getData(), input.getSize() );
}

bool SIRStringView::equals( SIRStringView other ) const noexcept
{
	return SIRStringOps::equals( *this, other );
}

bool SIRStringView::contains( SIRStringView other ) const noexcept
{
	return SIRStringOps::find( *this, other ) != UINT32_MAX;
}

bool SIRStringView::contains( char nByte ) const noexcept
{
	return SIRStringOps::findByte( *this, nByte ) != UINT32_MAX;
}

void SIRStringOps::moveGap( char *pBytes, uint32_t& iBegin, uint32_t& iEnd, uint32_t iPosition ) noexcept
{
	if ( iPosition < iBegin ) {
		const uint32_t nMove = iBegin - iPosition;
		SIRMemoryOps::moveBytes( pBytes + iEnd - nMove, pBytes + iPosition, nMove );
		iEnd -= nMove;
	} else if ( iPosition > iBegin ) {
		const uint32_t nMove = iPosition - iBegin;
		SIRMemoryOps::moveBytes( pBytes + iBegin, pBytes + iEnd, nMove );
		iEnd += nMove;
	}
	iBegin = iPosition;
}

bool SIRStringOps::isReservedPathComponent( SIRStringView component ) noexcept
{
	const char *pszSegment = component.getData();
	const uint32_t nLength = component.getSize();
	if ( !pszSegment || nLength == 0 || pszSegment[nLength - 1] == ' ' || pszSegment[nLength - 1] == '.' ) {
		return true;
	}
	uint32_t nStem = 0;
	while ( nStem < nLength && pszSegment[nStem] != '.' ) {
		++nStem;
	}
	if ( nStem == 3 ) {
		const uint8_t a = SIRStringOps::foldAscii( static_cast<uint8_t>( pszSegment[0] ) );
		const uint8_t b = SIRStringOps::foldAscii( static_cast<uint8_t>( pszSegment[1] ) );
		const uint8_t c = SIRStringOps::foldAscii( static_cast<uint8_t>( pszSegment[2] ) );
		if ( ( a == 'c' && b == 'o' && c == 'n' ) || ( a == 'p' && b == 'r' && c == 'n' ) || ( a == 'a' && b == 'u' && c == 'x' ) ||
			 ( a == 'n' && b == 'u' && c == 'l' ) ) {
			return true;
		}
	}
	if ( nStem == 4 || nStem == 5 ) {
		const uint8_t a = SIRStringOps::foldAscii( static_cast<uint8_t>( pszSegment[0] ) );
		const uint8_t b = SIRStringOps::foldAscii( static_cast<uint8_t>( pszSegment[1] ) );
		const uint8_t c = SIRStringOps::foldAscii( static_cast<uint8_t>( pszSegment[2] ) );
		const uint8_t d = static_cast<uint8_t>( pszSegment[3] );
		const bool bDevice = ( a == 'c' && b == 'o' && c == 'm' ) || ( a == 'l' && b == 'p' && c == 't' );
		if ( nStem == 4 ) {
			return bDevice && d >= '1' && d <= '9';
		}
		const uint8_t nSuperscript = static_cast<uint8_t>( pszSegment[4] );
		return bDevice && d == 0xc2 && ( nSuperscript == 0xb9 || nSuperscript == 0xb2 || nSuperscript == 0xb3 );
	}
	return false;
}

bool SIRStringOps::validateCopyOutput( char *pOutput, uint32_t nCapacity, uint32_t nLength, SIRStringView storage ) noexcept
{
	if ( pOutput == nullptr ) {
		return false;
	}
	if ( nCapacity <= nLength ) {
		return false;
	}
	return overlaps( { pOutput, nLength + 1 }, storage ) ? false : true;
}
