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

#ifndef __SIR_SIMDTEXTOPS_H__
#define __SIR_SIMDTEXTOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDTypes.h>
#include <Core/SIMD/SIRSIMDInline.h>
#include <Core/Base/SIRBitOps.h>

static constexpr uint64_t sirTextLowMask( uint32_t nBits ) noexcept
{
	return nBits == 64 ? UINT64_MAX : ( UINT64_C( 1 ) << nBits ) - 1;
}

static constexpr bool sirTextClassifies( uint8_t nByte, SIRSIMDByteClass eClass ) noexcept
{
	switch ( eClass ) {
	case SIRSIMDByteClass::AsciiWhitespace:
		return nByte == ' ' || ( nByte >= 9 && nByte <= 13 );
	case SIRSIMDByteClass::DecimalDigit:
		return nByte >= '0' && nByte <= '9';
	case SIRSIMDByteClass::UpperAscii:
		return nByte >= 'A' && nByte <= 'Z';
	case SIRSIMDByteClass::LowerAscii:
		return nByte >= 'a' && nByte <= 'z';
	case SIRSIMDByteClass::Identifier:
		return sirTextClassifies( nByte, SIRSIMDByteClass::DecimalDigit ) || sirTextClassifies( nByte, SIRSIMDByteClass::UpperAscii ) ||
			   sirTextClassifies( nByte, SIRSIMDByteClass::LowerAscii ) || nByte == '_';
	case SIRSIMDByteClass::PathSeparator:
		return nByte == '/' || nByte == '\\';
	case SIRSIMDByteClass::Utf8Continuation:
		return ( nByte & 0xc0u ) == 0x80u;
	case SIRSIMDByteClass::Ascii:
		return nByte < 128;
	case SIRSIMDByteClass::Structural:
		return nByte == '[' || nByte == ']' || nByte == '{' || nByte == '}' || nByte == ',' || nByte == ':';
	case SIRSIMDByteClass::Escape:
		return nByte == '"' || nByte == '\\';
	}
	return false;
}

static inline uint64_t sirTextClassifyScalar( const uint8_t *pData, uint32_t nValid, SIRSIMDByteClass eClass ) noexcept
{
	uint64_t nMask = 0;
	for ( uint32_t i = 0; i < nValid; ++i ) {
		nMask |= static_cast<uint64_t>( sirTextClassifies( pData[i], eClass ) ) << i;
	}
	return nMask;
}

static SIR_FORCEINLINE uint32_t sirTextPopcount( uint64_t nMask ) noexcept
{
#if defined( __POPCNT__ )
	return SIRBitOps::nativeCount( nMask );
#else
	return SIRBitOps::count( nMask );
#endif
}

static inline SIRSIMDTextCounts sirTextCountScalar( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	SIRSIMDTextCounts result{};
	uint32_t i = 0;
	for ( ; nBytes - i >= 8; i += 8 ) {
		uint64_t nWord;
		memcpy( &nWord, pData + i, 8 );
		const uint64_t nHigh = UINT64_C( 0x8080808080808080 );
		const uint64_t nLow = UINT64_C( 0x7f7f7f7f7f7f7f7f );
		const uint64_t nXor = nWord ^ UINT64_C( 0x0a0a0a0a0a0a0a0a );
		const uint64_t nNewlines = ~( ( ( nXor & nLow ) + nLow ) | nXor ) & nHigh;
		const uint64_t nContinuations = nWord & ~( nWord << 1 ) & nHigh;
		result.nNewlines += sirTextPopcount( nNewlines );
		result.nUtf8Starts += 8 - sirTextPopcount( nContinuations );
	}
	for ( ; i < nBytes; ++i ) {
		result.nNewlines += pData[i] == 10;
		result.nUtf8Starts += ( pData[i] & 0xc0u ) != 0x80u;
	}
	return result;
}

static inline SIRSIMDByteSelection sirTextSelectScalar( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle, uint32_t iOrdinal ) noexcept
{
	uint32_t nMatches = 0;
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		if ( pData[i] == nNeedle ) {
			if ( nMatches == iOrdinal ) {
				return { i, nMatches };
			}
			++nMatches;
		}
	}
	return { UINT32_MAX, nMatches };
}

