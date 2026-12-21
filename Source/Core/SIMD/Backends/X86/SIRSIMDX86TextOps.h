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

#ifndef __SIR_SIMDX86TEXTOPS_H__
#define __SIR_SIMDX86TEXTOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/SIRSIMDTextOps.h>
#include <immintrin.h>
#include <Core/SIMD/Backends/X86/SIRSIMDX86Inline.h>

namespace
{

struct SIRSIMDText128
{
	static constexpr uint32_t WIDTH = 16;
	using NeedleVector = __m128i;
	using BroadcastVector = __m128i;

	static SIR_FORCEINLINE NeedleVector broadcast( uint8_t nByte ) noexcept
	{
		return _mm_set1_epi8( static_cast<char>( nByte ) );
	}

	static SIR_FORCEINLINE NeedleVector load( const uint8_t *p ) noexcept
	{
		return _mm_loadu_si128( reinterpret_cast<const __m128i *>( p ) );
	}

	static SIR_FORCEINLINE NeedleVector
	candidateVector( const uint8_t *p, uint32_t iMiddle, uint32_t iTail, NeedleVector vFirst, NeedleVector vMiddle, NeedleVector vLast ) noexcept
	{
		const NeedleVector vA = _mm_cmpeq_epi8( load( p ), vFirst );
		const NeedleVector vB = _mm_cmpeq_epi8( load( p + iMiddle ), vMiddle );
		const NeedleVector vC = _mm_cmpeq_epi8( load( p + iTail ), vLast );
		return _mm_and_si128( _mm_and_si128( vA, vB ), vC );
	}

	static SIR_FORCEINLINE NeedleVector combineCandidates( NeedleVector vA, NeedleVector vB ) noexcept
	{
		return _mm_or_si128( vA, vB );
	}

	static SIR_FORCEINLINE uint64_t candidateMask( NeedleVector v ) noexcept
	{
		return static_cast<uint32_t>( _mm_movemask_epi8( v ) );
	}

	static SIR_FORCEINLINE SIRSIMDTextCounts countBlock( const uint8_t *pData ) noexcept
	{
		const NeedleVector v = load( pData );
		const NeedleVector vCont = _mm_cmpeq_epi8( _mm_and_si128( v, broadcast( 0xc0 ) ), broadcast( 0x80 ) );
		return { sirTextPopcount( candidateMask( _mm_cmpeq_epi8( v, broadcast( 10 ) ) ) ), WIDTH - sirTextPopcount( candidateMask( vCont ) ) };
	}

	static SIR_FORCEINLINE uint64_t equalMask( const uint8_t *pData, uint8_t nByte ) noexcept
	{
		return static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8(
			_mm_cmpeq_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData ) ), _mm_set1_epi8( static_cast<char>( nByte ) ) ) ) ) );
	}

	static SIR_FORCEINLINE uint64_t highMask( const uint8_t *pData ) noexcept
	{
		return static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData ) ) ) ) );
	}

	static SIR_FORCEINLINE uint64_t rangeMask( const uint8_t *pData, uint8_t nLow, uint8_t nHigh ) noexcept
	{
		const __m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData ) );
		return static_cast<uint64_t>(
			static_cast<uint32_t>( _mm_movemask_epi8( _mm_and_si128( _mm_cmpeq_epi8( _mm_max_epu8( v, _mm_set1_epi8( static_cast<char>( nLow ) ) ), v ),
				_mm_cmpeq_epi8( _mm_min_epu8( v, _mm_set1_epi8( static_cast<char>( nHigh ) ) ), v ) ) ) ) );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		rCont = rangeMask( pData, 0x80, 0xbf );
		rTwo = rangeMask( pData, 0xc2, 0xdf );
		rThree = rangeMask( pData, 0xe0, 0xef );
		rFour = rangeMask( pData, 0xf0, 0xf4 );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		return sirTextClassMask<SIRSIMDText128>( pData, eClass );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE __m128i fold( __m128i v ) noexcept
	{
		const __m128i vLetters = _mm_and_si128( _mm_cmpgt_epi8( v, _mm_set1_epi8( static_cast<char>( bUpper ? 'a' - 1 : 'A' - 1 ) ) ),
			_mm_cmpgt_epi8( _mm_set1_epi8( static_cast<char>( bUpper ? 'z' + 1 : 'Z' + 1 ) ), v ) );
		return _mm_xor_si128( v, _mm_and_si128( vLetters, _mm_set1_epi8( static_cast<char>( 32 ) ) ) );
	}

	template <bool bInsensitive>
	static SIR_FORCEINLINE uint64_t differenceMask( const uint8_t *pLeft, const uint8_t *pRight ) noexcept
	{
		__m128i vLeft = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pLeft ) );
		__m128i vRight = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pRight ) );
		if constexpr ( bInsensitive ) {
			vLeft = fold<false>( vLeft );
			vRight = fold<false>( vRight );
		}
		return static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vLeft, vRight ) ) ) ) ^ sirTextLowMask( WIDTH );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE void changeCase( uint8_t *pOutput, const uint8_t *pInput ) noexcept
	{
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput ), fold<bUpper>( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput ) ) ) );
	}

	static SIR_FORCEINLINE __m128i pack( __m128i v ) noexcept
	{
		v = _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x003f003f003f003f ) ) ),
			_mm_and_si128( _mm_srli_epi64( v, 2 ), _mm_set1_epi64x( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ) );
		v = _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x00000fff00000fff ) ) ),
			_mm_and_si128( _mm_srli_epi64( v, 4 ), _mm_set1_epi64x( UINT64_C( 0x00fff00000fff000 ) ) ) );
		return _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x0000000000ffffff ) ) ),
			_mm_and_si128( _mm_srli_epi64( v, 8 ), _mm_set1_epi64x( UINT64_C( 0x0000ffffff000000 ) ) ) );
	}

	static SIR_FORCEINLINE __m128i unpack( __m128i v ) noexcept
	{
		v = _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x0000000000ffffff ) ) ),
			_mm_slli_epi64( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x0000ffffff000000 ) ) ), 8 ) );
		v = _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x00000fff00000fff ) ) ),
			_mm_slli_epi64( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x00fff00000fff000 ) ) ), 4 ) );
		return _mm_or_si128( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x003f003f003f003f ) ) ),
			_mm_slli_epi64( _mm_and_si128( v, _mm_set1_epi64x( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ), 2 ) );
	}
};

