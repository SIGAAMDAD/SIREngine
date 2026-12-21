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

#ifndef __SIR_SIMDAVX512VBMI2_H__
#define __SIR_SIMDAVX512VBMI2_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/X86/SIRSIMDAVX512BW.h>
#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_TEXT ) && SIR_ENABLE_AVX512_TEXT && defined( SIR_ENABLE_AVX512_VBMI2_TEXT ) && SIR_ENABLE_AVX512_VBMI2_TEXT
class SIRSIMDAVX512VBMI2 final : public SIRSIMDAVX512BW
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::AVX512VBMI2;
	}

	uint32_t compactBytes( const uint8_t *pInput, uint8_t *pOutput, uint32_t nValid, uint64_t nMask ) noexcept override;
	void expandBytes( const uint8_t *pInput, uint8_t *pOutput, uint32_t nValid, uint64_t nMask ) noexcept override;
};
#endif
#endif // __SIR_SIMDAVX512VBMI2_H__
