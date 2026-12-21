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

#include <Core/SIMD/Backends/X86/SIRSIMDAVX512VBMI2.h>
#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_TEXT ) && SIR_ENABLE_AVX512_TEXT && defined( SIR_ENABLE_AVX512_VBMI2_TEXT ) && SIR_ENABLE_AVX512_VBMI2_TEXT
#include <Core/SIMD/Backends/SIRSIMDTextOps.h>
#include <immintrin.h>

uint32_t SIRSIMDAVX512VBMI2::compactBytes( const uint8_t *pInput, uint8_t *pOutput, uint32_t nValid, uint64_t nMask ) noexcept
{
	nMask &= sirTextLowMask( nValid );
	if ( nMask == 0 ) {
		return 0;
	}
	const __m512i v = _mm512_maskz_loadu_epi8( sirTextLowMask( nValid ), pInput );
	_mm512_mask_compressstoreu_epi8( pOutput, nMask, v );
	return SIRBitOps::nativeCount( nMask );
}

void SIRSIMDAVX512VBMI2::expandBytes( const uint8_t *pInput, uint8_t *pOutput, uint32_t nValid, uint64_t nMask ) noexcept
{
	if ( nValid == 0 ) {
		return;
	}
	const uint64_t nValidMask = sirTextLowMask( nValid );
	nMask &= nValidMask;
	const __m512i v = nMask != 0 ? _mm512_maskz_expandloadu_epi8( nMask, pInput ) : _mm512_setzero_si512();
	_mm512_mask_storeu_epi8( pOutput, nValidMask, v );
}
#endif