template <class V, bool bUnpack>
static void sirTextPackBatch16( const uint64_t *pInput, uint64_t *pOutput, uint32_t nGroups ) noexcept
{
	uint32_t i = 0;
	for ( ; nGroups - i >= 2; i += 2 ) {
		const __m128i vInput = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput + i ) );
		const __m128i vOutput = bUnpack ? V::unpack( vInput ) : V::pack( vInput );
		_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + i ), vOutput );
	}
	for ( ; i < nGroups; ++i ) {
		pOutput[i] = bUnpack ? SIRSIMDInline::unpackCodes( pInput[i] ) : SIRSIMDInline::packCodes( pInput[i] );
	}
}

template <bool bShuffle = false>
static void sirTextDecimalBatch16( const uint32_t *pValues, char *pOutput, uint32_t nValues ) noexcept
{
	uint32_t i = 0;
	for ( ; nValues - i >= 2; i += 2 ) {
		const uint32_t nUpperA = pValues[i] / 10000;
		const uint32_t nUpperB = pValues[i + 1] / 10000;
		const uint32_t nA = nUpperA | ( ( pValues[i] - nUpperA * 10000 ) << 16 );
		const uint32_t nB = nUpperB | ( ( pValues[i + 1] - nUpperB * 10000 ) << 16 );
		const __m128i vGroups = _mm_setr_epi32( static_cast<int>( nA ), static_cast<int>( nB ), 0, 0 );
		const __m128i vHundreds = _mm_srli_epi16( _mm_mulhi_epu16( vGroups, _mm_set1_epi16( 5243 ) ), 3 );
		const __m128i vRest = _mm_sub_epi16( vGroups, _mm_mullo_epi16( vHundreds, _mm_set1_epi16( 100 ) ) );
		const __m128i vPairs = _mm_unpacklo_epi16( vHundreds, vRest );
		const __m128i vTens = _mm_srli_epi16( _mm_mulhi_epu16( vPairs, _mm_set1_epi16( static_cast<short>( 52429 ) ) ), 3 );
		const __m128i vOnes = _mm_sub_epi16( vPairs, _mm_mullo_epi16( vTens, _mm_set1_epi16( 10 ) ) );
#if defined( SIR_SIMD_TEXT_COMPILE_SSSE3 )
		if constexpr ( bShuffle ) {
			const __m128i vDigits = _mm_shuffle_epi8( _mm_packus_epi16( vTens, vOnes ), _mm_setr_epi8( 0, 8, 1, 9, 2, 10, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15 ) );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + static_cast<size_t>( i ) * 8 ), _mm_add_epi8( vDigits, _mm_set1_epi8( '0' ) ) );
		} else
#endif
		{
			const __m128i vLo = _mm_add_epi16( _mm_unpacklo_epi16( vTens, vOnes ), _mm_set1_epi16( '0' ) );
			const __m128i vHi = _mm_add_epi16( _mm_unpackhi_epi16( vTens, vOnes ), _mm_set1_epi16( '0' ) );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pOutput + static_cast<size_t>( i ) * 8 ), _mm_packus_epi16( vLo, vHi ) );
		}
	}
	for ( ; i < nValues; ++i ) {
		SIRSIMDX86Inline::writeDecimal8( pValues[i], pOutput + static_cast<size_t>( i ) * 8 );
	}
}
#if defined( SIR_SIMD_TEXT_COMPILE_256 )
struct SIRSIMDText256
{
	static constexpr uint32_t WIDTH = 32;
	using NeedleVector = __m256i;
	using BroadcastVector = __m256i;

	static SIR_FORCEINLINE NeedleVector broadcast( uint8_t nByte ) noexcept
	{
		return _mm256_set1_epi8( static_cast<char>( nByte ) );
	}

	static SIR_FORCEINLINE NeedleVector load( const uint8_t *p ) noexcept
	{
		return _mm256_loadu_si256( reinterpret_cast<const __m256i *>( p ) );
	}

	static SIR_FORCEINLINE NeedleVector
	candidateVector( const uint8_t *p, uint32_t iMiddle, uint32_t iTail, NeedleVector vFirst, NeedleVector vMiddle, NeedleVector vLast ) noexcept
	{
		const NeedleVector vA = _mm256_cmpeq_epi8( load( p ), vFirst );
		const NeedleVector vB = _mm256_cmpeq_epi8( load( p + iMiddle ), vMiddle );
		const NeedleVector vC = _mm256_cmpeq_epi8( load( p + iTail ), vLast );
		return _mm256_and_si256( _mm256_and_si256( vA, vB ), vC );
	}

	static SIR_FORCEINLINE NeedleVector combineCandidates( NeedleVector vA, NeedleVector vB ) noexcept
	{
		return _mm256_or_si256( vA, vB );
	}

	static SIR_FORCEINLINE uint64_t candidateMask( NeedleVector v ) noexcept
	{
		return static_cast<uint32_t>( _mm256_movemask_epi8( v ) );
	}

	static SIR_FORCEINLINE SIRSIMDTextCounts countBlock( const uint8_t *pData ) noexcept
	{
		const NeedleVector v = load( pData );
		const NeedleVector vCont = _mm256_cmpeq_epi8( _mm256_and_si256( v, broadcast( 0xc0 ) ), broadcast( 0x80 ) );
		return { sirTextPopcount( candidateMask( _mm256_cmpeq_epi8( v, broadcast( 10 ) ) ) ), WIDTH - sirTextPopcount( candidateMask( vCont ) ) };
	}

