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

#ifndef __SIR_SIMDNEONTEXTOPS_H__
#define __SIR_SIMDNEONTEXTOPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/SIRSIMDTextOps.h>
#include <Core/SIMD/Backends/ARM/SIRSIMDNEONInline.h>

namespace
{
struct SIRSIMDTextNEON
{
	static constexpr uint32_t WIDTH = 16;
	using NeedleVector = uint8x16_t;
	using BroadcastVector = uint8x16_t;

	static SIR_FORCEINLINE NeedleVector broadcast( uint8_t nByte ) noexcept
	{
		return vdupq_n_u8( nByte );
	}

	static SIR_FORCEINLINE NeedleVector
	candidateVector( const uint8_t *pData, uint32_t iMiddle, uint32_t iTail, NeedleVector vFirst, NeedleVector vMiddle, NeedleVector vLast ) noexcept
	{
		return vandq_u8(
			vandq_u8( vceqq_u8( vld1q_u8( pData ), vFirst ), vceqq_u8( vld1q_u8( pData + iMiddle ), vMiddle ) ), vceqq_u8( vld1q_u8( pData + iTail ), vLast ) );
	}

	static SIR_FORCEINLINE NeedleVector combineCandidates( NeedleVector vA, NeedleVector vB ) noexcept
	{
		return vorrq_u8( vA, vB );
	}

	static SIR_FORCEINLINE uint64_t candidateMask( NeedleVector v ) noexcept
	{
		return mask( v );
	}

	static SIR_FORCEINLINE SIRSIMDTextCounts countBlock( const uint8_t *pData ) noexcept
	{
		const uint8x16_t v = vld1q_u8( pData );
		const uint8x16_t vCont = vceqq_u8( vandq_u8( v, vdupq_n_u8( 0xc0 ) ), vdupq_n_u8( 0x80 ) );
		return { vaddvq_u8( vshrq_n_u8( vceqq_u8( v, vdupq_n_u8( 10 ) ), 7 ) ), WIDTH - vaddvq_u8( vshrq_n_u8( vCont, 7 ) ) };
	}

	static SIR_FORCEINLINE bool anyHigh4( const uint8_t *pData ) noexcept
	{
		const uint8x16_t v =
			vorrq_u8( vorrq_u8( vld1q_u8( pData ), vld1q_u8( pData + WIDTH ) ), vorrq_u8( vld1q_u8( pData + WIDTH * 2 ), vld1q_u8( pData + WIDTH * 3 ) ) );
		return vmaxvq_u8( v ) >= 128;
	}

	static SIR_FORCEINLINE bool validUtf8Block( const uint8_t *pCurrent ) noexcept
	{
		const uint8x16_t vCurrent = vld1q_u8( pCurrent );
		const uint8x16_t vPrev = vld1q_u8( pCurrent - 1 );
		const uint8x16_t vFlags = vandq_u8( vandq_u8( vqtbl1q_u8( vld1q_u8( SIR_UTF8_PREV_HIGH ), vshrq_n_u8( vPrev, 4 ) ),
												vqtbl1q_u8( vld1q_u8( SIR_UTF8_PREV_LOW ), vandq_u8( vPrev, vdupq_n_u8( 15 ) ) ) ),
			vqtbl1q_u8( vld1q_u8( SIR_UTF8_CURRENT_HIGH ), vshrq_n_u8( vCurrent, 4 ) ) );
		const uint8x16_t vExpected = vandq_u8(
			vorrq_u8( vcgeq_u8( vld1q_u8( pCurrent - 2 ), vdupq_n_u8( 0xe0 ) ), vcgeq_u8( vld1q_u8( pCurrent - 3 ), vdupq_n_u8( 0xf0 ) ) ), vdupq_n_u8( 128 ) );
		return vmaxvq_u8( vorrq_u8( veorq_u8( vFlags, vExpected ), vcgtq_u8( vCurrent, vdupq_n_u8( 0xf4 ) ) ) ) == 0;
	}

