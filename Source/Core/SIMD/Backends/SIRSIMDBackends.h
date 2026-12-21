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

#ifndef __SIR_SIMDBACKENDS_H__
#define __SIR_SIMDBACKENDS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/SIMD/SIRSIMDTypes.h>
#include <stdint.h>

#if defined( _M_X64 ) || defined( _M_IX86 ) || defined( __i386__ ) || defined( __x86_64__ )
#define SIR_SIMD_X86 1
#else
#define SIR_SIMD_X86 0
#endif

#if defined( _M_ARM64 ) || defined( __aarch64__ )
#define SIR_SIMD_ARM64 1
#else
#define SIR_SIMD_ARM64 0
#endif

// Native kernel interface: callers validate nonempty ranges and mask widths.
// Searches return UINT32_MAX except projected find/lower bound, which return count.
// All buffers contain exactly the advertised readable/writable range.
class SIRSIMDKernelTable
{
public:
	virtual SIRSIMDBackend getBackend( void ) const noexcept = 0;
	virtual bool equals( const void *pLeft, const void *pRight, uint32_t nBytes ) noexcept = 0;
	virtual bool equalsAsciiInsensitive( const uint8_t *pLeft, const uint8_t *pRight, uint32_t nBytes ) noexcept = 0;
	virtual uint32_t findByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept = 0;
	virtual uint32_t matchMask( const uint8_t *pData, uint32_t nValid, uint8_t nNeedle ) noexcept = 0;
	virtual uint32_t findU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept = 0;
	virtual uint64_t countBits( const uint64_t *pData, uint32_t nWords ) noexcept = 0;
	virtual float sumFloat( const float *pData, uint32_t nCount ) noexcept = 0;
	virtual uint32_t crc32( const uint8_t *pData, uint32_t nBytes, uint32_t nSeed ) noexcept = 0;
	virtual uint32_t asciiPrefix( const uint8_t *pData, uint32_t nBytes ) noexcept = 0;
	virtual uint32_t findLastByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept = 0;
	virtual uint32_t findNotByte( const uint8_t *pData, uint32_t nBytes, uint8_t nNeedle ) noexcept = 0;
	virtual uint32_t findEitherByte( const uint8_t *pData, uint32_t nBytes, uint8_t nFirst, uint8_t nSecond ) noexcept = 0;
	virtual uint32_t eitherMask( const uint8_t *pData, uint32_t nValid, uint8_t nFirst, uint8_t nSecond ) noexcept = 0;
	virtual uint32_t highMask( const uint8_t *pData, uint32_t nValid ) noexcept = 0;
	virtual uint32_t countEqualU32( const uint32_t *pData, uint32_t nCount, uint32_t nNeedle ) noexcept = 0;
	virtual uint32_t findNonzeroU64( const uint64_t *pData, uint32_t nWords ) noexcept = 0;
	virtual void bitwiseWords( uint64_t *pOutput, const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords, SIRSIMDBitwiseOp eOp ) noexcept = 0;
	virtual uint64_t countIntersection( const uint64_t *pLeft, const uint64_t *pRight, uint32_t nWords ) noexcept = 0;
	virtual void unpackFixedU8( uint8_t *pOutput, const uint8_t *pPacked, uint32_t nValues, uint8_t nBits ) noexcept = 0;
	virtual void lowerAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept = 0;
	virtual void upperAscii( uint8_t *pOutput, const uint8_t *pInput, uint32_t nBytes ) noexcept = 0;
	virtual size_t matchingBytes( const uint8_t *pLeft, const uint8_t *pRight, size_t nCount ) noexcept = 0;
	virtual bool containsU32( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept = 0;
	virtual uint32_t matchU32Mask( const uint32_t *pData, uint32_t nCount, uint32_t nKey ) noexcept = 0;
	virtual uint32_t lowerBound32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept = 0;
	virtual uint32_t findProjected32( const SIRSIMDKeyRange& rRange, uint32_t nKey ) noexcept = 0;
	// Alignment is a nonzero power of two. Equal-size candidates prefer the first index.
	virtual uint32_t findBestFit32( const SIRSIMDExtentRange& rRange, uint32_t nMinimum, uint32_t nAlignment ) noexcept = 0;
	// nOffset selects a readable 32-bit member in every record; stride is in bytes.
	virtual bool anyMasked32( const SIRSIMDKeyRange& rRange, uint32_t nOffset, uint32_t nMask ) noexcept = 0;
	virtual void flipWords( uint64_t *pWords, uint32_t nCount ) noexcept = 0;
	virtual bool anyWordGroup8( const uint64_t *pWords, uint64_t nInvert ) noexcept = 0;
	virtual uint32_t nonzeroMask4( const uint64_t *pWords, uint64_t nInvert ) noexcept = 0;
	virtual uint32_t maskedEqual4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept = 0;
	virtual uint64_t selectPacked4( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept = 0;
	virtual uint32_t signMask4( const uint64_t *pWords ) noexcept = 0;
	virtual uint32_t maskedEqual8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept = 0;
	virtual uint64_t selectPacked8( const uint64_t *pWords, uint64_t nMask, uint64_t nKey, bool& rTerminal ) noexcept = 0;
	virtual uint32_t signMask8( const uint64_t *pWords ) noexcept = 0;
	virtual uint64_t selectPacked2( const uint64_t *pWords, uint64_t nMask, uint64_t nKey ) noexcept = 0;
	virtual uint64_t countIntersectionAndNot( const uint64_t *pWords, const uint64_t *pOther, const uint64_t *pExcluded, uint32_t nWords ) noexcept = 0;
	virtual uint32_t unpackVarint32( uint64_t nPacked ) noexcept = 0;
	virtual uint64_t extractBits( uint64_t nValue, uint64_t nMask ) noexcept = 0;
	virtual uint64_t depositBits( uint64_t nValue, uint64_t nMask ) noexcept = 0;
	virtual uint32_t selectSetBit( uint64_t nWord, uint32_t nOrdinal ) noexcept = 0;
	virtual SIRSIMDControlMasks compareControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept = 0;
	virtual uint32_t compactControlMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount, uint8_t nState ) noexcept = 0;
	virtual uint32_t compactLiveMask( const uint8_t *pControl, uint32_t iStart, uint32_t nCount ) noexcept = 0;
	virtual SIRSIMDControlMasks compareCompactControl( const uint8_t *pControl, uint32_t nCount, uint8_t nFingerprint ) noexcept = 0;
	virtual void shiftBytes( void *pDestination, const void *pSource, size_t nBytes, bool bRight ) noexcept = 0;
	virtual void compactEight( uint32_t *pOutput, const uint32_t *pInput, uint32_t nMask ) noexcept = 0;
	virtual uint32_t validPrefix( const uint64_t *pValues, uint32_t nCount, uint64_t nLimit ) noexcept = 0;
	virtual void unpackBitRange32( const SIRSIMDPackedRange& rRange, uint32_t *pValues ) noexcept = 0;
	virtual bool containsPacked32( const SIRSIMDPackedRange& rRange, uint32_t nKey ) noexcept = 0;
	virtual uint32_t unpackAligned( const uint8_t *pBytes, uint32_t *pValues, uint32_t nCount, uint32_t nBits ) noexcept = 0;
	virtual uint32_t packAligned( const uint32_t *pValues, uint8_t *pBytes, uint32_t nCount, uint32_t nBits ) noexcept = 0;
	virtual uint32_t packNarrow( const uint64_t *pValues, uint32_t nCount, uint32_t nBits, uint64_t *pWords ) noexcept = 0;

	// Matrix/SIMD math kernels. All float kernels operate on nCount float elements.
	// mathBinaryFloat: elementwise binary op on pLeft and pRight, writing to pOutput.
	// Exact in-place aliasing (pOutput == pLeft or pOutput == pRight) is permitted.
	// Partial overlap beyond exact alias is not guaranteed.
	virtual void mathBinaryFloat( float *pOutput, const float *pLeft, const float *pRight, uint32_t nCount, SIRSIMDBinaryOp eOp ) noexcept = 0;
	// mathScalarFloat: elementwise scalar op on pInput with scalar s, writing to pOutput.
	// Exact in-place aliasing (pOutput == pInput) is permitted.
	virtual void mathScalarFloat( float *pOutput, const float *pInput, float s, uint32_t nCount, SIRSIMDScalarOp eOp ) noexcept = 0;
	// mathUnaryFloat: elementwise unary op on pInput, writing to pOutput.
	// Exact in-place aliasing (pOutput == pInput) is permitted.
	virtual void mathUnaryFloat( float *pOutput, const float *pInput, uint32_t nCount, SIRSIMDUnaryOp eOp ) noexcept = 0;
	// mathMultiplyFloat: matrix multiply A (nRowsA x nInner) * B (nInner x nColsB) -> C (nRowsA x nColsB).
	// All matrices row-major, leading dimension equals column count. Output must not alias inputs.
	virtual void mathMultiplyFloat( float *pC, const float *pA, const float *pB, uint32_t nRowsA, uint32_t nInner, uint32_t nColsB ) noexcept = 0;
	// mathEqualFloat: elementwise exact equality of pLeft and pRight over nCount elements.
	virtual bool mathEqualFloat( const float *pLeft, const float *pRight, uint32_t nCount ) noexcept = 0;
	// mathTransposeFloat: transpose a row-major nRows x nCols matrix in place or to output.
	// Output may alias input only for square matrices with exact in-place transpose.
	virtual void mathTransposeFloat( float *pOutput, const float *pInput, uint32_t nRows, uint32_t nCols ) noexcept = 0;

protected:
	~SIRSIMDKernelTable() = default;
};

#endif // __SIR_SIMDBACKENDS_H__