	static SIR_FORCEINLINE uint64_t equalMask( const uint8_t *pData, uint8_t nByte ) noexcept
	{
		return static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8(
			_mm256_cmpeq_epi8( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) ), _mm256_set1_epi8( static_cast<char>( nByte ) ) ) ) ) );
	}

	static SIR_FORCEINLINE uint64_t highMask( const uint8_t *pData ) noexcept
	{
		return static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) ) ) ) );
	}

	static SIR_FORCEINLINE uint64_t rangeMask( const uint8_t *pData, uint8_t nLow, uint8_t nHigh ) noexcept
	{
		const __m256i v = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) );
		return static_cast<uint64_t>( static_cast<uint32_t>(
			_mm256_movemask_epi8( _mm256_and_si256( _mm256_cmpeq_epi8( _mm256_max_epu8( v, _mm256_set1_epi8( static_cast<char>( nLow ) ) ), v ),
				_mm256_cmpeq_epi8( _mm256_min_epu8( v, _mm256_set1_epi8( static_cast<char>( nHigh ) ) ), v ) ) ) ) );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		rCont = rangeMask( pData, 0x80, 0xbf );
		rTwo = rangeMask( pData, 0xc2, 0xdf );
		rThree = rangeMask( pData, 0xe0, 0xef );
		rFour = rangeMask( pData, 0xf0, 0xf4 );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		return sirTextClassMask<SIRSIMDText256>( pData, eClass );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE __m256i fold( __m256i v ) noexcept
	{
		const __m256i vLetters = _mm256_and_si256( _mm256_cmpgt_epi8( v, _mm256_set1_epi8( static_cast<char>( bUpper ? 'a' - 1 : 'A' - 1 ) ) ),
			_mm256_cmpgt_epi8( _mm256_set1_epi8( static_cast<char>( bUpper ? 'z' + 1 : 'Z' + 1 ) ), v ) );
		return _mm256_xor_si256( v, _mm256_and_si256( vLetters, _mm256_set1_epi8( static_cast<char>( 32 ) ) ) );
	}

	template <bool bInsensitive>
	static SIR_FORCEINLINE uint64_t differenceMask( const uint8_t *pLeft, const uint8_t *pRight ) noexcept
	{
		__m256i vLeft = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pLeft ) );
		__m256i vRight = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pRight ) );
		if constexpr ( bInsensitive ) {
			vLeft = fold<false>( vLeft );
			vRight = fold<false>( vRight );
		}
		return static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vLeft, vRight ) ) ) ) ^ sirTextLowMask( WIDTH );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE void changeCase( uint8_t *pOutput, const uint8_t *pInput ) noexcept
	{
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput ), fold<bUpper>( _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pInput ) ) ) );
	}

	static SIR_FORCEINLINE __m256i pack( __m256i v ) noexcept
	{
		v = _mm256_or_si256( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x003f003f003f003f ) ) ),
			_mm256_and_si256( _mm256_srli_epi64( v, 2 ), _mm256_set1_epi64x( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ) );
		v = _mm256_or_si256( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x00000fff00000fff ) ) ),
			_mm256_and_si256( _mm256_srli_epi64( v, 4 ), _mm256_set1_epi64x( UINT64_C( 0x00fff00000fff000 ) ) ) );
		return _mm256_or_si256( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x0000000000ffffff ) ) ),
			_mm256_and_si256( _mm256_srli_epi64( v, 8 ), _mm256_set1_epi64x( UINT64_C( 0x0000ffffff000000 ) ) ) );
	}

	static SIR_FORCEINLINE __m256i unpack( __m256i v ) noexcept
	{
		v = _mm256_or_si256( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x0000000000ffffff ) ) ),
			_mm256_slli_epi64( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x0000ffffff000000 ) ) ), 8 ) );
		v = _mm256_or_si256( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x00000fff00000fff ) ) ),
			_mm256_slli_epi64( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x00fff00000fff000 ) ) ), 4 ) );
		return _mm256_or_si256( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x003f003f003f003f ) ) ),
			_mm256_slli_epi64( _mm256_and_si256( v, _mm256_set1_epi64x( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ), 2 ) );
	}
};

template <class V, bool bUnpack>
static void sirTextPackBatch32( const uint64_t *pInput, uint64_t *pOutput, uint32_t nGroups ) noexcept
{
	uint32_t i = 0;
	for ( ; nGroups - i >= 4; i += 4 ) {
		const __m256i vInput = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pInput + i ) );
		const __m256i vOutput = bUnpack ? V::unpack( vInput ) : V::pack( vInput );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + i ), vOutput );
	}
	for ( ; i < nGroups; ++i ) {
		pOutput[i] = bUnpack ? SIRSIMDInline::unpackCodes( pInput[i] ) : SIRSIMDInline::packCodes( pInput[i] );
	}
}

static void sirTextDecimalBatch32( const uint32_t *pValues, char *pOutput, uint32_t nValues ) noexcept
{
	uint32_t i = 0;
	for ( ; nValues - i >= 4; i += 4 ) {
		const uint32_t nUpper0 = pValues[i + 0] / 10000;
		const uint32_t nGroup0 = nUpper0 | ( ( pValues[i + 0] - nUpper0 * 10000 ) << 16 );
		const uint32_t nUpper1 = pValues[i + 1] / 10000;
		const uint32_t nGroup1 = nUpper1 | ( ( pValues[i + 1] - nUpper1 * 10000 ) << 16 );
		const uint32_t nUpper2 = pValues[i + 2] / 10000;
		const uint32_t nGroup2 = nUpper2 | ( ( pValues[i + 2] - nUpper2 * 10000 ) << 16 );
		const uint32_t nUpper3 = pValues[i + 3] / 10000;
		const uint32_t nGroup3 = nUpper3 | ( ( pValues[i + 3] - nUpper3 * 10000 ) << 16 );
		const __m256i vGroups =
			_mm256_setr_epi32( static_cast<int>( nGroup0 ), static_cast<int>( nGroup1 ), 0, 0, static_cast<int>( nGroup2 ), static_cast<int>( nGroup3 ), 0, 0 );
		const __m256i vHundreds = _mm256_srli_epi16( _mm256_mulhi_epu16( vGroups, _mm256_set1_epi16( 5243 ) ), 3 );
		const __m256i vRest = _mm256_sub_epi16( vGroups, _mm256_mullo_epi16( vHundreds, _mm256_set1_epi16( 100 ) ) );
		const __m256i vPairs = _mm256_unpacklo_epi16( vHundreds, vRest );
		const __m256i vTens = _mm256_srli_epi16( _mm256_mulhi_epu16( vPairs, _mm256_set1_epi16( static_cast<short>( 52429 ) ) ), 3 );
		const __m256i vOnes = _mm256_sub_epi16( vPairs, _mm256_mullo_epi16( vTens, _mm256_set1_epi16( 10 ) ) );
		const __m256i vDigits = _mm256_or_si256( vTens, _mm256_slli_epi16( vOnes, 8 ) );
		_mm256_storeu_si256( reinterpret_cast<__m256i *>( pOutput + static_cast<size_t>( i ) * 8 ), _mm256_add_epi8( vDigits, _mm256_set1_epi8( '0' ) ) );
	}
	for ( ; i < nValues; ++i ) {
		SIRSIMDX86Inline::writeDecimal8( pValues[i], pOutput + static_cast<size_t>( i ) * 8 );
	}
}
#endif
#if defined( SIR_SIMD_TEXT_COMPILE_512 )
struct SIRSIMDText512
{
	static constexpr uint32_t WIDTH = 64;
	using NeedleVector = uint64_t;
	using BroadcastVector = __m512i;

