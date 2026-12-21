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

#ifndef __SIR_SIMDX86INLINE_H__
#define __SIR_SIMDX86INLINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/SIRCompiler.h>
#include <emmintrin.h>

class SIRSIMDX86Inline final
{
public:
	static SIR_FORCEINLINE void writeDecimal8( uint32_t nValue, char *pOutput ) noexcept
	{
		const uint32_t nUpper = nValue / 10000;
		const uint32_t nLower = nValue - nUpper * 10000;
		const __m128i vGroups = _mm_setr_epi16( static_cast<short>( nUpper ), static_cast<short>( nLower ), 0, 0, 0, 0, 0, 0 );
		const __m128i vHundreds = _mm_srli_epi16( _mm_mulhi_epu16( vGroups, _mm_set1_epi16( 5243 ) ), 3 );
		const __m128i vRest = _mm_sub_epi16( vGroups, _mm_mullo_epi16( vHundreds, _mm_set1_epi16( 100 ) ) );
		const __m128i vPairs = _mm_unpacklo_epi16( vHundreds, vRest );
		const __m128i vTens = _mm_srli_epi16( _mm_mulhi_epu16( vPairs, _mm_set1_epi16( static_cast<short>( 52429 ) ) ), 3 );
		const __m128i vOnes = _mm_sub_epi16( vPairs, _mm_mullo_epi16( vTens, _mm_set1_epi16( 10 ) ) );
		const __m128i vDigits = _mm_add_epi16( _mm_unpacklo_epi16( vTens, vOnes ), _mm_set1_epi16( '0' ) );
		_mm_storel_epi64( reinterpret_cast<__m128i *>( pOutput ), _mm_packus_epi16( vDigits, vDigits ) );
	}
};
#endif // __SIR_SIMDX86INLINE_H__
