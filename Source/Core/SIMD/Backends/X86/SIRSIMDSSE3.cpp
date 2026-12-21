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

#include <Core/SIMD/Backends/X86/SIRSIMDSSE3.h>
#if SIR_SIMD_X86
#include <pmmintrin.h>

float SIRSIMDSSE3::sumFloat( const float *pData, uint32_t nCount ) noexcept
{
	__m128 szSum0 = _mm_setzero_ps();
	__m128 szSum1 = _mm_setzero_ps();
	__m128 szSum2 = _mm_setzero_ps();
	__m128 szSum3 = _mm_setzero_ps();
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 16; iValue += 16 ) {
		szSum0 = _mm_add_ps( szSum0, _mm_loadu_ps( pData + iValue ) );
		szSum1 = _mm_add_ps( szSum1, _mm_loadu_ps( pData + iValue + 4 ) );
		szSum2 = _mm_add_ps( szSum2, _mm_loadu_ps( pData + iValue + 8 ) );
		szSum3 = _mm_add_ps( szSum3, _mm_loadu_ps( pData + iValue + 12 ) );
	}
	__m128 szSum = _mm_add_ps( _mm_add_ps( szSum0, szSum1 ), _mm_add_ps( szSum2, szSum3 ) );
	for ( ; nCount - iValue >= 4; iValue += 4 ) {
		szSum = _mm_add_ps( szSum, _mm_loadu_ps( pData + iValue ) );
	}
	szSum = _mm_hadd_ps( szSum, szSum );
	szSum = _mm_hadd_ps( szSum, szSum );
	float fSum = _mm_cvtss_f32( szSum );
	for ( ; iValue < nCount; ++iValue ) {
		fSum += pData[iValue];
	}
	return fSum;
}
#endif