// V supplies native vector masks, with bit zero corresponding to the lowest-address byte.
// Static template functions have internal linkage in each ISA-specific translation unit.
template <class V, bool bReverse>
static uint32_t sirTextFindVectorSmall( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept
{
	if ( nCandidates == 0 ) {
		return UINT32_MAX;
	}
	const uint32_t iTail = nNeedle - 1;
	const uint32_t iMiddle = nNeedle / 2;
	const uint8_t *pData = reinterpret_cast<const uint8_t *>( pText );
	uint32_t iStart = 0;
	while ( nCandidates - iStart >= V::WIDTH ) {
		const uint32_t iBlock = bReverse ? nCandidates - iStart - V::WIDTH : iStart;
		uint64_t nMask = V::equalMask( pData + iBlock, static_cast<uint8_t>( pNeedle[0] ) ) &
						 V::equalMask( pData + iBlock + iMiddle, static_cast<uint8_t>( pNeedle[iMiddle] ) ) &
						 V::equalMask( pData + iBlock + iTail, static_cast<uint8_t>( pNeedle[iTail] ) );
		while ( nMask != 0 ) {
			const uint32_t iBit = bReverse ? SIRBitOps::lastBit( nMask ) : SIRBitOps::firstBit( nMask );
			const uint32_t iCandidate = iBlock + iBit;
			if ( memcmp( pText + iCandidate, pNeedle, nNeedle ) == 0 ) {
				return iCandidate;
			}
			nMask ^= UINT64_C( 1 ) << iBit;
		}
		iStart += V::WIDTH;
	}
	if constexpr ( bReverse ) {
		return SIRSIMDInline::findNeedle( pText, pNeedle, nNeedle, nCandidates - iStart, true );
	}
	const uint32_t iFound = SIRSIMDInline::findNeedle( pText + iStart, pNeedle, nNeedle, nCandidates - iStart, false );
	return iFound == UINT32_MAX ? UINT32_MAX : iStart + iFound;
}

template <bool bReverse>
static SIR_FORCEINLINE uint32_t sirTextVerifyCandidates( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t iBlock, uint64_t nMask ) noexcept
{
	while ( nMask != 0 ) {
		const uint32_t iBit = bReverse ? SIRBitOps::lastBit( nMask ) : SIRBitOps::firstBit( nMask );
		const uint32_t iCandidate = iBlock + iBit;
		if ( SIRSIMDInline::equals( pText + iCandidate, pNeedle, nNeedle ) ) {
			return iCandidate;
		}
		nMask ^= UINT64_C( 1 ) << iBit;
	}
	return UINT32_MAX;
}

template <class V, bool bReverse>
static uint32_t sirTextFindVectorWide( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept
{
	if ( nCandidates == 0 ) {
		return UINT32_MAX;
	}
	const uint32_t iTail = nNeedle - 1;
	const uint32_t iMiddle = nNeedle / 2;
	const uint8_t *pData = reinterpret_cast<const uint8_t *>( pText );
	const typename V::BroadcastVector vFirst = V::broadcast( static_cast<uint8_t>( pNeedle[0] ) );
	const typename V::BroadcastVector vMiddle = V::broadcast( static_cast<uint8_t>( pNeedle[iMiddle] ) );
	const typename V::BroadcastVector vLast = V::broadcast( static_cast<uint8_t>( pNeedle[iTail] ) );
	uint32_t iStart = 0;
	for ( ; nCandidates - iStart >= V::WIDTH * 4; iStart += V::WIDTH * 4 ) {
		const uint32_t iBlock = bReverse ? nCandidates - iStart - V::WIDTH * 4 : iStart;
		const typename V::NeedleVector vA = V::candidateVector( pData + iBlock, iMiddle, iTail, vFirst, vMiddle, vLast );
		const typename V::NeedleVector vB = V::candidateVector( pData + iBlock + V::WIDTH, iMiddle, iTail, vFirst, vMiddle, vLast );
		const typename V::NeedleVector vC = V::candidateVector( pData + iBlock + V::WIDTH * 2, iMiddle, iTail, vFirst, vMiddle, vLast );
		const typename V::NeedleVector vD = V::candidateVector( pData + iBlock + V::WIDTH * 3, iMiddle, iTail, vFirst, vMiddle, vLast );
		if ( V::candidateMask( V::combineCandidates( V::combineCandidates( vA, vB ), V::combineCandidates( vC, vD ) ) ) == 0 ) {
			continue;
		}
		const uint64_t szMasks[4] = { V::candidateMask( vA ), V::candidateMask( vB ), V::candidateMask( vC ), V::candidateMask( vD ) };
		for ( uint32_t j = 0; j < 4; ++j ) {
			const uint32_t iVector = bReverse ? 3 - j : j;
			const uint32_t iFound = sirTextVerifyCandidates<bReverse>( pText, pNeedle, nNeedle, iBlock + iVector * V::WIDTH, szMasks[iVector] );
			if ( iFound != UINT32_MAX ) {
				return iFound;
			}
		}
	}
	for ( ; nCandidates - iStart >= V::WIDTH; iStart += V::WIDTH ) {
		const uint32_t iBlock = bReverse ? nCandidates - iStart - V::WIDTH : iStart;
		const uint64_t nMask = V::candidateMask( V::candidateVector( pData + iBlock, iMiddle, iTail, vFirst, vMiddle, vLast ) );
		const uint32_t iFound = sirTextVerifyCandidates<bReverse>( pText, pNeedle, nNeedle, iBlock, nMask );
		if ( iFound != UINT32_MAX ) {
			return iFound;
		}
	}
	if constexpr ( bReverse ) {
		return SIRSIMDInline::findNeedle( pText, pNeedle, nNeedle, nCandidates - iStart, true );
	}
	const uint32_t iFound = SIRSIMDInline::findNeedle( pText + iStart, pNeedle, nNeedle, nCandidates - iStart, false );
	return iFound == UINT32_MAX ? UINT32_MAX : iStart + iFound;
}

template <class V, bool bReverse>
static uint32_t sirTextFindVector( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept
{
	if ( nCandidates < V::WIDTH * 4 ) {
		return sirTextFindVectorSmall<V, bReverse>( pText, pNeedle, nNeedle, nCandidates );
	}
	return sirTextFindVectorWide<V, bReverse>( pText, pNeedle, nNeedle, nCandidates );
}

// Vector validation consumes only complete code points. At a split boundary,
// restart at the incomplete lead, preserving all special second-byte restrictions.
template <class V>
static bool sirTextUtf8Vector( const char *pText, size_t nBytes ) noexcept
{
	if ( pText == nullptr ) {
		return nBytes == 0;
	}
	const uint8_t *pData = reinterpret_cast<const uint8_t *>( pText );
	constexpr uint64_t FULL = sirTextLowMask( V::WIDTH );
	size_t i = 0;
	while ( nBytes - i > V::WIDTH ) {
		const uint64_t nHigh = V::highMask( pData + i );
		if ( nHigh == 0 ) {
			i += V::WIDTH;
			continue;
		}
		uint64_t nCont, nTwo, nThree, nFour;
		V::utf8Masks( pData + i, nCont, nTwo, nThree, nFour );
		if ( ( nCont | nTwo | nThree | nFour ) != nHigh ) {
			return false;
		}
		const uint64_t nLeads = nTwo | nThree | nFour;
		const uint64_t nExpected = ( nLeads << 1 ) | ( ( nThree | nFour ) << 2 ) | ( nFour << 3 );
		if ( ( nExpected & FULL ) != nCont ) {
			return false;
		}
		const uint8_t *pNext = pData + i + 1;
		const uint64_t nBad =
			( V::equalMask( pData + i, 0xe0 ) & V::rangeMask( pNext, 0, 0x9f ) ) | ( V::equalMask( pData + i, 0xed ) & V::rangeMask( pNext, 0xa0, 255 ) ) |
			( V::equalMask( pData + i, 0xf0 ) & V::rangeMask( pNext, 0, 0x8f ) ) | ( V::equalMask( pData + i, 0xf4 ) & V::rangeMask( pNext, 0x90, 255 ) );
		if ( nBad != 0 ) {
			return false;
		}
		// Unlike nExpected > FULL, this works for the full 64-lane mask too.
		const uint64_t nCarry = ( nLeads >> ( V::WIDTH - 1 ) ) | ( ( nThree | nFour ) >> ( V::WIDTH - 2 ) ) | ( nFour >> ( V::WIDTH - 3 ) );
		i += V::WIDTH;
		if ( nCarry != 0 ) {
			--i;
			while ( ( pData[i] & 0xc0u ) == 0x80u ) {
				--i;
			}
		}
	}
	return SIRSIMDInline::isValidUtf8Scalar( pText + i, nBytes - i );
}

alignas( 16 ) static constexpr uint8_t SIR_UTF8_PREV_HIGH[16] = { 2, 2, 2, 2, 2, 2, 2, 2, 128, 128, 128, 128, 5, 1, 25, 97 };
alignas( 16 ) static constexpr uint8_t SIR_UTF8_PREV_LOW[16] = { 175, 135, 131, 131, 195, 131, 131, 131, 131, 131, 131, 131, 131, 147, 131, 131 };
alignas( 16 ) static constexpr uint8_t SIR_UTF8_CURRENT_HIGH[16] = { 1, 1, 1, 1, 1, 1, 1, 1, 174, 206, 214, 214, 1, 1, 1, 1 };

// V validates each byte against its preceding three bytes, including across vector lanes.
// A zero-filled terminal block forces truncated sequences to report an error.
template <class V>
static bool sirTextUtf8Lookup( const char *pText, size_t nBytes ) noexcept
{
	if ( pText == nullptr ) {
		return nBytes == 0;
	}
	if ( nBytes < V::WIDTH ) {
		return SIRSIMDInline::isValidUtf8Scalar( pText, nBytes );
	}
	const uint8_t *pData = reinterpret_cast<const uint8_t *>( pText );
	size_t i = 0;
	for ( ; nBytes - i >= V::WIDTH * 4; i += V::WIDTH * 4 ) {
		if ( V::anyHigh4( pData + i ) ) {
			break;
		}
	}
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		if ( V::highMask( pData + i ) != 0 ) {
			break;
		}
	}
	if ( nBytes - i < V::WIDTH ) {
		return SIRSIMDInline::isValidUtf8Scalar( pText + i, nBytes - i );
	}
	uint8_t szBoundary[V::WIDTH + 3]{};
	if ( i == 0 ) {
		memcpy( szBoundary + 3, pData, V::WIDTH );
		if ( !V::validUtf8Block( szBoundary + 3 ) ) {
			return false;
		}
		i += V::WIDTH;
	}
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		if ( !V::validUtf8Block( pData + i ) ) {
			return false;
		}
	}
	if ( i == nBytes && ( ( pData[i - 1] | pData[i - 2] | pData[i - 3] ) & 0x80u ) == 0 ) {
		return true;
	}
	memset( szBoundary, 0, sizeof( szBoundary ) );
	memcpy( szBoundary, pData + i - 3, nBytes - i + 3 );
	return V::validUtf8Block( szBoundary + 3 );
}

template <class V>
static uint64_t sirTextClassifyVector( const uint8_t *pData, uint32_t nValid, SIRSIMDByteClass eClass ) noexcept
{
	uint64_t nMask = 0;
	uint32_t i = 0;
	for ( ; nValid - i >= V::WIDTH; i += V::WIDTH ) {
		nMask |= V::classMask( pData + i, eClass ) << i;
	}
	return nMask | ( i == nValid ? 0 : sirTextClassifyScalar( pData + i, nValid - i, eClass ) << i );
}

template <class V>
static SIRSIMDTextCounts sirTextCountVector( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	SIRSIMDTextCounts result{};
	uint32_t i = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		const SIRSIMDTextCounts block = V::countBlock( pData + i );
		result.nNewlines += block.nNewlines;
		result.nUtf8Starts += block.nUtf8Starts;
	}
	if ( i != nBytes ) {
		const SIRSIMDTextCounts tail = sirTextCountScalar( pData + i, nBytes - i );
		result.nNewlines += tail.nNewlines;
		result.nUtf8Starts += tail.nUtf8Starts;
	}
	return result;
}

