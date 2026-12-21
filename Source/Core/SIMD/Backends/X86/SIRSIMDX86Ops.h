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

#ifndef __SIR_SIMDX86OPS_H__
#define __SIR_SIMDX86OPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/SIRSIMDBackends.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalarOps.h>
#include <Core/Base/SIRBitOps.h>

#if SIR_SIMD_X86
#include <emmintrin.h>
#if defined( _MSC_VER )
#include <intrin.h>
#endif

static SIR_FORCEINLINE uint32_t sirSSECountMask( uint32_t nMask ) noexcept
{
	nMask -= ( nMask >> 1U ) & 0x55555555U;
	nMask = ( nMask & 0x33333333U ) + ( ( nMask >> 2U ) & 0x33333333U );
	return ( ( nMask + ( nMask >> 4U ) ) & 0x0f0f0f0fU ) * 0x01010101u >> 24U;
}

static SIR_FORCEINLINE bool sirSIMDX86Equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept
{
	const uint8_t *pA = ( const uint8_t * )pLeft;
	const uint8_t *pB = ( const uint8_t * )pRight;
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szA = _mm_loadu_si128( ( const __m128i * )( pA + iByte ) );
		const __m128i szB = _mm_loadu_si128( ( const __m128i * )( pB + iByte ) );
		if ( ( uint32_t )_mm_movemask_epi8( _mm_cmpeq_epi8( szA, szB ) ) != 0xffffu ) {
			return false;
		}
	}
	if ( nBytes - iByte >= 8 ) {
		uint64_t nLeft, nRight;
		memcpy( &nLeft, pA + iByte, 8 );
		memcpy( &nRight, pB + iByte, 8 );
		if ( nLeft != nRight ) {
			return false;
		}
		iByte += 8;
	}
	if ( nBytes - iByte >= 4 ) {
		uint32_t nLeft, nRight;
		memcpy( &nLeft, pA + iByte, 4 );
		memcpy( &nRight, pB + iByte, 4 );
		if ( nLeft != nRight ) {
			return false;
		}
		iByte += 4;
	}
	if ( nBytes - iByte >= 2 ) {
		uint16_t nLeft, nRight;
		memcpy( &nLeft, pA + iByte, 2 );
		memcpy( &nRight, pB + iByte, 2 );
		if ( nLeft != nRight ) {
			return false;
		}
		iByte += 2;
	}
	return iByte == nBytes || pA[iByte] == pB[iByte];
}

static SIR_FORCEINLINE __m128i sirSIMDX86FoldAscii( __m128i vData ) noexcept
{
	const __m128i vLetters = _mm_and_si128( _mm_cmpgt_epi8( vData, _mm_set1_epi8( 'A' - 1 ) ), _mm_cmpgt_epi8( _mm_set1_epi8( 'Z' + 1 ), vData ) );
	return _mm_or_si128( vData, _mm_and_si128( vLetters, _mm_set1_epi8( 32 ) ) );
}

static SIR_FORCEINLINE bool sirSIMDX86EqualsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= 16; i += 16 ) {
		const __m128i vLeft = sirSIMDX86FoldAscii( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + i ) ) );
		const __m128i vRight = sirSIMDX86FoldAscii( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + i ) ) );
		if ( static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vLeft, vRight ) ) ) != 0xffffu ) {
			return false;
		}
	}
	return i == nBytes || sirSIMDScalarOpsEqualsAsciiInsensitive( pLeft + i, pRight + i, nBytes - i );
}

static SIR_FORCEINLINE uint32_t sirSIMDX86FindByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( szData, szTarget ) ) );
		if ( nMask != 0 ) {
#if defined( _MSC_VER )
			unsigned long iMatch = 0;
			_BitScanForward( &iMatch, nMask );
			return iByte + static_cast<uint32_t>( iMatch );
#else
			return iByte + static_cast<uint32_t>( __builtin_ctz( nMask ) );
#endif
		}
	}
	for ( ; iByte < nBytes; ++iByte ) {
		if ( pData[iByte] == nNeedle ) {
			return iByte;
		}
	}
	return UINT32_MAX;
}

static SIR_FORCEINLINE uint32_t sirSIMDX86MatchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t nMask = 0;
	uint32_t iByte = 0;
	for ( ; nValid - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		nMask |= static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( szData, szTarget ) ) ) << iByte;
	}
	for ( ; iByte < nValid; ++iByte ) {
		nMask |= static_cast<uint32_t>( pData[iByte] == nNeedle ) << iByte;
	}
	return nMask;
}

