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

#ifndef __SIR_SIMDBMI2_H__
#define __SIR_SIMDBMI2_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/Scalar/SIRSIMDScalar.h>

#if SIR_SIMD_X86 && ( defined( __x86_64__ ) || defined( _M_X64 ) )
class SIRSIMDBMI2 final : public SIRSIMDScalar
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::BMI2;
	}

	uint32_t unpackVarint32( uint64_t nPacked ) noexcept override;
	uint64_t extractBits( uint64_t nValue, uint64_t nMask ) noexcept override;
	uint64_t depositBits( uint64_t nValue, uint64_t nMask ) noexcept override;
	uint32_t selectSetBit( uint64_t nWord, uint32_t nOrdinal ) noexcept override;
};
#endif

#endif // __SIR_SIMDBMI2_H__
