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

#include <Core/SIMD/Backends/X86/SIRSIMDAVX512Count.h>
#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_BITCOUNT ) && SIR_ENABLE_AVX512_BITCOUNT
#include <immintrin.h>
#include <Core/Base/SIRBitOps.h>

template <bool bIntersection>
static uint64_t countAVX512( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	__m512i vTotal0 = _mm512_setzero_si512();
	__m512i vTotal1 = _mm512_setzero_si512();
	uint32_t iWord = 0;
	for ( ; nWords - iWord >= 16; iWord += 16 ) {
		__m512i vFirst = _mm512_loadu_si512( pLeft + iWord );
		__m512i vSecond = _mm512_loadu_si512( pLeft + iWord + 8 );
		if constexpr ( bIntersection ) {
			vFirst = _mm512_and_si512( vFirst, _mm512_loadu_si512( pRight + iWord ) );
			vSecond = _mm512_and_si512( vSecond, _mm512_loadu_si512( pRight + iWord + 8 ) );
		}
		vTotal0 = _mm512_add_epi64( vTotal0, _mm512_popcnt_epi64( vFirst ) );
		vTotal1 = _mm512_add_epi64( vTotal1, _mm512_popcnt_epi64( vSecond ) );
	}
	if ( nWords - iWord >= 8 ) {
		__m512i vData = _mm512_loadu_si512( pLeft + iWord );
		if constexpr ( bIntersection ) {
			vData = _mm512_and_si512( vData, _mm512_loadu_si512( pRight + iWord ) );
		}
		vTotal0 = _mm512_add_epi64( vTotal0, _mm512_popcnt_epi64( vData ) );
		iWord += 8;
	}
	if ( iWord != nWords ) {
		const __mmask8 nMask = static_cast<__mmask8>( ( 1u << ( nWords - iWord ) ) - 1u );
		__m512i vData = _mm512_maskz_loadu_epi64( nMask, pLeft + iWord );
		if constexpr ( bIntersection ) {
			vData = _mm512_and_si512( vData, _mm512_maskz_loadu_epi64( nMask, pRight + iWord ) );
		}
		vTotal1 = _mm512_add_epi64( vTotal1, _mm512_popcnt_epi64( vData ) );
	}
	return static_cast<uint64_t>( _mm512_reduce_add_epi64( _mm512_add_epi64( vTotal0, vTotal1 ) ) );
}

uint64_t SIRSIMDAVX512Count::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return countAVX512<false>( pData, nullptr, nWords );
}

uint64_t SIRSIMDAVX512Count::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	return countAVX512<true>( pLeft, pRight, nWords );
}

uint64_t SIRSIMDAVX512Count::countIntersectionAndNot( const uint64_t *pWords, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	__m512i vTotal = _mm512_setzero_si512();
	uint32_t i = 0;
	for ( ; nWords - i >= 8; i += 8 ) {
		const __m512i vIntersection = _mm512_and_si512( _mm512_loadu_si512( pWords + i ), _mm512_loadu_si512( pOther + i ) );
		const __m512i vEligible = _mm512_andnot_si512( _mm512_loadu_si512( pExcluded + i ), vIntersection );
		vTotal = _mm512_add_epi64( vTotal, _mm512_popcnt_epi64( vEligible ) );
	}
	uint64_t nTotal = static_cast<uint64_t>( _mm512_reduce_add_epi64( vTotal ) );
	for ( ; i < nWords; ++i ) {
		nTotal += SIRBitOps::nativeCount( pWords[i] & pOther[i] & ~pExcluded[i] );
	}
	return nTotal;
}

#endif