static SIR_FORCEINLINE uint32_t sirSIMDX86FindU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi32( static_cast<int>( nNeedle ) );
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 4; iValue += 4 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iValue ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_ps( _mm_castsi128_ps( _mm_cmpeq_epi32( szData, szTarget ) ) ) );
		if ( nMask != 0 ) {
#if defined( _MSC_VER )
			unsigned long iMatch = 0;
			_BitScanForward( &iMatch, nMask );
			return iValue + static_cast<uint32_t>( iMatch );
#else
			return iValue + static_cast<uint32_t>( __builtin_ctz( nMask ) );
#endif
		}
	}
	for ( ; iValue < nCount; ++iValue ) {
		if ( pData[iValue] == nNeedle ) {
			return iValue;
		}
	}
	return UINT32_MAX;
}

static SIR_FORCEINLINE uint32_t sirSIMDX86AsciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( szData ) );
		if ( nMask != 0 ) {
			return iByte + SIRBitOps::firstBit32( nMask );
		}
	}
	return iByte + sirSIMDScalarOpsAsciiPrefix( pData + iByte, nBytes - iByte );
}

static SIR_FORCEINLINE uint32_t sirSIMDX86FindLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t iEnd = nBytes;
	for ( ; iEnd >= 16; iEnd -= 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iEnd - 16 ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( szData, szTarget ) ) );
		if ( nMask != 0 ) {
			return iEnd - 16 + SIRBitOps::lastBit32( nMask );
		}
	}
	return sirSIMDScalarOpsFindLastByte( pData, iEnd, nNeedle );
}

static SIR_FORCEINLINE uint32_t sirSIMDX86FindNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		const uint32_t nMask = 0xffffu ^ static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( szData, szTarget ) ) );
		if ( nMask != 0 ) {
			return iByte + SIRBitOps::firstBit32( nMask );
		}
	}
	const uint32_t iTail = sirSIMDScalarOpsFindNotByte( pData + iByte, nBytes - iByte, nNeedle );
	return iTail == UINT32_MAX ? UINT32_MAX : iByte + iTail;
}

static SIR_FORCEINLINE uint32_t sirSIMDX86FindEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	const __m128i szFirst = _mm_set1_epi8( static_cast<char>( nFirst ) );
	const __m128i szSecond = _mm_set1_epi8( static_cast<char>( nSecond ) );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		const __m128i szMatch = _mm_or_si128( _mm_cmpeq_epi8( szData, szFirst ), _mm_cmpeq_epi8( szData, szSecond ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_epi8( szMatch ) );
		if ( nMask != 0 ) {
			return iByte + SIRBitOps::firstBit32( nMask );
		}
	}
	const uint32_t iTail = sirSIMDScalarOpsFindEitherByte( pData + iByte, nBytes - iByte, nFirst, nSecond );
	return iTail == UINT32_MAX ? UINT32_MAX : iByte + iTail;
}

static SIR_FORCEINLINE uint32_t sirSIMDX86EitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	const __m128i szFirst = _mm_set1_epi8( static_cast<char>( nFirst ) );
	const __m128i szSecond = _mm_set1_epi8( static_cast<char>( nSecond ) );
	uint32_t nMask = 0;
	uint32_t iByte = 0;
	for ( ; nValid - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		const __m128i szMatch = _mm_or_si128( _mm_cmpeq_epi8( szData, szFirst ), _mm_cmpeq_epi8( szData, szSecond ) );
		nMask |= static_cast<uint32_t>( _mm_movemask_epi8( szMatch ) ) << iByte;
	}
	return iByte == nValid ? nMask : nMask | ( sirSIMDScalarOpsEitherMask( pData + iByte, nValid - iByte, nFirst, nSecond ) << iByte );
}

static SIR_FORCEINLINE uint32_t sirSIMDX86HighMask( const uint8_t *pData, uint32_t nValid ) noexcept
{
	uint32_t nMask = 0;
	uint32_t iByte = 0;
	for ( ; nValid - iByte >= 16; iByte += 16 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iByte ) );
		nMask |= static_cast<uint32_t>( _mm_movemask_epi8( szData ) ) << iByte;
	}
	return iByte == nValid ? nMask : nMask | ( sirSIMDScalarOpsHighMask( pData + iByte, nValid - iByte ) << iByte );
}

static SIR_FORCEINLINE uint32_t sirSIMDX86CountEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi32( static_cast<int>( nNeedle ) );
	uint32_t nTotal = 0;
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 4; iValue += 4 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iValue ) );
		const uint32_t nMask = static_cast<uint32_t>( _mm_movemask_ps( _mm_castsi128_ps( _mm_cmpeq_epi32( szData, szTarget ) ) ) );
		nTotal += sirSSECountMask( nMask );
	}
	return nTotal + sirSIMDScalarOpsCountEqualU32( pData + iValue, nCount - iValue, nNeedle );
}

