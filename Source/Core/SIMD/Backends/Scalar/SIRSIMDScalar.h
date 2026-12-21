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

#ifndef __SIR_SIMDSCALAR_H__
#define __SIR_SIMDSCALAR_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/Backends/SIRSIMDBackends.h>

class SIRSIMDScalar : public SIRSIMDKernelTable
{
public:
	SIRSIMDBackend getBackend( void ) const noexcept override
	{
		return SIRSIMDBackend::Scalar;
	}

	bool equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept override;
	bool equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept override;
	uint32_t findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept override;
	uint32_t matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept override;
	uint32_t findU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept override;
	uint64_t countBits( const uint64_t *pData, uint32_t nWords ) noexcept override;
	float sumFloat( const float *pData, uint32_t nCount ) noexcept override;
	uint32_t crc32( const uint8_t *pData, uint32_t nBytes, uint32_t nSeed ) noexcept override;
	uint32_t asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept override;
	uint32_t findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept override;
	uint32_t findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept override;
	uint32_t findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept override;
	uint32_t eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept override;
	uint32_t highMask( const uint8_t *pData, uint32_t nValid ) noexcept override;
	uint32_t countEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept override;
	uint32_t findNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept override;
	void bitwiseWords( uint64_t *pOutput, const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords, SIRSIMDBitwiseOp eOp ) noexcept override;
	uint64_t countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept override;
	void unpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept override;
	void lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept override;
	void upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept override;
	size_t matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept override;
	bool containsU32( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept override;
	uint32_t matchU32Mask( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept override;
	uint32_t lowerBound32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept override;
	uint32_t findProjected32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept override;
	uint32_t findBestFit32( const SIRSIMDExtentRange& rRange, uint32_t nMinimum, uint32_t nAlignment ) noexcept override;
	bool anyMasked32( const SIRSIMDKeyRange& rRange, uint32_t nOffset, uint32_t nMask ) noexcept override;
	void flipWords( uint64_t *pWords, uint32_t nCount ) noexcept override;
	bool anyWordGroup8( const uint64_t *pWords, uint64_t nInvert ) noexcept override;
	uint32_t nonzeroMask4( const uint64_t *pWords, uint64_t nInvert ) noexcept override;
	uint32_t maskedEqual4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept override;
	uint64_t selectPacked4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept override;
	uint32_t signMask4( const uint64_t *pWords ) noexcept override;
	uint32_t maskedEqual8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept override;
	uint64_t selectPacked8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept override;
	uint32_t signMask8( const uint64_t *pWords ) noexcept override;
	uint64_t selectPacked2( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept override;
	uint64_t countIntersectionAndNot( const uint64_t *pWords, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept override;
	uint32_t unpackVarint32( uint64_t nPacked ) noexcept override;
	uint64_t extractBits( uint64_t nValue, uint64_t nMask ) noexcept override;
	uint64_t depositBits( uint64_t nValue, uint64_t nMask ) noexcept override;
	uint32_t selectSetBit( uint64_t nWord, uint32_t nOrdinal ) noexcept override;
	SIRSIMDControlMasks compareControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept override;
	uint32_t compactControlMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount, uint8_t nState ) noexcept override;
	uint32_t compactLiveMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount ) noexcept override;
	SIRSIMDControlMasks compareCompactControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept override;
	void shiftBytes( void *pDestination, const void *pSource, size_t nBytes, bool bRight ) noexcept override;
	void compactEight( uint32_t *pOutput, const uint32_t *pInput, uint32_t nMask ) noexcept override;
	uint32_t validPrefix( const uint64_t *pValues, uint32_t nCount, uint64_t nLimit ) noexcept override;
	void unpackBitRange32( const SIRSIMDPackedRange& rRange, uint32_t *pValues ) noexcept override;
	bool containsPacked32( const SIRSIMDPackedRange& rRange, uint32_t nKey ) noexcept override;
	uint32_t unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount, uint32_t nBits ) noexcept override;
	uint32_t packAligned( const uint32_t *pValues, uint8_t *pBytes, uint32_t nCount, uint32_t nBits ) noexcept override;
	uint32_t packNarrow( const uint64_t *pValues, uint32_t nCount, uint32_t nBits, uint64_t *pWords ) noexcept override;

	// Matrix/SIMD math kernels.
	void mathBinaryFloat( float *pOutput, const float *pLeft, const float *pRight, uint32_t nCount, SIRSIMDBinaryOp eOp ) noexcept override;
	void mathScalarFloat( float *pOutput, const float *pInput, float s, uint32_t nCount, SIRSIMDScalarOp eOp ) noexcept override;
	void mathUnaryFloat( float *pOutput, const float *pInput, uint32_t nCount, SIRSIMDUnaryOp eOp ) noexcept override;
	void mathMultiplyFloat( float *pC, const float *pA, const float *pB, uint32_t nRowsA, uint32_t nInner, uint32_t nColsB ) noexcept override;
	bool mathEqualFloat( const float *pLeft, const float *pRight, uint32_t nCount ) noexcept override;
	void mathTransposeFloat( float *pOutput, const float *pInput, uint32_t nRows, uint32_t nCols ) noexcept override;
};

#endif // __SIR_SIMDSCALAR_H__