template <class V>
static SIRSIMDByteSelection sirTextSelectVector( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle, uint32_t iOrdinal ) noexcept
{
	uint32_t i = 0;
	uint32_t nMatches = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		uint64_t nMask = V::equalMask( pData + i, nNeedle );
		const uint32_t nCount = sirTextPopcount( nMask );
		if ( iOrdinal - nMatches < nCount ) {
			uint32_t nSkip = iOrdinal - nMatches;
			uint32_t iBase = 0;
			if ( nSkip >= 8 ) {
				for ( uint32_t nHalf = V::WIDTH / 2; nHalf >= 8; nHalf >>= 1 ) {
					const uint64_t nLower = nMask & sirTextLowMask( nHalf );
					const uint32_t nLowerCount = sirTextPopcount( nLower );
					if ( nSkip < nLowerCount ) {
						nMask = nLower;
					} else {
						nMask >>= nHalf;
						nSkip -= nLowerCount;
						iBase += nHalf;
					}
				}
			}
			while ( nSkip != 0 ) {
				nMask &= nMask - 1;
				--nSkip;
			}
			return { i + iBase + SIRBitOps::firstBit( nMask ), iOrdinal };
		}
		nMatches += nCount;
	}
	if ( i == nBytes ) {
		return { UINT32_MAX, nMatches };
	}
	SIRSIMDByteSelection tail = sirTextSelectScalar( pData + i, nBytes - i, nNeedle, iOrdinal - nMatches );
	if ( tail.iByte != UINT32_MAX ) {
		tail.iByte += i;
	}
	tail.nMatches += nMatches;
	return tail;
}