	static SIR_FORCEINLINE __m512i broadcast( uint8_t nByte ) noexcept
	{
		return _mm512_set1_epi8( static_cast<char>( nByte ) );
	}

	static SIR_FORCEINLINE __m512i load( const uint8_t *p ) noexcept
	{
		return _mm512_loadu_si512( p );
	}

	static SIR_FORCEINLINE NeedleVector
	candidateVector( const uint8_t *p, uint32_t iMiddle, uint32_t iTail, __m512i vFirst, __m512i vMiddle, __m512i vLast ) noexcept
	{
		return _mm512_cmpeq_epi8_mask( load( p ), vFirst ) & _mm512_cmpeq_epi8_mask( load( p + iMiddle ), vMiddle ) &
			   _mm512_cmpeq_epi8_mask( load( p + iTail ), vLast );
	}

	static SIR_FORCEINLINE NeedleVector combineCandidates( NeedleVector nA, NeedleVector nB ) noexcept
	{
		return nA | nB;
	}

	static SIR_FORCEINLINE uint64_t candidateMask( NeedleVector nMask ) noexcept
	{
		return nMask;
	}

	static SIR_FORCEINLINE SIRSIMDTextCounts countBlock( const uint8_t *pData ) noexcept
	{
		const __m512i v = load( pData );
		return { sirTextPopcount( _mm512_cmpeq_epi8_mask( v, broadcast( 10 ) ) ),
			WIDTH - sirTextPopcount( _mm512_cmpeq_epi8_mask( _mm512_and_si512( v, broadcast( 0xc0 ) ), broadcast( 0x80 ) ) ) };
	}

	static SIR_FORCEINLINE uint64_t equalMask( const uint8_t *pData, uint8_t nByte ) noexcept
	{
		return static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( _mm512_loadu_si512( pData ), _mm512_set1_epi8( static_cast<char>( nByte ) ) ) );
	}

	static SIR_FORCEINLINE uint64_t highMask( const uint8_t *pData ) noexcept
	{
		return static_cast<uint64_t>( _mm512_movepi8_mask( _mm512_loadu_si512( pData ) ) );
	}

	static SIR_FORCEINLINE uint64_t rangeMask( const uint8_t *pData, uint8_t nLow, uint8_t nHigh ) noexcept
	{
		const __m512i v = _mm512_loadu_si512( pData );
		return ( static_cast<uint64_t>( _mm512_cmpge_epu8_mask( v, _mm512_set1_epi8( static_cast<char>( nLow ) ) ) ) &
				 static_cast<uint64_t>( _mm512_cmple_epu8_mask( v, _mm512_set1_epi8( static_cast<char>( nHigh ) ) ) ) );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		rCont = rangeMask( pData, 0x80, 0xbf );
		rTwo = rangeMask( pData, 0xc2, 0xdf );
		rThree = rangeMask( pData, 0xe0, 0xef );
		rFour = rangeMask( pData, 0xf0, 0xf4 );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		return sirTextClassMask<SIRSIMDText512>( pData, eClass );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE __m512i fold( __m512i v ) noexcept
	{
		const uint64_t nLetters = _mm512_cmple_epu8_mask( _mm512_sub_epi8( v, broadcast( bUpper ? 'a' : 'A' ) ), broadcast( 25 ) );
		return _mm512_mask_mov_epi8( v, nLetters, _mm512_xor_si512( v, _mm512_set1_epi8( static_cast<char>( 32 ) ) ) );
	}

	template <bool bInsensitive>
	static SIR_FORCEINLINE uint64_t differenceMask( const uint8_t *pLeft, const uint8_t *pRight ) noexcept
	{
		__m512i vLeft = _mm512_loadu_si512( pLeft );
		__m512i vRight = _mm512_loadu_si512( pRight );
		if constexpr ( bInsensitive ) {
			vLeft = fold<false>( vLeft );
			vRight = fold<false>( vRight );
		}
		return static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( vLeft, vRight ) ) ^ sirTextLowMask( WIDTH );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE void changeCase( uint8_t *pOutput, const uint8_t *pInput ) noexcept
	{
		_mm512_storeu_si512( pOutput, fold<bUpper>( _mm512_loadu_si512( pInput ) ) );
	}

	static SIR_FORCEINLINE __m512i pack( __m512i v ) noexcept
	{
		v = _mm512_or_si512( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x003f003f003f003f ) ) ),
			_mm512_and_si512( _mm512_srli_epi64( v, 2 ), _mm512_set1_epi64( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ) );
		v = _mm512_or_si512( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x00000fff00000fff ) ) ),
			_mm512_and_si512( _mm512_srli_epi64( v, 4 ), _mm512_set1_epi64( UINT64_C( 0x00fff00000fff000 ) ) ) );
		return _mm512_or_si512( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x0000000000ffffff ) ) ),
			_mm512_and_si512( _mm512_srli_epi64( v, 8 ), _mm512_set1_epi64( UINT64_C( 0x0000ffffff000000 ) ) ) );
	}

	static SIR_FORCEINLINE __m512i unpack( __m512i v ) noexcept
	{
		v = _mm512_or_si512( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x0000000000ffffff ) ) ),
			_mm512_slli_epi64( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x0000ffffff000000 ) ) ), 8 ) );
		v = _mm512_or_si512( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x00000fff00000fff ) ) ),
			_mm512_slli_epi64( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x00fff00000fff000 ) ) ), 4 ) );
		return _mm512_or_si512( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x003f003f003f003f ) ) ),
			_mm512_slli_epi64( _mm512_and_si512( v, _mm512_set1_epi64( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ), 2 ) );
	}
};

