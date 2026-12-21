/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_SIMDNEON_H__
#define __SIR_SIMDNEON_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/Scalar/SIRSIMDScalar.h>

#if SIR_SIMD_ARM64
class SIRSIMDNEON final : public SIRSIMDScalar
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::NEON;
	}

	void flipWords( uint64_t *pWords, uint32_t nCount ) noexcept override;
	uint64_t countBits( const uint64_t *pData, uint32_t nWords ) noexcept override;
	uint64_t countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept override;
	uint64_t countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept override;

	// Matrix/SIMD math kernels.
	void mathBinaryFloat( float *pOutput, const float *pLeft, const float *pRight, uint32_t nCount, SIRSIMDBinaryOp eOp ) noexcept override;
	void mathScalarFloat( float *pOutput, const float *pInput, float s, uint32_t nCount, SIRSIMDScalarOp eOp ) noexcept override;
	void mathUnaryFloat( float *pOutput, const float *pInput, uint32_t nCount, SIRSIMDUnaryOp eOp ) noexcept override;
	void mathMultiplyFloat( float *pC, const float *pA, const float *pB, uint32_t nRowsA, uint32_t nInner, uint32_t nColsB ) noexcept override;
	bool mathEqualFloat( const float *pLeft, const float *pRight, uint32_t nCount ) noexcept override;
	void mathTransposeFloat( float *pOutput, const float *pInput, uint32_t nRows, uint32_t nCols ) noexcept override;
};
#endif
#endif // __SIR_SIMDNEON_H__