template <class V>
static uint64_t sirTextClassMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
{
	switch ( eClass ) {
	case SIRSIMDByteClass::AsciiWhitespace:
		return V::equalMask( pData, ' ' ) | V::rangeMask( pData, 9, 13 );
	case SIRSIMDByteClass::DecimalDigit:
		return V::rangeMask( pData, '0', '9' );
	case SIRSIMDByteClass::UpperAscii:
		return V::rangeMask( pData, 'A', 'Z' );
	case SIRSIMDByteClass::LowerAscii:
		return V::rangeMask( pData, 'a', 'z' );
	case SIRSIMDByteClass::Identifier:
		return V::rangeMask( pData, '0', '9' ) | V::rangeMask( pData, 'A', 'Z' ) | V::rangeMask( pData, 'a', 'z' ) | V::equalMask( pData, '_' );
	case SIRSIMDByteClass::PathSeparator:
		return V::equalMask( pData, '/' ) | V::equalMask( pData, '\\' );
	case SIRSIMDByteClass::Utf8Continuation:
		return V::rangeMask( pData, 0x80, 0xbf );
	case SIRSIMDByteClass::Ascii:
		return sirTextLowMask( V::WIDTH ) & ~V::highMask( pData );
	case SIRSIMDByteClass::Structural:
		return V::equalMask( pData, '[' ) | V::equalMask( pData, ']' ) | V::equalMask( pData, '{' ) | V::equalMask( pData, '}' ) | V::equalMask( pData, ',' ) |
			   V::equalMask( pData, ':' );
	case SIRSIMDByteClass::Escape:
		return V::equalMask( pData, '"' ) | V::equalMask( pData, '\\' );
	}
	return 0;
}