template <class V, bool bUnpack>
static void sirTextPackBatch64( const uint64_t *pInput, uint64_t *pOutput, uint32_t nGroups ) noexcept
{
	uint32_t i = 0;
	for ( ; nGroups - i >= 8; i += 8 ) {
		const __m512i vInput = _mm512_loadu_si512( pInput + i );
		const __m512i vOutput = bUnpack ? V::unpack( vInput ) : V::pack( vInput );
		_mm512_storeu_si512( pOutput + i, vOutput );
	}
	for ( ; i < nGroups; ++i ) {
		pOutput[i] = bUnpack ? SIRSIMDInline::unpackCodes( pInput[i] ) : SIRSIMDInline::packCodes( pInput[i] );
	}
}

static void sirTextDecimalBatch64( const uint32_t *pValues, char *pOutput, uint32_t nValues ) noexcept
{
	uint32_t i = 0;
	for ( ; nValues - i >= 8; i += 8 ) {
		const uint32_t nUpper0 = pValues[i + 0] / 10000;
		const uint32_t nGroup0 = nUpper0 | ( ( pValues[i + 0] - nUpper0 * 10000 ) << 16 );
		const uint32_t nUpper1 = pValues[i + 1] / 10000;
		const uint32_t nGroup1 = nUpper1 | ( ( pValues[i + 1] - nUpper1 * 10000 ) << 16 );
		const uint32_t nUpper2 = pValues[i + 2] / 10000;
		const uint32_t nGroup2 = nUpper2 | ( ( pValues[i + 2] - nUpper2 * 10000 ) << 16 );
		const uint32_t nUpper3 = pValues[i + 3] / 10000;
		const uint32_t nGroup3 = nUpper3 | ( ( pValues[i + 3] - nUpper3 * 10000 ) << 16 );
		const uint32_t nUpper4 = pValues[i + 4] / 10000;
		const uint32_t nGroup4 = nUpper4 | ( ( pValues[i + 4] - nUpper4 * 10000 ) << 16 );
		const uint32_t nUpper5 = pValues[i + 5] / 10000;
		const uint32_t nGroup5 = nUpper5 | ( ( pValues[i + 5] - nUpper5 * 10000 ) << 16 );
		const uint32_t nUpper6 = pValues[i + 6] / 10000;
		const uint32_t nGroup6 = nUpper6 | ( ( pValues[i + 6] - nUpper6 * 10000 ) << 16 );
		const uint32_t nUpper7 = pValues[i + 7] / 10000;
		const uint32_t nGroup7 = nUpper7 | ( ( pValues[i + 7] - nUpper7 * 10000 ) << 16 );
		const __m512i vGroups = _mm512_setr_epi32( static_cast<int>( nGroup0 ),
			static_cast<int>( nGroup1 ),
			0,
			0,
			static_cast<int>( nGroup2 ),
			static_cast<int>( nGroup3 ),
			0,
			0,
			static_cast<int>( nGroup4 ),
			static_cast<int>( nGroup5 ),
			0,
			0,
			static_cast<int>( nGroup6 ),
			static_cast<int>( nGroup7 ),
			0,
			0 );
		const __m512i vHundreds = _mm512_srli_epi16( _mm512_mulhi_epu16( vGroups, _mm512_set1_epi16( 5243 ) ), 3 );
		const __m512i vRest = _mm512_sub_epi16( vGroups, _mm512_mullo_epi16( vHundreds, _mm512_set1_epi16( 100 ) ) );
		const __m512i vPairs = _mm512_unpacklo_epi16( vHundreds, vRest );
		const __m512i vTens = _mm512_srli_epi16( _mm512_mulhi_epu16( vPairs, _mm512_set1_epi16( static_cast<short>( 52429 ) ) ), 3 );
		const __m512i vOnes = _mm512_sub_epi16( vPairs, _mm512_mullo_epi16( vTens, _mm512_set1_epi16( 10 ) ) );
		const __m512i vDigits = _mm512_or_si512( vTens, _mm512_slli_epi16( vOnes, 8 ) );
		_mm512_storeu_si512( pOutput + static_cast<size_t>( i ) * 8, _mm512_add_epi8( vDigits, _mm512_set1_epi8( '0' ) ) );
	}
	for ( ; i < nValues; ++i ) {
		SIRSIMDX86Inline::writeDecimal8( pValues[i], pOutput + static_cast<size_t>( i ) * 8 );
	}
}
#endif
#if defined( SIR_SIMD_TEXT_COMPILE_SSSE3 )
struct SIRSIMDTextShuffle128 : public SIRSIMDText128
{
	static SIR_FORCEINLINE bool anyHigh4( const uint8_t *pData ) noexcept
	{
		const __m128i v =
			_mm_or_si128( _mm_or_si128( load( pData ), load( pData + WIDTH ) ), _mm_or_si128( load( pData + WIDTH * 2 ), load( pData + WIDTH * 3 ) ) );
		return _mm_movemask_epi8( v ) != 0;
	}

