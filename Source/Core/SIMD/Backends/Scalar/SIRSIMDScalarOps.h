/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_SIMDSCALAROPS_H__
#define __SIR_SIMDSCALAROPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDTypes.h>
#include <Core/Base/SIRBitOps.h>
#include <string.h>
#include <limits>

template <bool Lower>
static SIR_FORCEINLINE void sirSIMDScalarOpsConvertAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	constexpr uint8_t FIRST = Lower ? 'A' : 'a';
	constexpr uint8_t LAST = Lower ? 'Z' : 'z';
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		const uint8_t nValue = pInput[i];
		pOutput[i] = uint8_t( nValue + ( nValue >= FIRST && nValue <= LAST ? ( Lower ? 32 : -32 ) : 0 ) );
	}
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsFindU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	for ( uint32_t i = 0; i < nCount; ++i ) {
		if ( pData[i] == nNeedle ) {
			return i;
		}
	}
	return UINT32_MAX;
}

static SIR_FORCEINLINE uint64_t sirSIMDScalarOpsCountBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	uint64_t nTotal = 0;
	for ( uint32_t i = 0; i < nWords; ++i ) {
		nTotal += SIRBitOps::nativeCount( pData[i] );
	}
	return nTotal;
}

static SIR_FORCEINLINE float sirSIMDScalarOpsSumFloat( const float *pData, uint32_t nCount ) noexcept
{
	float fTotal = 0.0f;
	for ( uint32_t iValue = 0; iValue < nCount; ++iValue ) {
		fTotal += pData[iValue];
	}
	return fTotal;
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsAsciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	uint32_t iByte = 0;
	for ( ; iByte < nBytes && pData[iByte] < 0x80; ++iByte ) {
	}
	return iByte;
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsFindLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	for ( uint32_t iByte = nBytes; iByte != 0; --iByte ) {
		if ( pData[iByte - 1] == nNeedle ) {
			return iByte - 1;
		}
	}
	return std::numeric_limits<uint32_t>::max();
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsFindNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	for ( uint32_t iByte = 0; iByte < nBytes; ++iByte ) {
		if ( pData[iByte] != nNeedle ) {
			return iByte;
		}
	}
	return std::numeric_limits<uint32_t>::max();
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsFindEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	for ( uint32_t iByte = 0; iByte < nBytes; ++iByte ) {
		if ( pData[iByte] == nFirst || pData[iByte] == nSecond ) {
			return iByte;
		}
	}
	return std::numeric_limits<uint32_t>::max();
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsEitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t iByte = 0; iByte < nValid; ++iByte ) {
		const uint32_t nMatch = uint32_t( pData[iByte] == nFirst || pData[iByte] == nSecond );
		nMask |= nMatch << iByte;
	}
	return nMask;
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsHighMask( const uint8_t *pData, uint32_t nValid ) noexcept
{
	uint32_t nMask = 0;
	for ( uint32_t iByte = 0; iByte < nValid; ++iByte ) {
		nMask |= uint32_t( pData[iByte] >> 7U ) << iByte;
	}
	return nMask;
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsCountEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	uint32_t nTotal = 0;
	for ( uint32_t iValue = 0; iValue < nCount; ++iValue ) {
		nTotal += uint32_t( pData[iValue] == nNeedle );
	}
	return nTotal;
}

static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsFindNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept
{
	for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
		if ( pData[iWord] != 0 ) {
			return iWord;
		}
	}
	return std::numeric_limits<uint32_t>::max();
}

static SIR_FORCEINLINE void sirSIMDScalarOpsBitwiseWords( uint64_t *pOutput,
	const uint64_t *pLeft,
	const uint64_t *pRight,
	uint32_t nWords,
	SIRSIMDBitwiseOp eOp ) noexcept
{
	for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
		const uint64_t nLeft = pLeft[iWord];
		const uint64_t nRight = pRight[iWord];
		switch ( eOp ) {
		case SIRSIMDBitwiseOp::And:
			pOutput[iWord] = nLeft & nRight;
			break;
		case SIRSIMDBitwiseOp::Or:
			pOutput[iWord] = nLeft | nRight;
			break;
		case SIRSIMDBitwiseOp::Xor:
			pOutput[iWord] = nLeft ^ nRight;
			break;
		case SIRSIMDBitwiseOp::AndNot:
			pOutput[iWord] = nLeft & ~nRight;
			break;
		}
	}
}