// Generic helpers used by the native wide and ARM backends.
template <class V, bool bReverse, bool bNot>
static uint32_t sirTextFindByteVector( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		const uint32_t iBlock = bReverse ? nBytes - i - V::WIDTH : i;
		uint64_t nMask = V::equalMask( pData + iBlock, nNeedle );
		if constexpr ( bNot ) {
			nMask ^= sirTextLowMask( V::WIDTH );
		}
		if ( nMask != 0 ) {
			return iBlock + ( bReverse ? SIRBitOps::lastBit( nMask ) : SIRBitOps::firstBit( nMask ) );
		}
	}
	for ( ; i < nBytes; ++i ) {
		const uint32_t j = bReverse ? nBytes - 1 - i : i;
		if ( ( pData[j] == nNeedle ) != bNot ) {
			return j;
		}
	}
	return UINT32_MAX;
}

template <class V>
static uint32_t sirTextFindEitherVector( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		const uint64_t nMask = V::equalMask( pData + i, nFirst ) | V::equalMask( pData + i, nSecond );
		if ( nMask != 0 ) {
			return i + SIRBitOps::firstBit( nMask );
		}
	}
	for ( ; i < nBytes; ++i ) {
		if ( pData[i] == nFirst || pData[i] == nSecond ) {
			return i;
		}
	}
	return UINT32_MAX;
}

