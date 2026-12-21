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

#ifndef __SIR_SIMDSSSE3_H__
#define __SIR_SIMDSSSE3_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/Scalar/SIRSIMDScalar.h>

class SIRSIMDSSSE3 final : public SIRSIMDScalar
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::SSSE3;
	}

	uint64_t countBits( const uint64_t *pData, uint32_t nWords ) noexcept override;
	void compactEight( uint32_t *pOutput, const uint32_t *pInput, uint32_t nMask ) noexcept override;
	uint32_t unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount, uint32_t nBits ) noexcept override;
	uint64_t countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept override;
	uint64_t countIntersectionAndNot( const uint64_t *pLeft, const uint64_t *pRight, const uint64_t *pExcluded, uint32_t nWords ) noexcept override;
};

#endif // __SIR_SIMDSSSE3_H__
