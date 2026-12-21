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

#include <Core/SIMD/Backends/X86/SIRSIMDAVX512BW.h>
#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_TEXT ) && SIR_ENABLE_AVX512_TEXT
#define SIR_SIMD_TEXT_COMPILE_512 1
#include <Core/SIMD/Backends/X86/SIRSIMDX86TextOps.h>

static SIR_FORCEINLINE uint64_t sirAVX512Match( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept
{
	const uint64_t nMask = sirTextLowMask( nValid );
	const __m512i v = _mm512_maskz_loadu_epi8( nMask, pData );
	return _mm512_mask_cmpeq_epi8_mask( nMask, v, _mm512_set1_epi8( static_cast<char>( nNeedle ) ) );
}

uint32_t SIRSIMDAVX512BW::matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept
{
	return nValid == 0 ? 0 : static_cast<uint32_t>( sirAVX512Match( pData, nValid, nNeedle ) );
}

uint32_t SIRSIMDAVX512BW::eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	if ( nValid == 0 ) {
		return 0;
	}
	const uint64_t nMask = sirTextLowMask( nValid );
	const __m512i v = _mm512_maskz_loadu_epi8( nMask, pData );
	return static_cast<uint32_t>( _mm512_mask_cmpeq_epi8_mask( nMask, v, _mm512_set1_epi8( static_cast<char>( nFirst ) ) ) |
								  _mm512_mask_cmpeq_epi8_mask( nMask, v, _mm512_set1_epi8( static_cast<char>( nSecond ) ) ) );
}

uint32_t SIRSIMDAVX512BW::highMask( const uint8_t *pData, uint32_t nValid ) noexcept
{
	if ( nValid == 0 ) {
		return 0;
	}
	return static_cast<uint32_t>( _mm512_movepi8_mask( _mm512_maskz_loadu_epi8( sirTextLowMask( nValid ), pData ) ) );
}

uint32_t SIRSIMDAVX512BW::findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m512i vNeedle = _mm512_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t i = 0;
	for ( ; nBytes - i >= 64; i += 64 ) {
		const uint64_t nMask = _mm512_cmpeq_epi8_mask( _mm512_loadu_si512( pData + i ), vNeedle );
		if ( nMask != 0 ) {
			return i + SIRBitOps::firstBit( nMask );
		}
	}
	if ( i == nBytes ) {
		return UINT32_MAX;
	}
	const uint64_t nMask = sirAVX512Match( pData + i, nBytes - i, nNeedle );
	return nMask == 0 ? UINT32_MAX : i + SIRBitOps::firstBit( nMask );
}

uint32_t SIRSIMDAVX512BW::findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m512i vNeedle = _mm512_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t i = nBytes;
	while ( i >= 64 ) {
		i -= 64;
		const uint64_t nMask = _mm512_cmpeq_epi8_mask( _mm512_loadu_si512( pData + i ), vNeedle );
		if ( nMask != 0 ) {
			return i + SIRBitOps::lastBit( nMask );
		}
	}
	if ( i == 0 ) {
		return UINT32_MAX;
	}
	const uint64_t nMask = sirAVX512Match( pData, i, nNeedle );
	return nMask == 0 ? UINT32_MAX : SIRBitOps::lastBit( nMask );
}

uint32_t SIRSIMDAVX512BW::findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept
{
	const __m512i vNeedle = _mm512_set1_epi8( static_cast<char>( nNeedle ) );
	uint32_t i = 0;
	for ( ; nBytes - i >= 64; i += 64 ) {
		const uint64_t nMask = _mm512_cmpneq_epi8_mask( _mm512_loadu_si512( pData + i ), vNeedle );
		if ( nMask != 0 ) {
			return i + SIRBitOps::firstBit( nMask );
		}
	}
	if ( i == nBytes ) {
		return UINT32_MAX;
	}
	const uint64_t nMask = sirTextLowMask( nBytes - i ) ^ sirAVX512Match( pData + i, nBytes - i, nNeedle );
	return nMask == 0 ? UINT32_MAX : i + SIRBitOps::firstBit( nMask );
}

uint32_t SIRSIMDAVX512BW::findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept
{
	return sirTextFindEitherVector<SIRSIMDText512>( pData, nBytes, nFirst, nSecond );
}

uint32_t SIRSIMDAVX512BW::asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= 64; i += 64 ) {
		const uint64_t nMask = _mm512_movepi8_mask( _mm512_loadu_si512( pData + i ) );
		if ( nMask != 0 ) {
			return i + SIRBitOps::firstBit( nMask );
		}
	}
	if ( i == nBytes ) {
		return nBytes;
	}
	const uint64_t nMask = _mm512_movepi8_mask( _mm512_maskz_loadu_epi8( sirTextLowMask( nBytes - i ), pData + i ) );
	return nMask == 0 ? nBytes : i + SIRBitOps::firstBit( nMask );
}

bool SIRSIMDAVX512BW::equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept
{
	const uint8_t *pA = static_cast<const uint8_t *>( pLeft );
	const uint8_t *pB = static_cast<const uint8_t *>( pRight );
	uint32_t i = 0;
	for ( ; nBytes - i >= 128; i += 128 ) {
		const __m512i vA = _mm512_xor_si512( _mm512_loadu_si512( pA + i ), _mm512_loadu_si512( pB + i ) );
		const __m512i vB = _mm512_xor_si512( _mm512_loadu_si512( pA + i + 64 ), _mm512_loadu_si512( pB + i + 64 ) );
		if ( _mm512_test_epi64_mask( _mm512_or_si512( vA, vB ), _mm512_or_si512( vA, vB ) ) != 0 ) {
			return false;
		}
	}
	if ( nBytes - i >= 64 ) {
		if ( _mm512_cmpneq_epi8_mask( _mm512_loadu_si512( pA + i ), _mm512_loadu_si512( pB + i ) ) != 0 ) {
			return false;
		}
		i += 64;
	}
	if ( i == nBytes ) {
		return true;
	}
	const uint64_t nMask = sirTextLowMask( nBytes - i );
	return _mm512_mask_cmpneq_epi8_mask( nMask, _mm512_maskz_loadu_epi8( nMask, pA + i ), _mm512_maskz_loadu_epi8( nMask, pB + i ) ) == 0;
}