static SIR_FORCEINLINE uint64_t sirSIMDScalarOpsCountIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	uint64_t nTotal = 0;
	for ( uint32_t iWord = 0; iWord < nWords; ++iWord ) {
		uint64_t nBits = pLeft[iWord] & pRight[iWord];
#if defined( __GNUC__ ) || defined( __clang__ )
		nTotal += uint32_t( __builtin_popcountll( nBits ) );
#else
		nBits -= ( nBits >> 1U ) & UINT64_C( 0x5555555555555555 );
		nBits = ( nBits & UINT64_C( 0x3333333333333333 ) ) + ( ( nBits >> 2U ) & UINT64_C( 0x3333333333333333 ) );
		nBits = ( nBits + ( nBits >> 4U ) ) & UINT64_C( 0x0f0f0f0f0f0f0f0f );
		nTotal += ( nBits * UINT64_C( 0x0101010101010101 ) ) >> 56;
#endif
	}
	return nTotal;
}

static SIR_FORCEINLINE void sirSIMDScalarOpsUnpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept
{
	if ( nBits == 8 ) {
		memcpy( pOutput, pPacked, nValues );
		return;
	}

	const uint32_t nMask = ( uint32_t( 1 ) << nBits ) - 1;
	for ( uint32_t iValue = 0; iValue < nValues; ++iValue ) {
		const uint64_t nBit = uint64_t( iValue ) * nBits;
		pOutput[iValue] = uint8_t( uint8_t( pPacked[nBit >> 3U] >> ( nBit & 7U ) ) & nMask );
	}
}

static SIR_FORCEINLINE void sirSIMDScalarOpsLowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	sirSIMDScalarOpsConvertAscii<true>( pOutput, pInput, nBytes );
}

static SIR_FORCEINLINE void sirSIMDScalarOpsUpperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	sirSIMDScalarOpsConvertAscii<false>( pOutput, pInput, nBytes );
}

// Select the first smallest extent satisfying an aligned request.
static SIR_FORCEINLINE uint32_t sirSIMDScalarOpsBestFit32( const SIRSIMDExtentRange& rRange,
	uint32_t nMinimum,
	uint32_t nAlignment,
	uint32_t nBestBytes ) noexcept
{
	uint32_t iBest = UINT32_MAX;
	for ( uint32_t i = 0; i < rRange.nCount; ++i ) {
		const uint32_t nSize = rRange.pSizes[i];
		if ( nSize < nMinimum || nSize >= nBestBytes ) {
			continue;
		}
		const uint32_t nPadding = ( 0u - rRange.pOffsets[i] ) & ( nAlignment - 1 );
		if ( nPadding > nSize - nMinimum ) {
			continue;
		}
		iBest = i;
		nBestBytes = nSize;
		if ( nSize == nMinimum ) {
			break;
		}
	}
	return iBest;
}

static SIR_FORCEINLINE bool sirSIMDScalarOpsAnyMasked32( const SIRSIMDKeyRange& rRange, uint32_t nOffset, uint32_t nMask ) noexcept
{
	const uint8_t *pBytes = static_cast<const uint8_t *>( rRange.pData );
	for ( uint32_t i = 0; i < rRange.nCount; ++i ) {
		uint32_t nValue;
		memcpy( &nValue, pBytes + size_t( i ) * rRange.nStride + nOffset, sizeof( nValue ) );
		if ( nValue & nMask ) {
			return true;
		}
	}
	return false;
}

static SIR_FORCEINLINE bool sirSIMDScalarOpsEqualsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept
{
	for ( uint32_t i = 0; i < nBytes; ++i ) {
		const uint8_t nLeft = pLeft[i];
		const uint8_t nRight = pRight[i];
		const uint8_t nFoldLeft = nLeft | ( nLeft >= 'A' && nLeft <= 'Z' ? 32 : 0 );
		const uint8_t nFoldRight = nRight | ( nRight >= 'A' && nRight <= 'Z' ? 32 : 0 );
		if ( nFoldLeft != nFoldRight ) {
			return false;
		}
	}
	return true;
}

static SIR_FORCEINLINE uint32_t sirSIMDReadPacked32( const uint64_t *pWords, uint64_t iBit, uint32_t nBits ) noexcept
{
	const uint32_t nShift = static_cast<uint32_t>( iBit & 63 );
	const uint64_t *pWord = pWords + ( iBit >> 6 );
	uint64_t nValue = pWord[0] >> nShift;
	if ( nBits > 64 - nShift ) {
		nValue |= pWord[1] << ( 64 - nShift );
	}
	return static_cast<uint32_t>( nValue & ( ( UINT64_C( 1 ) << nBits ) - 1 ) );
}

#endif // __SIR_SIMDSCALAROPS_H__
