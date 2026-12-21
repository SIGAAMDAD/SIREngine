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

#ifndef __SIR_SIMDAVX512COUNT_H__
#define __SIR_SIMDAVX512COUNT_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/Scalar/SIRSIMDScalar.h>

#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_BITCOUNT ) && SIR_ENABLE_AVX512_BITCOUNT
class SIRSIMDAVX512Count final : public SIRSIMDScalar
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::AVX512;
	}

	uint64_t countBits( const uint64_t *pData, uint32_t nWords ) noexcept override;
	uint64_t countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept override;
	uint64_t countIntersectionAndNot( const uint64_t *pWords, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept override;
};
#endif

#endif // __SIR_SIMDAVX512COUNT_H__
