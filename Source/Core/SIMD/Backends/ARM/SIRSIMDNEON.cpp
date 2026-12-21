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

#include <Core/SIMD/Backends/ARM/SIRSIMDNEON.h>
#if SIR_SIMD_ARM64
#include <arm_neon.h>
#include <Core/Base/SIRBitOps.h>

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

void SIRSIMDNEON::mathBinaryFloat( float *pOutput, const float *pLeft, const float *pRight, uint32_t nCount, SIRSIMDBinaryOp eOp ) noexcept
{
	uint32_t i = 0;
	for ( ; nCount - i >= 4; i += 4 ) {
		const float32x4_t vL = vld1q_f32( pLeft + i );
		const float32x4_t vR = vld1q_f32( pRight + i );
		float32x4_t vRes;
		switch ( eOp ) {
		case SIRSIMDBinaryOp::Add:
			vRes = vaddq_f32( vL, vR );
			break;
		case SIRSIMDBinaryOp::Subtract:
			vRes = vsubq_f32( vL, vR );
			break;
		case SIRSIMDBinaryOp::Multiply:
			vRes = vmulq_f32( vL, vR );
			break;
		case SIRSIMDBinaryOp::Divide:
			vRes = vdivq_f32( vL, vR );
			break;
		default:
			vRes = vL;
			break;
		}
		vst1q_f32( pOutput + i, vRes );
	}
	for ( ; i < nCount; ++i ) {
		switch ( eOp ) {
		case SIRSIMDBinaryOp::Add:
			pOutput[i] = pLeft[i] + pRight[i];
			break;
		case SIRSIMDBinaryOp::Subtract:
			pOutput[i] = pLeft[i] - pRight[i];
			break;
		case SIRSIMDBinaryOp::Multiply:
			pOutput[i] = pLeft[i] * pRight[i];
			break;
		case SIRSIMDBinaryOp::Divide:
			pOutput[i] = pLeft[i] / pRight[i];
			break;
		default:
			break;
		}
	}
}

void SIRSIMDNEON::mathScalarFloat( float *pOutput, const float *pInput, float s, uint32_t nCount, SIRSIMDScalarOp eOp ) noexcept
{
	const float32x4_t vS = vdupq_n_f32( s );
	uint32_t i = 0;
	for ( ; nCount - i >= 4; i += 4 ) {
		const float32x4_t vIn = vld1q_f32( pInput + i );
		float32x4_t vRes;
		switch ( eOp ) {
		case SIRSIMDScalarOp::Multiply:
			vRes = vmulq_f32( vIn, vS );
			break;
		case SIRSIMDScalarOp::Divide:
			vRes = vdivq_f32( vIn, vS );
			break;
		default:
			vRes = vIn;
			break;
		}
		vst1q_f32( pOutput + i, vRes );
	}
	for ( ; i < nCount; ++i ) {
		switch ( eOp ) {
		case SIRSIMDScalarOp::Multiply:
			pOutput[i] = pInput[i] * s;
			break;
		case SIRSIMDScalarOp::Divide:
			pOutput[i] = pInput[i] / s;
			break;
		default:
			break;
		}
	}
}

void SIRSIMDNEON::mathUnaryFloat( float *pOutput, const float *pInput, uint32_t nCount, SIRSIMDUnaryOp eOp ) noexcept
{
	const float32x4_t vZero = vdupq_n_f32( 0.0f );
	uint32_t i = 0;
	for ( ; nCount - i >= 4; i += 4 ) {
		const float32x4_t vIn = vld1q_f32( pInput + i );
		float32x4_t vRes;
		switch ( eOp ) {
		case SIRSIMDUnaryOp::Negate:
			vRes = vsubq_f32( vZero, vIn );
			break;
		default:
			vRes = vIn;
			break;
		}
		vst1q_f32( pOutput + i, vRes );
	}
	for ( ; i < nCount; ++i ) {
		switch ( eOp ) {
		case SIRSIMDUnaryOp::Negate:
			pOutput[i] = -pInput[i];
			break;
		default:
			break;
		}
	}
}

void SIRSIMDNEON::mathMultiplyFloat( float *pC, const float *pA, const float *pB, uint32_t nRowsA, uint32_t nInner, uint32_t nColsB ) noexcept
{
	for ( uint32_t r = 0; r < nRowsA; ++r ) {
		for ( uint32_t c = 0; c < nColsB; ++c ) {
			float acc = 0.0f;
			uint32_t k = 0;
			for ( ; nInner - k >= 4; k += 4 ) {
				const float32x4_t vA = vld1q_f32( pA + r * nInner + k );
				float32x4_t vAcc = vdupq_n_f32( acc );
				for ( uint32_t lane = 0; lane < 4; ++lane ) {
					const float32x4_t vALane = vdupq_n_f32( pA[r * nInner + k + lane] );
					const float32x4_t vB = vdupq_n_f32( pB[( k + lane ) * nColsB + c] );
					vAcc = vaddq_f32( vAcc, vmulq_f32( vALane, vB ) );
				}
				float lanes[4];
				vst1q_f32( lanes, vAcc );
				acc = lanes[0] + lanes[1] + lanes[2] + lanes[3];
			}
			for ( ; k < nInner; ++k ) {
				acc += pA[r * nInner + k] * pB[k * nColsB + c];
			}
			pC[r * nColsB + c] = acc;
		}
	}
}

bool SIRSIMDNEON::mathEqualFloat( const float *pLeft, const float *pRight, uint32_t nCount ) noexcept
{
	uint32_t i = 0;
	for ( ; nCount - i >= 4; i += 4 ) {
		const float32x4_t vL = vld1q_f32( pLeft + i );
		const float32x4_t vR = vld1q_f32( pRight + i );
		if ( vgetq_lane_f32( vL, 0 ) != vgetq_lane_f32( vR, 0 ) ||
		     vgetq_lane_f32( vL, 1 ) != vgetq_lane_f32( vR, 1 ) ||
		     vgetq_lane_f32( vL, 2 ) != vgetq_lane_f32( vR, 2 ) ||
		     vgetq_lane_f32( vL, 3 ) != vgetq_lane_f32( vR, 3 ) ) {
			return false;
		}
	}
	for ( ; i < nCount; ++i ) {
		if ( pLeft[i] != pRight[i] ) {
			return false;
		}
	}
	return true;
}

void SIRSIMDNEON::mathTransposeFloat( float *pOutput, const float *pInput, uint32_t nRows, uint32_t nCols ) noexcept
{
	for ( uint32_t r = 0; r < nRows; ++r ) {
		for ( uint32_t c = 0; c < nCols; ++c ) {
			pOutput[c * nRows + r] = pInput[r * nCols + c];
		}
	}
}

#endif
