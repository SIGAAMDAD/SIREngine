// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#include <Core/SIMD/Backends/X86/SIRSIMDSSE41.h>
#include <Core/SIMD/Backends/Scalar/SIRSIMDScalarOps.h>
#if SIR_SIMD_X86
#include <smmintrin.h>
#if defined( _MSC_VER )
#include <intrin.h>
#endif
uint32_t SIRSIMDSSE41::findU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept
{
	const __m128i szTarget = _mm_set1_epi32( ( int )nNeedle );
	uint32_t iValue = 0;
	for ( ; nCount - iValue >= 4; iValue += 4 ) {
		const __m128i szValues = _mm_loadu_si128( ( const __m128i * )( pData + iValue ) );
		const __m128i szMatches = _mm_cmpeq_epi32( szValues, szTarget );
		const uint32_t nMask = uint32_t( _mm_movemask_ps( _mm_castsi128_ps( szMatches ) ) );
		if ( nMask != 0 ) {
#if defined( _MSC_VER )
			unsigned long iMatch = 0;
			_BitScanForward( &iMatch, nMask );
			return iValue + ( uint32_t )iMatch;
#else
			return iValue + uint32_t( __builtin_ctz( nMask ) );
#endif
		}
	}
	const uint32_t iTail = sirSIMDScalarOpsFindU32( pData + iValue, nCount - iValue, nNeedle );
	return iTail == UINT32_MAX ? UINT32_MAX : iValue + iTail;
}
#endif