bool SIRSIMDAVX512BW::equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= 64; i += 64 ) {
		const __m512i vLeft = _mm512_loadu_si512( pLeft + i );
		const __m512i vRight = _mm512_loadu_si512( pRight + i );
		const __m512i vDiff = _mm512_xor_si512( vLeft, vRight );
		const uint64_t nDiff = _mm512_cmpneq_epi8_mask( vDiff, _mm512_setzero_si512() );
		if ( nDiff == 0 ) {
			continue;
		}
		const uint64_t nCase = _mm512_cmpeq_epi8_mask( vDiff, _mm512_set1_epi8( 32 ) );
		const __m512i vLower = _mm512_or_si512( vLeft, _mm512_set1_epi8( 32 ) );
		const uint64_t nLetters = _mm512_cmple_epu8_mask( _mm512_sub_epi8( vLower, _mm512_set1_epi8( 'a' ) ), _mm512_set1_epi8( 25 ) );
		if ( ( nDiff & ~( nCase & nLetters ) ) != 0 ) {
			return false;
		}
	}
	return i == nBytes || sirTextMatchingVector<SIRSIMDText512, true>( pLeft + i, pRight + i, nBytes - i ) == nBytes - i;
}

size_t SIRSIMDAVX512BW::matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept
{
	return sirTextMatchingVector<SIRSIMDText512, false>( pLeft, pRight, nCount );
}

void SIRSIMDAVX512BW::lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= 64; i += 64 ) {
		SIRSIMDText512::changeCase<false>( pOutput + i, pInput + i );
	}
	if ( i != nBytes ) {
		const uint64_t nMask = sirTextLowMask( nBytes - i );
		_mm512_mask_storeu_epi8( pOutput + i, nMask, SIRSIMDText512::fold<false>( _mm512_maskz_loadu_epi8( nMask, pInput + i ) ) );
	}
}

void SIRSIMDAVX512BW::upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept
{
	uint32_t i = 0;
	for ( ; nBytes - i >= 64; i += 64 ) {
		SIRSIMDText512::changeCase<true>( pOutput + i, pInput + i );
	}
	if ( i != nBytes ) {
		const uint64_t nMask = sirTextLowMask( nBytes - i );
		_mm512_mask_storeu_epi8( pOutput + i, nMask, SIRSIMDText512::fold<true>( _mm512_maskz_loadu_epi8( nMask, pInput + i ) ) );
	}
}

uint32_t SIRSIMDAVX512BW::findFilteredNeedle( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept
{
	return sirTextFindVector<SIRSIMDTextShuffle512, false>( pText, pNeedle, nNeedle, nCandidates );
}

uint32_t SIRSIMDAVX512BW::findLastFilteredNeedle( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept
{
	return sirTextFindVector<SIRSIMDTextShuffle512, true>( pText, pNeedle, nNeedle, nCandidates );
}

bool SIRSIMDAVX512BW::isValidUtf8( const char *pText, size_t nBytes ) noexcept
{
	return sirTextUtf8Lookup<SIRSIMDTextShuffle512>( pText, nBytes );
}

uint64_t SIRSIMDAVX512BW::classifyBytes( const uint8_t *pData, uint32_t nValid, SIRSIMDByteClass eClass ) noexcept
{
	if ( nValid == 0 ) {
		return 0;
	}
	if ( nValid == 64 ) {
		return SIRSIMDTextShuffle512::classMask( pData, eClass );
	}
	const uint64_t nMask = sirTextLowMask( nValid );
	return SIRSIMDTextShuffle512::classMaskRegister( _mm512_maskz_loadu_epi8( nMask, pData ), eClass ) & nMask;
}

SIRSIMDTextCounts SIRSIMDAVX512BW::countTextBytes( const uint8_t *pData, uint32_t nBytes ) noexcept
{
	return sirTextCountVector<SIRSIMDTextShuffle512>( pData, nBytes );
}

SIRSIMDByteSelection SIRSIMDAVX512BW::selectByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle, uint32_t iOrdinal ) noexcept
{
	return sirTextSelectVector<SIRSIMDTextShuffle512>( pData, nBytes, nNeedle, iOrdinal );
}

void SIRSIMDAVX512BW::writeDecimal8( uint32_t nValue, char *pOutput ) noexcept
{
	SIRSIMDX86Inline::writeDecimal8( nValue, pOutput );
}

void SIRSIMDAVX512BW::writeDecimal8Batch( const uint32_t *pValues, char *pOutput, uint32_t nValues ) noexcept
{
	sirTextDecimalBatch64( pValues, pOutput, nValues );
}

void SIRSIMDAVX512BW::packCodes8( const uint64_t *pCodes, uint64_t *pPacked, uint32_t nGroups ) noexcept
{
	sirTextPackBatch64<SIRSIMDTextShuffle512, false>( pCodes, pPacked, nGroups );
}

void SIRSIMDAVX512BW::unpackCodes8( const uint64_t *pPacked, uint64_t *pCodes, uint32_t nGroups ) noexcept
{
	sirTextPackBatch64<SIRSIMDTextShuffle512, true>( pPacked, pCodes, nGroups );
}
#endif
