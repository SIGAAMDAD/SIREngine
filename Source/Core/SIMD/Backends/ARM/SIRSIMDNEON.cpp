// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#include <Core/SIMD/Backends/ARM/SIRSIMDNEON.h>
#if SIR_SIMD_ARM64
#include <arm_neon.h>
#include <Core/Algorithms/SIRBitOps.h>

template <bool bIntersection, bool bExclude = false>
static uint64_t countNEON( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	uint64x2_t vTotal = vdupq_n_u64( 0 );
	uint32_t i = 0;
	for ( ; nWords - i >= 2; i += 2 ) {
		uint64x2_t v = vld1q_u64( pLeft + i );
		if constexpr ( bIntersection ) {
			v = vandq_u64( v, vld1q_u64( pRight + i ) );
		}
		if constexpr ( bExclude ) {
			v = vbicq_u64( v, vld1q_u64( pExcluded + i ) );
		}
		vTotal = vaddq_u64( vTotal, vpaddlq_u32( vpaddlq_u16( vpaddlq_u8( vcntq_u8( vreinterpretq_u8_u64( v ) ) ) ) ) );
	}
	uint64_t nTotal = vgetq_lane_u64( vTotal, 0 ) + vgetq_lane_u64( vTotal, 1 );
	for ( ; i < nWords; ++i ) {
		if constexpr ( bExclude ) {
			nTotal += SIRBitOps::nativeCount( pLeft[i] & pRight[i] & ~pExcluded[i] );
		} else if constexpr ( bIntersection ) {
			nTotal += SIRBitOps::nativeCount( pLeft[i] & pRight[i] );
		} else {
			nTotal += SIRBitOps::nativeCount( pLeft[i] );
		}
	}
	return nTotal;
}

void SIRSIMDNEON::flipWords( uint64_t *pWords, uint32_t nCount ) noexcept
{
	uint32_t i = 0;
	for ( ; nCount - i >= 2; i += 2 ) {
		vst1q_u64( pWords + i, vreinterpretq_u64_u32( vmvnq_u32( vreinterpretq_u32_u64( vld1q_u64( pWords + i ) ) ) ) );
	}
	for ( ; i < nCount; ++i ) {
		pWords[i] = ~pWords[i];
	}
}

uint64_t SIRSIMDNEON::countBits( const uint64_t *pData, uint32_t nWords ) noexcept
{
	return countNEON<false>( pData, nullptr, nullptr, nWords );
}

uint64_t SIRSIMDNEON::countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept
{
	return countNEON<true>( pLeft, pRight, nullptr, nWords );
}

uint64_t SIRSIMDNEON::countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept
{
	return countNEON<true, true>( pLeft, pRight, pExcluded, nWords );
}

#endif
