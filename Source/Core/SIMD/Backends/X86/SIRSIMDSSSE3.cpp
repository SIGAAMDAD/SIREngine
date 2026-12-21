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

#include <Core/SIMD/Backends/X86/SIRSIMDSSSE3.h>
#define SIR_SIMD_SSSE3_KERNELS 1
#include <Core/SIMD/Backends/X86/SIRSIMDContainerOps.h>
#undef SIR_SIMD_SSSE3_KERNELS
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalarOps.h>
#if SIR_SIMD_X86
#include <tmmintrin.h>
#include <string.h>

template <bool bIntersection, bool bExclude = false>
static uint64_t countSSSE3( const uint64_t *pData, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	const __m128i szLookup = _mm_setr_epi8( 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 );
	const __m128i szNibble = _mm_set1_epi8( 0x0f );
	const __m128i szZero = _mm_setzero_si128();
	__m128i vTotal = _mm_setzero_si128();
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 2; iWord += 2 ) {
		__m128i szData = _mm_loadu_si128( ( const __m128i * )( pData + iWord ) );
		if constexpr ( bIntersection ) {
			szData = _mm_and_si128( szData, _mm_loadu_si128( reinterpret_cast<const __m128i *>( pOther + iWord ) ) );
		}
		if constexpr ( bExclude ) {
			szData = _mm_andnot_si128( _mm_loadu_si128( reinterpret_cast<const __m128i *>( pExcluded + iWord ) ), szData );
		}
		const __m128i szLo = _mm_and_si128( szData, szNibble );
		const __m128i szHi = _mm_and_si128( _mm_srli_epi16( szData, 4 ), szNibble );
		const __m128i szCounts = _mm_add_epi8( _mm_shuffle_epi8( szLookup, szLo ), _mm_shuffle_epi8( szLookup, szHi ) );
		const __m128i szSum = _mm_sad_epu8( szCounts, szZero );
		vTotal = _mm_add_epi64( vTotal, szSum );
	}
	uint64_t szTotals[2];
	_mm_storeu_si128( reinterpret_cast<__m128i *>( szTotals ), vTotal );
	if constexpr ( bExclude ) {
		uint64_t nTotal = szTotals[0] + szTotals[1];
		for ( ; iWord < nWords; ++iWord ) {
			nTotal += SIRBitOps::nativeCount( pData[iWord] & pOther[iWord] & ~pExcluded[iWord] );
		}
		return nTotal;
	}
	if constexpr ( bIntersection ) {
		return szTotals[0] + szTotals[1] + sirSIMDScalarOpsCountIntersection( pData + iWord, pOther + iWord, nWords - iWord );
	}
	return szTotals[0] + szTotals[1] + sirSIMDScalarOpsCountBits( pData + iWord, nWords - iWord );
}

uint64_t SIRSIMDSSSE3::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return countSSSE3<false>( pData, nullptr, nullptr, nWords );
}

uint64_t SIRSIMDSSSE3::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	return countSSSE3<true>( pLeft, pRight, nullptr, nWords );
}

uint64_t SIRSIMDSSSE3::countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	return countSSSE3<true, true>( pLeft, pRight, pExcluded, nWords );
}

void SIRSIMDSSSE3::compactEight( uint32_t *pOutput, const uint32_t *pInput, uint32_t nMask ) noexcept
{
	SIRSIMDContainerOps::compactEight( pOutput, pInput, nMask );
}

uint32_t SIRSIMDSSSE3::unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount, uint32_t nBits ) noexcept
{
	if ( nBits == 12 ) {
		return SIRSIMDContainerOps::unpack12( pBytes, pValues, nCount );
	}
	return SIRSIMDScalar::unpackAligned( pBytes, pValues, nCount, nBits );
}

#endif