	static SIR_FORCEINLINE bool validUtf8Block( const uint8_t *pCurrent ) noexcept
	{
		const __m128i vCurrent = load( pCurrent );
		const __m128i vPrev = load( pCurrent - 1 );
		const __m128i vNibble = broadcast( 15 );
		const __m128i vPrevHi = _mm_and_si128( _mm_srli_epi16( vPrev, 4 ), vNibble );
		const __m128i vPrevLo = _mm_and_si128( vPrev, vNibble );
		const __m128i vCurrentHi = _mm_and_si128( _mm_srli_epi16( vCurrent, 4 ), vNibble );
		const __m128i vFlags =
			_mm_and_si128( _mm_and_si128( _mm_shuffle_epi8( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_PREV_HIGH ) ), vPrevHi ),
							   _mm_shuffle_epi8( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_PREV_LOW ) ), vPrevLo ) ),
				_mm_shuffle_epi8( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_CURRENT_HIGH ) ), vCurrentHi ) );
		const __m128i vMustContinue =
			_mm_or_si128( _mm_subs_epu8( load( pCurrent - 2 ), broadcast( 0xdf ) ), _mm_subs_epu8( load( pCurrent - 3 ), broadcast( 0xef ) ) );
		const __m128i vExpected = _mm_andnot_si128( _mm_cmpeq_epi8( vMustContinue, _mm_setzero_si128() ), broadcast( 128 ) );
		const __m128i vError = _mm_or_si128( _mm_xor_si128( vFlags, vExpected ), _mm_subs_epu8( vCurrent, broadcast( 0xf4 ) ) );
		return candidateMask( _mm_cmpeq_epi8( vError, _mm_setzero_si128() ) ) == sirTextLowMask( WIDTH );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		const uint32_t iClass = static_cast<uint32_t>( eClass );
		if ( iClass >= sizeof( SIR_SIMD_CLASS_TABLES ) / sizeof( SIR_SIMD_CLASS_TABLES[0] ) ) {
			return 0;
		}
		const SIRSIMDClassTable& rTable = SIR_SIMD_CLASS_TABLES[iClass];
		alignas( 16 ) static constexpr uint8_t SZ_BITS[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
		const __m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData ) );
		const __m128i vLo = _mm_and_si128( v, _mm_set1_epi8( 15 ) );
		const __m128i vHi = _mm_and_si128( _mm_srli_epi16( v, 4 ), _mm_set1_epi8( 15 ) );
		const __m128i vBit = _mm_shuffle_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_BITS ) ), vHi );
		const __m128i vLowTable = _mm_shuffle_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.szLow ) ), vLo );
		const __m128i vHighTable = _mm_shuffle_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.szHigh ) ), vLo );
		const uint64_t nLow = ( sirTextLowMask( WIDTH ) ^ static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8(
															  _mm_cmpeq_epi8( _mm_and_si128( vLowTable, vBit ), _mm_setzero_si128() ) ) ) ) );
		const uint64_t nHigh = ( sirTextLowMask( WIDTH ) ^ static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8(
															   _mm_cmpeq_epi8( _mm_and_si128( vHighTable, vBit ), _mm_setzero_si128() ) ) ) ) );
		const uint64_t nSign = static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( v ) ) );
		return ( nLow & ~nSign ) | ( nHigh & nSign );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_TYPE[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 4 };
		const __m128i v = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pData ) );
		const __m128i vHi = _mm_and_si128( _mm_srli_epi16( v, 4 ), _mm_set1_epi8( 15 ) );
		const __m128i vType = _mm_shuffle_epi8( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_TYPE ) ), vHi );
		rCont = static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vType, _mm_set1_epi8( 1 ) ) ) ) );
		rTwo = static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vType, _mm_set1_epi8( 2 ) ) ) ) ) &
			   ~rangeMask( pData, 0xc0, 0xc1 );
		rThree = static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vType, _mm_set1_epi8( 3 ) ) ) ) );
		rFour = static_cast<uint64_t>( static_cast<uint32_t>( _mm_movemask_epi8( _mm_cmpeq_epi8( vType, _mm_set1_epi8( 4 ) ) ) ) ) &
				~rangeMask( pData, 0xf5, 0xff );
	}

	static SIR_FORCEINLINE __m128i pack( __m128i v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_SHUFFLE[16] = { 0, 1, 2, 4, 5, 6, 128, 128, 8, 9, 10, 12, 13, 14, 128, 128 };
		const __m128i vPairs = _mm_maddubs_epi16( _mm_and_si128( v, _mm_set1_epi8( 63 ) ), _mm_set1_epi16( 0x4001 ) );
		const __m128i vQuads = _mm_madd_epi16( vPairs, _mm_set1_epi32( 0x10000001 ) );
		return _mm_shuffle_epi8( vQuads, _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_SHUFFLE ) ) );
	}

	static SIR_FORCEINLINE __m128i unpack( __m128i v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_SHUFFLE[16] = { 0, 1, 2, 128, 3, 4, 5, 128, 8, 9, 10, 128, 11, 12, 13, 128 };
		v = _mm_shuffle_epi8( v, _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_SHUFFLE ) ) );
		const __m128i vA = _mm_and_si128( v, _mm_set1_epi32( 0x00000fff ) );
		const __m128i vB = _mm_slli_epi32( _mm_and_si128( v, _mm_set1_epi32( 0x00fff000 ) ), 4 );
		v = _mm_or_si128( vA, vB );
		return _mm_or_si128( _mm_and_si128( v, _mm_set1_epi32( 0x003f003f ) ), _mm_slli_epi32( _mm_and_si128( v, _mm_set1_epi32( 0x0fc00fc0 ) ), 2 ) );
	}
};
#endif
#if defined( SIR_SIMD_TEXT_COMPILE_256 )
struct SIRSIMDTextShuffle256 : public SIRSIMDText256
{
	static SIR_FORCEINLINE bool anyHigh4( const uint8_t *pData ) noexcept
	{
		const __m256i v =
			_mm256_or_si256( _mm256_or_si256( load( pData ), load( pData + WIDTH ) ), _mm256_or_si256( load( pData + WIDTH * 2 ), load( pData + WIDTH * 3 ) ) );
		return _mm256_movemask_epi8( v ) != 0;
	}

