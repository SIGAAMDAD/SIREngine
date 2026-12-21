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

#ifndef __SIR_SIMDAVX512BW_H__
#define __SIR_SIMDAVX512BW_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/X86/SIRSIMDAVX2.h>
#if SIR_SIMD_X86 && defined( SIR_ENABLE_AVX512_TEXT ) && SIR_ENABLE_AVX512_TEXT
class SIRSIMDAVX512BW : public SIRSIMDAVX2
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::AVX512BW;
	}

	uint32_t findFilteredNeedle( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept override;
	uint32_t findLastFilteredNeedle( const char *pText, const char *pNeedle, uint32_t nNeedle, uint32_t nCandidates ) noexcept override;
	bool isValidUtf8( const char *pText, size_t nBytes ) noexcept override;
	uint64_t classifyBytes( const uint8_t *pData, uint32_t nValid, SIRSIMDByteClass eClass ) noexcept override;
	SIRSIMDTextCounts countTextBytes( const uint8_t *pData, uint32_t nBytes ) noexcept override;
	SIRSIMDByteSelection selectByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle, uint32_t iOrdinal ) noexcept override;
	void writeDecimal8( uint32_t nValue, char *pOutput ) noexcept override;
	void writeDecimal8Batch( const uint32_t *pValues, char *pOutput, uint32_t nValues ) noexcept override;
	void packCodes8( const uint64_t *pCodes, uint64_t *pPacked, uint32_t nGroups ) noexcept override;
	void unpackCodes8( const uint64_t *pPacked, uint64_t *pCodes, uint32_t nGroups ) noexcept override;
	bool equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept override;
	bool equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept override;
	uint32_t findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept override;
	uint32_t matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept override;
	uint32_t asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept override;
	uint32_t findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept override;
	uint32_t findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept override;
	uint32_t findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept override;
	uint32_t eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept override;
	uint32_t highMask( const uint8_t *pData, uint32_t nValid ) noexcept override;
	void lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept override;
	void upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept override;
	size_t matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept override;
};
#endif
#endif // __SIR_SIMDAVX512BW_H__
