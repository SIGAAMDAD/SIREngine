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

#ifndef __SIR_SIMDHASHINLINE_H__
#define __SIR_SIMDHASHINLINE_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRByteOps.h>
#include <Core/SIMD/SIRSIMDInline.h>

// Eight little-endian lanes, 64 input bytes and 64 secret bytes.
// All SIMD instructions are guaranteed by the baseline target architecture.
class SIRSIMDHashInline final
{
public:
	static SIR_FORCEINLINE void accumulateXXH3( uint64_t *pAcc, const uint8_t *pInput, const uint8_t *pSecret ) noexcept
	{
#if defined( __x86_64__ ) || defined( _M_X64 )
		for ( uint32_t i = 0; i < 8; i += 2 ) {
			const __m128i vData = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pInput + i * 8 ) );
			const __m128i vKey = _mm_xor_si128( vData, _mm_loadu_si128( reinterpret_cast<const __m128i *>( pSecret + i * 8 ) ) );
			const __m128i vProduct = _mm_mul_epu32( vKey, _mm_srli_epi64( vKey, 32 ) );
			const __m128i vSwapped = _mm_shuffle_epi32( vData, _MM_SHUFFLE( 1, 0, 3, 2 ) );
			const __m128i vAcc = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pAcc + i ) );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pAcc + i ), _mm_add_epi64( vAcc, _mm_add_epi64( vProduct, vSwapped ) ) );
		}
#elif ( defined( __aarch64__ ) || defined( _M_ARM64 ) ) && !defined( __AARCH64EB__ )
		for ( uint32_t i = 0; i < 8; i += 2 ) {
			const uint64x2_t vData = vreinterpretq_u64_u8( vld1q_u8( pInput + i * 8 ) );
			const uint64x2_t vKey = veorq_u64( vData, vreinterpretq_u64_u8( vld1q_u8( pSecret + i * 8 ) ) );
			const uint64x2_t vProduct = vmull_u32( vmovn_u64( vKey ), vmovn_u64( vshrq_n_u64( vKey, 32 ) ) );
			vst1q_u64( pAcc + i, vaddq_u64( vld1q_u64( pAcc + i ), vaddq_u64( vProduct, vextq_u64( vData, vData, 1 ) ) ) );
		}
#else
		for ( uint32_t i = 0; i < 8; ++i ) {
			const uint64_t nData = SIRByteOps::readLittle<uint64_t>( pInput + i * 8 );
			const uint64_t nKey = nData ^ SIRByteOps::readLittle<uint64_t>( pSecret + i * 8 );
			pAcc[i ^ 1] += nData;
			pAcc[i] += uint64_t( static_cast<uint32_t>( nKey ) ) * ( nKey >> 32 );
		}
#endif
	}

	static SIR_FORCEINLINE void scrambleXXH3( uint64_t *pAcc, const uint8_t *pSecret, uint32_t nPrime ) noexcept
	{
#if defined( __x86_64__ ) || defined( _M_X64 )
		const __m128i vPrime = _mm_set1_epi32( static_cast<int32_t>( nPrime ) );
		for ( uint32_t i = 0; i < 8; i += 2 ) {
			const __m128i vAcc = _mm_loadu_si128( reinterpret_cast<const __m128i *>( pAcc + i ) );
			const __m128i vKey =
				_mm_xor_si128( _mm_xor_si128( vAcc, _mm_srli_epi64( vAcc, 47 ) ), _mm_loadu_si128( reinterpret_cast<const __m128i *>( pSecret + i * 8 ) ) );
			const __m128i vLow = _mm_mul_epu32( vKey, vPrime );
			const __m128i vHigh = _mm_mul_epu32( _mm_srli_epi64( vKey, 32 ), vPrime );
			_mm_storeu_si128( reinterpret_cast<__m128i *>( pAcc + i ), _mm_add_epi64( vLow, _mm_slli_epi64( vHigh, 32 ) ) );
		}
#elif ( defined( __aarch64__ ) || defined( _M_ARM64 ) ) && !defined( __AARCH64EB__ )
		const uint32x2_t vPrime = vdup_n_u32( nPrime );
		for ( uint32_t i = 0; i < 8; i += 2 ) {
			const uint64x2_t vAcc = vld1q_u64( pAcc + i );
			const uint64x2_t vKey = veorq_u64( veorq_u64( vAcc, vshrq_n_u64( vAcc, 47 ) ), vreinterpretq_u64_u8( vld1q_u8( pSecret + i * 8 ) ) );
			const uint64x2_t vLow = vmull_u32( vmovn_u64( vKey ), vPrime );
			const uint64x2_t vHigh = vmull_u32( vmovn_u64( vshrq_n_u64( vKey, 32 ) ), vPrime );
			vst1q_u64( pAcc + i, vaddq_u64( vLow, vshlq_n_u64( vHigh, 32 ) ) );
		}
#else
		for ( uint32_t i = 0; i < 8; ++i ) {
			const uint64_t nAcc = pAcc[i];
			pAcc[i] = ( nAcc ^ ( nAcc >> 47 ) ^ SIRByteOps::readLittle<uint64_t>( pSecret + i * 8 ) ) * nPrime;
		}
#endif
	}
};

#endif // __SIR_SIMDHASHINLINE_H__