	static SIR_FORCEINLINE uint32_t mask( uint8x16_t v ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_WEIGHTS[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
		const uint8x16_t vWeighted = vmulq_u8( vshrq_n_u8( v, 7 ), vld1q_u8( SZ_WEIGHTS ) );
		return static_cast<uint32_t>( vaddv_u8( vget_low_u8( vWeighted ) ) ) | ( static_cast<uint32_t>( vaddv_u8( vget_high_u8( vWeighted ) ) ) << 8 );
	}

	static SIR_FORCEINLINE uint64_t equalMask( const uint8_t *pData, uint8_t nByte ) noexcept
	{
		return mask( vceqq_u8( vld1q_u8( pData ), vdupq_n_u8( nByte ) ) );
	}

	static SIR_FORCEINLINE uint64_t highMask( const uint8_t *pData ) noexcept
	{
		return mask( vld1q_u8( pData ) );
	}

	static SIR_FORCEINLINE uint64_t rangeMask( const uint8_t *pData, uint8_t nLow, uint8_t nHigh ) noexcept
	{
		const uint8x16_t v = vld1q_u8( pData );
		return mask( vandq_u8( vcgeq_u8( v, vdupq_n_u8( nLow ) ), vcleq_u8( v, vdupq_n_u8( nHigh ) ) ) );
	}

	static SIR_FORCEINLINE uint64_t classMask( const uint8_t *pData, SIRSIMDByteClass eClass ) noexcept
	{
		const uint32_t iClass = static_cast<uint32_t>( eClass );
		if ( iClass >= sizeof( SIR_SIMD_CLASS_TABLES ) / sizeof( SIR_SIMD_CLASS_TABLES[0] ) ) {
			return 0;
		}
		const SIRSIMDClassTable& rTable = SIR_SIMD_CLASS_TABLES[iClass];
		alignas( 16 ) static constexpr uint8_t SZ_BITS[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
		const uint8x16_t v = vld1q_u8( pData );
		const uint8x16_t vLo = vandq_u8( v, vdupq_n_u8( 15 ) );
		const uint8x16_t vHi = vshrq_n_u8( v, 4 );
		const uint8x16_t vBit = vqtbl1q_u8( vld1q_u8( SZ_BITS ), vHi );
		const uint8x16_t vLow = vtstq_u8( vqtbl1q_u8( vld1q_u8( rTable.szLow ), vLo ), vBit );
		const uint8x16_t vHigh = vtstq_u8( vqtbl1q_u8( vld1q_u8( rTable.szHigh ), vLo ), vBit );
		return mask( vbslq_u8( vcgeq_u8( v, vdupq_n_u8( 128 ) ), vHigh, vLow ) );
	}

	static SIR_FORCEINLINE void utf8Masks( const uint8_t *pData, uint64_t& rCont, uint64_t& rTwo, uint64_t& rThree, uint64_t& rFour ) noexcept
	{
		alignas( 16 ) static constexpr uint8_t SZ_TYPE[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 4 };
		const uint8x16_t v = vld1q_u8( pData );
		const uint8x16_t vType = vqtbl1q_u8( vld1q_u8( SZ_TYPE ), vshrq_n_u8( v, 4 ) );
		rCont = mask( vceqq_u8( vType, vdupq_n_u8( 1 ) ) );
		rTwo = mask( vandq_u8( vceqq_u8( vType, vdupq_n_u8( 2 ) ), vcgeq_u8( v, vdupq_n_u8( 0xc2 ) ) ) );
		rThree = mask( vceqq_u8( vType, vdupq_n_u8( 3 ) ) );
		rFour = mask( vandq_u8( vceqq_u8( vType, vdupq_n_u8( 4 ) ), vcleq_u8( v, vdupq_n_u8( 0xf4 ) ) ) );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE uint8x16_t fold( uint8x16_t v ) noexcept
	{
		const uint8x16_t vLetters = vandq_u8( vcgeq_u8( v, vdupq_n_u8( bUpper ? 'a' : 'A' ) ), vcleq_u8( v, vdupq_n_u8( bUpper ? 'z' : 'Z' ) ) );
		return veorq_u8( v, vandq_u8( vLetters, vdupq_n_u8( 32 ) ) );
	}

	template <bool bInsensitive>
	static SIR_FORCEINLINE uint64_t differenceMask( const uint8_t *pLeft, const uint8_t *pRight ) noexcept
	{
		uint8x16_t vLeft = vld1q_u8( pLeft );
		uint8x16_t vRight = vld1q_u8( pRight );
		if constexpr ( bInsensitive ) {
			vLeft = fold<false>( vLeft );
			vRight = fold<false>( vRight );
		}
		const uint8x16_t vDiff = veorq_u8( vLeft, vRight );
		if ( vmaxvq_u8( vDiff ) == 0 ) {
			return 0;
		}
		return mask( vmvnq_u8( vceqq_u8( vDiff, vdupq_n_u8( 0 ) ) ) );
	}

	template <bool bUpper>
	static SIR_FORCEINLINE void changeCase( uint8_t *pOutput, const uint8_t *pInput ) noexcept
	{
		vst1q_u8( pOutput, fold<bUpper>( vld1q_u8( pInput ) ) );
	}

	static SIR_FORCEINLINE uint64x2_t pack( uint64x2_t v ) noexcept
	{
		v = vorrq_u64(
			vandq_u64( v, vdupq_n_u64( UINT64_C( 0x003f003f003f003f ) ) ), vandq_u64( vshrq_n_u64( v, 2 ), vdupq_n_u64( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ) );
		v = vorrq_u64(
			vandq_u64( v, vdupq_n_u64( UINT64_C( 0x00000fff00000fff ) ) ), vandq_u64( vshrq_n_u64( v, 4 ), vdupq_n_u64( UINT64_C( 0x00fff00000fff000 ) ) ) );
		return vorrq_u64(
			vandq_u64( v, vdupq_n_u64( UINT64_C( 0x0000000000ffffff ) ) ), vandq_u64( vshrq_n_u64( v, 8 ), vdupq_n_u64( UINT64_C( 0x0000ffffff000000 ) ) ) );
	}

	static SIR_FORCEINLINE uint64x2_t unpack( uint64x2_t v ) noexcept
	{
		v = vorrq_u64(
			vandq_u64( v, vdupq_n_u64( UINT64_C( 0x0000000000ffffff ) ) ), vshlq_n_u64( vandq_u64( v, vdupq_n_u64( UINT64_C( 0x0000ffffff000000 ) ) ), 8 ) );
		v = vorrq_u64(
			vandq_u64( v, vdupq_n_u64( UINT64_C( 0x00000fff00000fff ) ) ), vshlq_n_u64( vandq_u64( v, vdupq_n_u64( UINT64_C( 0x00fff00000fff000 ) ) ), 4 ) );
		return vorrq_u64(
			vandq_u64( v, vdupq_n_u64( UINT64_C( 0x003f003f003f003f ) ) ), vshlq_n_u64( vandq_u64( v, vdupq_n_u64( UINT64_C( 0x0fc00fc00fc00fc0 ) ) ), 2 ) );
	}
};

}
#endif // __SIR_SIMDNEONTEXTOPS_H__
