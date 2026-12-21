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

#ifndef __SIR_SIMDNEONINLINE_H__
#define __SIR_SIMDNEONINLINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Platform/SIRCompiler.h>
#if defined( _MSC_VER ) && !defined( __clang__ )
#include <arm64_neon.h>
#else
#include <arm_neon.h>
#endif
class SIRSIMDNEONInline final
{
public:
	static SIR_FORCEINLINE uint32_t byteMask( uint8x16_t vBytes ) noexcept
	{
		const uint8_t szWeights[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };
		const uint8x8_t vWeights = vld1_u8( szWeights );
		const uint8x16_t vBits = vreinterpretq_u8_s8( vshrq_n_s8( vreinterpretq_s8_u8( vBytes ), 7 ) );
		const uint32_t nLow = vaddv_u8( vand_u8( vget_low_u8( vBits ), vWeights ) );
		const uint32_t nHigh = vaddv_u8( vand_u8( vget_high_u8( vBits ), vWeights ) );
		return nLow | ( nHigh << 8 );
	}

	static SIR_FORCEINLINE uint8x16_t writeDecimalPair( uint32_t nFirst, uint32_t nSecond ) noexcept
	{
		const uint32_t nUpperA = nFirst / 10000;
		const uint32_t nUpperB = nSecond / 10000;
		const uint16_t szGroups[4] = { static_cast<uint16_t>( nUpperA ),
			static_cast<uint16_t>( nFirst - nUpperA * 10000 ),
			static_cast<uint16_t>( nUpperB ),
			static_cast<uint16_t>( nSecond - nUpperB * 10000 ) };
		const uint16x4_t vGroups = vld1_u16( szGroups );
		const uint16x4_t vHundreds = vshr_n_u16( vshrn_n_u32( vmull_n_u16( vGroups, 5243 ), 16 ), 3 );
		const uint16x4_t vRest = vsub_u16( vGroups, vmul_n_u16( vHundreds, 100 ) );
		const uint16x4x2_t vZip = vzip_u16( vHundreds, vRest );
		const uint16x8_t vPairs = vcombine_u16( vZip.val[0], vZip.val[1] );
		const uint16x4_t vTensLo = vshr_n_u16( vshrn_n_u32( vmull_n_u16( vget_low_u16( vPairs ), 52429 ), 16 ), 3 );
		const uint16x4_t vTensHi = vshr_n_u16( vshrn_n_u32( vmull_n_u16( vget_high_u16( vPairs ), 52429 ), 16 ), 3 );
		const uint16x8_t vTens = vcombine_u16( vTensLo, vTensHi );
		const uint16x8_t vOnes = vsubq_u16( vPairs, vmulq_n_u16( vTens, 10 ) );
		const uint16x8x2_t vDigits = vzipq_u16( vTens, vOnes );
		return vaddq_u8( vcombine_u8( vmovn_u16( vDigits.val[0] ), vmovn_u16( vDigits.val[1] ) ), vdupq_n_u8( '0' ) );
	}

	static SIR_FORCEINLINE void writeDecimal8( uint32_t nValue, char *pOutput ) noexcept
	{
		vst1_u8( reinterpret_cast<uint8_t *>( pOutput ), vget_low_u8( writeDecimalPair( nValue, 0 ) ) );
	}
};
#endif // __SIR_SIMDNEONINLINE_H__
