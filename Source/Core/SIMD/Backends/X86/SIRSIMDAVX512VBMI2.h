// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_SIMD_AVX512VBMI2_H__
#define __SIR_SIMD_AVX512VBMI2_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif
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
#endif