	static SIR_FORCEINLINE bool validUtf8Block( const uint8_t *pCurrent ) noexcept
	{
		const __m256i vCurrent = load( pCurrent );
		const __m256i vPrev = load( pCurrent - 1 );
		const __m256i vNibble = broadcast( 15 );
		const __m256i vPrevHi = _mm256_and_si256( _mm256_srli_epi16( vPrev, 4 ), vNibble );
		const __m256i vPrevLo = _mm256_and_si256( vPrev, vNibble );
		const __m256i vCurrentHi = _mm256_and_si256( _mm256_srli_epi16( vCurrent, 4 ), vNibble );
		const __m256i vFlags = _mm256_and_si256(
			_mm256_and_si256(
				_mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_PREV_HIGH ) ) ), vPrevHi ),
				_mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_PREV_LOW ) ) ), vPrevLo ) ),
			_mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_CURRENT_HIGH ) ) ), vCurrentHi ) );
		const __m256i vMustContinue =
			_mm256_or_si256( _mm256_subs_epu8( load( pCurrent - 2 ), broadcast( 0xdf ) ), _mm256_subs_epu8( load( pCurrent - 3 ), broadcast( 0xef ) ) );
		const __m256i vExpected = _mm256_andnot_si256( _mm256_cmpeq_epi8( vMustContinue, _mm256_setzero_si256() ), broadcast( 128 ) );
		const __m256i vError = _mm256_or_si256( _mm256_xor_si256( vFlags, vExpected ), _mm256_subs_epu8( vCurrent, broadcast( 0xf4 ) ) );
		return candidateMask( _mm256_cmpeq_epi8( vError, _mm256_setzero_si256() ) ) == sirTextLowMask( WIDTH );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		const uint32_t iClass = static_cast<uint32_t>( eClass );
		if ( iClass >= sizeof( SIR_SIMD_CLASS_TABLES ) / sizeof( SIR_SIMD_CLASS_TABLES[0] ) ) {
			return 0;
		}
		const SIRSIMDClassTable& rTable = SIR_SIMD_CLASS_TABLES[iClass];
		alignas( 16 ) static constexpr uint8_t SZ_BITS[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
		const __m256i v = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) );
		const __m256i vLo = _mm256_and_si256( v, _mm256_set1_epi8( 15 ) );
		const __m256i vHi = _mm256_and_si256( _mm256_srli_epi16( v, 4 ), _mm256_set1_epi8( 15 ) );
		const __m256i vBit = _mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_BITS ) ) ), vHi );
		const __m256i vLowTable =
			_mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.szLow ) ) ), vLo );
		const __m256i vHighTable =
			_mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.szHigh ) ) ), vLo );
		const uint64_t nLow = ( sirTextLowMask( WIDTH ) ^ static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8(
															  _mm256_cmpeq_epi8( _mm256_and_si256( vLowTable, vBit ), _mm256_setzero_si256() ) ) ) ) );
		const uint64_t nHigh = ( sirTextLowMask( WIDTH ) ^ static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8(
															   _mm256_cmpeq_epi8( _mm256_and_si256( vHighTable, vBit ), _mm256_setzero_si256() ) ) ) ) );
		const uint64_t nSign = static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( v ) ) );
		return ( nLow & ~nSign ) | ( nHigh & nSign );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_TYPE[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 4 };
		const __m256i v = _mm256_loadu_si256( reinterpret_cast<const __m256i *>( pData ) );
		const __m256i vHi = _mm256_and_si256( _mm256_srli_epi16( v, 4 ), _mm256_set1_epi8( 15 ) );
		const __m256i vType = _mm256_shuffle_epi8( _mm256_broadcastsi128_si256( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_TYPE ) ) ), vHi );
		rCont = static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vType, _mm256_set1_epi8( 1 ) ) ) ) );
		rTwo = static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vType, _mm256_set1_epi8( 2 ) ) ) ) ) &
			   ~rangeMask( pData, 0xc0, 0xc1 );
		rThree = static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vType, _mm256_set1_epi8( 3 ) ) ) ) );
		rFour = static_cast<uint64_t>( static_cast<uint32_t>( _mm256_movemask_epi8( _mm256_cmpeq_epi8( vType, _mm256_set1_epi8( 4 ) ) ) ) ) &
				~rangeMask( pData, 0xf5, 0xff );
	}

	static SIR_FORCEINLINE __m256i pack( __m256i v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_SHUFFLE[16] = { 0, 1, 2, 4, 5, 6, 128, 128, 8, 9, 10, 12, 13, 14, 128, 128 };
		const __m256i vPairs = _mm256_maddubs_epi16( _mm256_and_si256( v, _mm256_set1_epi8( 63 ) ), _mm256_set1_epi16( 0x4001 ) );
		const __m256i vQuads = _mm256_madd_epi16( vPairs, _mm256_set1_epi32( 0x10000001 ) );
		return _mm256_shuffle_epi8( vQuads, _mm256_broadcastsi128_si256( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_SHUFFLE ) ) ) );
	}

	static SIR_FORCEINLINE __m256i unpack( __m256i v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_SHUFFLE[16] = { 0, 1, 2, 128, 3, 4, 5, 128, 8, 9, 10, 128, 11, 12, 13, 128 };
		v = _mm256_shuffle_epi8( v, _mm256_broadcastsi128_si256( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_SHUFFLE ) ) ) );
		const __m256i vA = _mm256_and_si256( v, _mm256_set1_epi32( 0x00000fff ) );
		const __m256i vB = _mm256_slli_epi32( _mm256_and_si256( v, _mm256_set1_epi32( 0x00fff000 ) ), 4 );
		v = _mm256_or_si256( vA, vB );
		return _mm256_or_si256(
			_mm256_and_si256( v, _mm256_set1_epi32( 0x003f003f ) ), _mm256_slli_epi32( _mm256_and_si256( v, _mm256_set1_epi32( 0x0fc00fc0 ) ), 2 ) );
	}
};
#endif
#if defined( SIR_SIMD_TEXT_COMPILE_512 )
struct SIRSIMDTextShuffle512 : public SIRSIMDText512
{
	static SIR_FORCEINLINE bool anyHigh4( const uint8_t *pData ) noexcept
	{
		const __m512i v =
			_mm512_or_si512( _mm512_or_si512( load( pData ), load( pData + WIDTH ) ), _mm512_or_si512( load( pData + WIDTH * 2 ), load( pData + WIDTH * 3 ) ) );
		return _mm512_movepi8_mask( v ) != 0;
	}

