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

#include <Core/SIMD/Backends/X86/SIRSIMDAVX.h>
#if SIR_SIMD_X86
#include <immintrin.h>

float SIRSIMDAVX::sumFloat( const float *pData, uint32_t nCount ) noexcept
{
	__m256 szSum0 = _mm256_setzero_ps();
	__m256 szSum1 = _mm256_setzero_ps();
	__m256 szSum2 = _mm256_setzero_ps();
	__m256 szSum3 = _mm256_setzero_ps();
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 32; iValue += 32 ) {
		szSum0 = _mm256_add_ps( szSum0, _mm256_loadu_ps( pData + iValue ) );
		szSum1 = _mm256_add_ps( szSum1, _mm256_loadu_ps( pData + iValue + 8 ) );
		szSum2 = _mm256_add_ps( szSum2, _mm256_loadu_ps( pData + iValue + 16 ) );
		szSum3 = _mm256_add_ps( szSum3, _mm256_loadu_ps( pData + iValue + 24 ) );
	}
	__m256 szSum = _mm256_add_ps( _mm256_add_ps( szSum0, szSum1 ), _mm256_add_ps( szSum2, szSum3 ) );
	for ( ; nCount - iValue >= 8; iValue += 8 ) {
		szSum = _mm256_add_ps( szSum, _mm256_loadu_ps( pData + iValue ) );
	}
	const __m128 szLo = _mm256_castps256_ps128( szSum );
	const __m128 szHi = _mm256_extractf128_ps( szSum, 1 );
	__m128 szResult = _mm_add_ps( szLo, szHi );
	float szLanes[4];
	_mm_storeu_ps( szLanes, szResult );
	float fResult = szLanes[0] + szLanes[1] + szLanes[2] + szLanes[3];
	for ( ; iValue < nCount; ++iValue ) {
		fResult += pData[iValue];
	}
	return fResult;
}
#endif