static SIR_FORCEINLINE uint32_t sirSIMDX86FindNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept
{
	const __m128i szZero = _mm_setzero_si128();
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 2; iWord += 2 ) {
		const __m128i szData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData + iWord ) );
		if ( _mm_movemask_epi8( _mm_cmpeq_epi32( szData, szZero ) ) != 0xffff ) {
			return pData[iWord] ? iWord : iWord + 1;
		}
	}
	const uint32_t iTail = sirSIMDScalarOpsFindNonzeroU64( pData + iWord, nWords - iWord );
	return iTail == UINT32_MAX ? UINT32_MAX : iWord + iTail;
}

static SIR_FORCEINLINE void sirSIMDX86BitwiseWords( uint64_t *pOutput,
	const uint64_t *pLeft,
	const uint64_t *pRight,
	uint32_t nWords,
	SIRSIMDBitwiseOp eOp ) noexcept
{
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 2; iWord += 2 ) {
		const __m128i szLeft = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft + iWord ) );
		const __m128i szRight = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight + iWord ) );
		__m128i szResult;
		switch ( eOp ) {
		case SIRSIMDBitwiseOp::And:
			szResult = _mm_and_si128( szLeft, szRight );
			break;
		case SIRSIMDBitwiseOp::Or:
			szResult = _mm_or_si128( szLeft, szRight );
			break;
		case SIRSIMDBitwiseOp::Xor:
			szResult = _mm_xor_si128( szLeft, szRight );
			break;
		case SIRSIMDBitwiseOp::AndNot:
			szResult = _mm_andnot_si128( szRight, szLeft );
			break;
		default:
			return;
		}
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + iWord ), szResult );
	}
	sirSIMDScalarOpsBitwiseWords( pOutput + iWord, pLeft + iWord, pRight + iWord, nWords - iWord, eOp );
}

static SIR_FORCEINLINE void sirSIMDX86UnpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept
{
	if ( nBits != 4 ) {
		sirSIMDScalarOpsUnpackFixedU8( pOutput, pPacked, nValues, nBits );
		return;
	}
	const __m128i szNibble = _mm_set1_epi8( 0x0f );
	uint32_t iValue = 0;
	for ( ; nValues - iValue >= 32; iValue += 32 ) {
		const __m128i szPacked = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pPacked + iValue / 2 ) );
		const __m128i szLo = _mm_and_si128( szPacked, szNibble );
		const __m128i szHi = _mm_and_si128( _mm_srli_epi16( szPacked, 4 ), szNibble );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + iValue ), _mm_unpacklo_epi8( szLo, szHi ) );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + iValue + 16 ), _mm_unpackhi_epi8( szLo, szHi ) );
	}
	sirSIMDScalarOpsUnpackFixedU8( pOutput + iValue, pPacked + iValue / 2, nValues - iValue, nBits );
}

static SIR_FORCEINLINE void sirSIMDX86LowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	const __m128i szLow = _mm_set1_epi8( 'A' - 1 );
	const __m128i szHigh = _mm_set1_epi8( 'Z' + 1 );
	const __m128i szCaseBit = _mm_set1_epi8( 32 );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szInput = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput + iByte ) );
		const __m128i szLetters = _mm_and_si128( _mm_cmpgt_epi8( szInput, szLow ), _mm_cmpgt_epi8( szHigh, szInput ) );
		const __m128i szOutput = _mm_or_si128( szInput, _mm_and_si128( szLetters, szCaseBit ) );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + iByte ), szOutput );
	}
	sirSIMDScalarOpsLowerAscii( pOutput + iByte, pInput + iByte, nBytes - iByte );
}

static SIR_FORCEINLINE void sirSIMDX86UpperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	const __m128i szLow = _mm_set1_epi8( 'a' - 1 );
	const __m128i szHigh = _mm_set1_epi8( 'z' + 1 );
	const __m128i szCaseBit = _mm_set1_epi8( 32 );
	uint32_t iByte = 0;
	for ( ; nBytes - iByte >= 16; iByte += 16 ) {
		const __m128i szInput = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput + iByte ) );
		const __m128i szLetters = _mm_and_si128( _mm_cmpgt_epi8( szInput, szLow ), _mm_cmpgt_epi8( szHigh, szInput ) );
		const __m128i szOutput = _mm_andnot_si128( _mm_and_si128( szLetters, szCaseBit ), szInput );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + iByte ), szOutput );
	}
	sirSIMDScalarOpsUpperAscii( pOutput + iByte, pInput + iByte, nBytes - iByte );
}

#endif

#endif // __SIR_SIMDX86OPS_H__
