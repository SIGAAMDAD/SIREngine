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

#include <Core/SIMD/Backends/X86/SIRSIMDAVX512VBMI.h>
#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_TEXT ) && SIR_ENABLE_AVX512_TEXT && defined( SIR_ENABLE_AVX512_VBMI_TEXT ) && SIR_ENABLE_AVX512_VBMI_TEXT
#include <immintrin.h>

void SIRSIMDAVX512VBMI::packCodes8( const uint64_t *pCodes, uint64_t *pPacked, uint32_t nGroups ) noexcept
{
	alignas( 64 ) static constexpr uint8_t SZ_PERMUTE[64] = { 0,
		1,
		2,
		4,
		5,
		6,
		0,
		0,
		8,
		9,
		10,
		12,
		13,
		14,
		0,
		0,
		16,
		17,
		18,
		20,
		21,
		22,
		0,
		0,
		24,
		25,
		26,
		28,
		29,
		30,
		0,
		0,
		32,
		33,
		34,
		36,
		37,
		38,
		0,
		0,
		40,
		41,
		42,
		44,
		45,
		46,
		0,
		0,
		48,
		49,
		50,
		52,
		53,
		54,
		0,
		0,
		56,
		57,
		58,
		60,
		61,
		62,
		0,
		0 };
	const __m512i vIndices = _mm512_load_si512( SZ_PERMUTE );
	uint32_t i = 0;
	for ( ; nGroups - i >= 8; i += 8 ) {
		const __m512i vCodes = _mm512_and_si512( _mm512_loadu_si512( pCodes + i ), _mm512_set1_epi8( 63 ) );
		const __m512i vPairs = _mm512_maddubs_epi16( vCodes, _mm512_set1_epi16( 0x4001 ) );
		const __m512i vQuads = _mm512_madd_epi16( vPairs, _mm512_set1_epi32( 0x10000001 ) );
		_mm512_storeu_si512( pPacked + i, _mm512_maskz_permutexvar_epi8( UINT64_C( 0x3f3f3f3f3f3f3f3f ), vIndices, vQuads ) );
	}
	if ( i != nGroups ) {
		SIRSIMDAVX512BW::packCodes8( pCodes + i, pPacked + i, nGroups - i );
	}
}

void SIRSIMDAVX512VBMI::unpackCodes8( const uint64_t *pPacked, uint64_t *pCodes, uint32_t nGroups ) noexcept
{
	const __m512i vShifts = _mm512_set1_epi64( UINT64_C( 0x2a241e18120c0600 ) );
	const __m512i vMask = _mm512_set1_epi8( 63 );
	uint32_t i = 0;
	for ( ; nGroups - i >= 8; i += 8 ) {
		const __m512i v = _mm512_multishift_epi64_epi8( vShifts, _mm512_loadu_si512( pPacked + i ) );
		_mm512_storeu_si512( pCodes + i, _mm512_and_si512( v, vMask ) );
	}
	if ( i != nGroups ) {
		SIRSIMDAVX512BW::unpackCodes8( pPacked + i, pCodes + i, nGroups - i );
	}
}
#endif
