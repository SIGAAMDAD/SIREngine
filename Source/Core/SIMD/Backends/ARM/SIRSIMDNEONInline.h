// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_SIMD_NEON_INLINE_H__
#define __SIR_SIMD_NEON_INLINE_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
#include <Core/Platform/SIRCompiler.h>
#if defined( _MSC_VER ) && !defined( __clang__ )
#include <arm64_neon.h>
#else
#include <arm_neon.h>
#endif
class SIRSIMDNEONInline final
{
public:
	static SIR_FORCEINLINE uint8x16_t writeDecimalPair( uint32_t nFirst, uint32_t nSecond ) noexcept
	{
		const uint32_t nUpperA = nFirst / 10000;
		const uint32_t nUpperB = nSecond / 10000;
		const uint16_t szGroups[4] = { static_cast<uint16_t>( nUpperA ), static_cast<uint16_t>( nFirst - nUpperA * 10000 ),
			static_cast<uint16_t>( nUpperB ), static_cast<uint16_t>( nSecond - nUpperB * 10000 ) };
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
#endif