template <class V>
static uint32_t sirTextAsciiPrefixVector( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		const uint64_t nMask = V::highMask( pData + i );
		if ( nMask != 0 ) {
			return i + SIRBitOps::firstBit( nMask );
		}
	}
	for ( ; i < nBytes && pData[i] < 128; ++i ) {
	}
	return i;
}

template <class V, bool bInsensitive>
static size_t sirTextMatchingVector( const uint8_t *pLeft, const uint8_t *pRight, size_t nBytes ) noexcept
{
	size_t i = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		const uint64_t nMask = V::template differenceMask<bInsensitive>( pLeft + i, pRight + i );
		if ( nMask != 0 ) {
			return i + SIRBitOps::firstBit( nMask );
		}
	}
	for ( ; i < nBytes; ++i ) {
		uint8_t nA = pLeft[i];
		uint8_t nB = pRight[i];
		if constexpr ( bInsensitive ) {
			nA = nA >= 'A' && nA <= 'Z' ? nA | 32 : nA;
			nB = nB >= 'A' && nB <= 'Z' ? nB | 32 : nB;
		}
		if ( nA != nB ) {
			break;
		}
	}
	return i;
}

template <class V, bool bUpper>
static void sirTextChangeCaseVector( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= V::WIDTH; i += V::WIDTH ) {
		V::template changeCase<bUpper>( pOutput + i, pInput + i );
	}
	for ( ; i < nBytes; ++i ) {
		const uint8_t nByte = pInput[i];
		if constexpr ( bUpper ) {
			pOutput[i] = nByte >= 'a' && nByte <= 'z' ? nByte & ~32u : nByte;
		} else {
			pOutput[i] = nByte >= 'A' && nByte <= 'Z' ? nByte | 32u : nByte;
		}
	}
}

// A nibble table represents a 256-element byte predicate without loss of precision.
struct SIRSIMDClassTable
{
	uint8_t szLow[16]{};
	uint8_t szHigh[16]{};
};

static constexpr SIRSIMDClassTable sirTextMakeClassTable( SIRSIMDByteClass eClass ) noexcept
{
	SIRSIMDClassTable result{};
	for ( uint32_t i = 0; i < 256; ++i ) {
		if ( sirTextClassifies( static_cast<uint8_t>( i ), eClass ) ) {
			if ( i < 128 ) {
				result.szLow[i & 15] |= static_cast<uint8_t>( 1u << ( i >> 4 ) );
			} else {
				result.szHigh[i & 15] |= static_cast<uint8_t>( 1u << ( ( i >> 4 ) - 8 ) );
			}
		}
	}
	return result;
}

static constexpr SIRSIMDClassTable SIR_SIMD_CLASS_TABLES[] = { sirTextMakeClassTable( SIRSIMDByteClass::AsciiWhitespace ),
	sirTextMakeClassTable( SIRSIMDByteClass::DecimalDigit ),
	sirTextMakeClassTable( SIRSIMDByteClass::UpperAscii ),
	sirTextMakeClassTable( SIRSIMDByteClass::LowerAscii ),
	sirTextMakeClassTable( SIRSIMDByteClass::Identifier ),
	sirTextMakeClassTable( SIRSIMDByteClass::PathSeparator ),
	sirTextMakeClassTable( SIRSIMDByteClass::Utf8Continuation ),
	sirTextMakeClassTable( SIRSIMDByteClass::Ascii ),
	sirTextMakeClassTable( SIRSIMDByteClass::Structural ),
	sirTextMakeClassTable( SIRSIMDByteClass::Escape ) };
#endif // __SIR_SIMDTEXTOPS_H__