	static SIR_FORCEINLINE bool validUtf8Block( const uint8_t *pCurrent ) noexcept
	{
		const __m512i vCurrent = load( pCurrent );
		const __m512i vPrev = load( pCurrent - 1 );
		const __m512i vNibble = broadcast( 15 );
		const __m512i vPrevHi = _mm512_and_si512( _mm512_srli_epi16( vPrev, 4 ), vNibble );
		const __m512i vPrevLo = _mm512_and_si512( vPrev, vNibble );
		const __m512i vCurrentHi = _mm512_and_si512( _mm512_srli_epi16( vCurrent, 4 ), vNibble );
		const __m512i vFlags = _mm512_and_si512(
			_mm512_and_si512(
				_mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_PREV_HIGH ) ) ), vPrevHi ),
				_mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_PREV_LOW ) ) ), vPrevLo ) ),
			_mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_load_si128( reinterpret_cast<const __m128i *>( SIR_UTF8_CURRENT_HIGH ) ) ), vCurrentHi ) );
		const __m512i vMustContinue =
			_mm512_or_si512( _mm512_subs_epu8( load( pCurrent - 2 ), broadcast( 0xdf ) ), _mm512_subs_epu8( load( pCurrent - 3 ), broadcast( 0xef ) ) );
		const __m512i vExpected = _mm512_maskz_set1_epi8( _mm512_cmpneq_epi8_mask( vMustContinue, _mm512_setzero_si512() ), static_cast<char>( 128 ) );
		const __m512i vError = _mm512_or_si512( _mm512_xor_si512( vFlags, vExpected ), _mm512_subs_epu8( vCurrent, broadcast( 0xf4 ) ) );
		return _mm512_test_epi64_mask( vError, vError ) == 0;
	}

	static SIR_FORCEINLINE uint64_t classMaskRegister( __m512i v, SIRSIMDByteClass eClass ) noexcept
	{
		const uint32_t iClass = static_cast<uint32_t>( eClass );
		if ( iClass >= sizeof( SIR_SIMD_CLASS_TABLES ) / sizeof( SIR_SIMD_CLASS_TABLES[0] ) ) {
			return 0;
		}
		const SIRSIMDClassTable& rTable = SIR_SIMD_CLASS_TABLES[iClass];
		alignas( 16 ) static constexpr uint8_t SZ_BITS[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
		const __m512i vLo = _mm512_and_si512( v, _mm512_set1_epi8( 15 ) );
		const __m512i vHi = _mm512_and_si512( _mm512_srli_epi16( v, 4 ), _mm512_set1_epi8( 15 ) );
		const __m512i vBit = _mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_BITS ) ) ), vHi );
		const __m512i vLowTable = _mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.szLow ) ) ), vLo );
		const __m512i vHighTable = _mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_loadu_si128( reinterpret_cast<const __m128i *>( rTable.szHigh ) ) ), vLo );
		const uint64_t nLow =
			( sirTextLowMask( WIDTH ) ^ static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( _mm512_and_si512( vLowTable, vBit ), _mm512_setzero_si512() ) ) );
		const uint64_t nHigh =
			( sirTextLowMask( WIDTH ) ^ static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( _mm512_and_si512( vHighTable, vBit ), _mm512_setzero_si512() ) ) );
		const uint64_t nSign = static_cast<uint64_t>( _mm512_movepi8_mask( v ) );
		return ( nLow & ~nSign ) | ( nHigh & nSign );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		return classMaskRegister( _mm512_loadu_si512( pData ), eClass );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_TYPE[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 4 };
		const __m512i v = _mm512_loadu_si512( pData );
		const __m512i vHi = _mm512_and_si512( _mm512_srli_epi16( v, 4 ), _mm512_set1_epi8( 15 ) );
		const __m512i vType = _mm512_shuffle_epi8( _mm512_broadcast_i32x4( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_TYPE ) ) ), vHi );
		rCont = static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( vType, _mm512_set1_epi8( 1 ) ) );
		rTwo = static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( vType, _mm512_set1_epi8( 2 ) ) ) & ~rangeMask( pData, 0xc0, 0xc1 );
		rThree = static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( vType, _mm512_set1_epi8( 3 ) ) );
		rFour = static_cast<uint64_t>( _mm512_cmpeq_epi8_mask( vType, _mm512_set1_epi8( 4 ) ) ) & ~rangeMask( pData, 0xf5, 0xff );
	}

	static SIR_FORCEINLINE __m512i pack( __m512i v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_SHUFFLE[16] = { 0, 1, 2, 4, 5, 6, 128, 128, 8, 9, 10, 12, 13, 14, 128, 128 };
		const __m512i vPairs = _mm512_maddubs_epi16( _mm512_and_si512( v, _mm512_set1_epi8( 63 ) ), _mm512_set1_epi16( 0x4001 ) );
		const __m512i vQuads = _mm512_madd_epi16( vPairs, _mm512_set1_epi32( 0x10000001 ) );
		return _mm512_shuffle_epi8( vQuads, _mm512_broadcast_i32x4( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_SHUFFLE ) ) ) );
	}

	static SIR_FORCEINLINE __m512i unpack( __m512i v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_SHUFFLE[16] = { 0, 1, 2, 128, 3, 4, 5, 128, 8, 9, 10, 128, 11, 12, 13, 128 };
		v = _mm512_shuffle_epi8( v, _mm512_broadcast_i32x4( _mm_loadu_si128( reinterpret_cast<const __m128i *>( SZ_SHUFFLE ) ) ) );
		const __m512i vA = _mm512_and_si512( v, _mm512_set1_epi32( 0x00000fff ) );
		const __m512i vB = _mm512_slli_epi32( _mm512_and_si512( v, _mm512_set1_epi32( 0x00fff000 ) ), 4 );
		v = _mm512_or_si512( vA, vB );
		return _mm512_or_si512(
			_mm512_and_si512( v, _mm512_set1_epi32( 0x003f003f ) ), _mm512_slli_epi32( _mm512_and_si512( v, _mm512_set1_epi32( 0x0fc00fc0 ) ), 2 ) );
	}
};
#endif
}
#endif // __SIR_SIMDX86TEXTOPS_H__
