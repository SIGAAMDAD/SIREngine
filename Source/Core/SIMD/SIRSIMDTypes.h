// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til

#ifndef __SIR_SIMD_TYPES_H__
#define __SIR_SIMD_TYPES_H__

#include <stdint.h>

enum class SIRSIMDBackend : uint8_t
{
	Scalar,
	SSE2,
	SSE3,
	SSSE3,
	SSE41,
	SSE42,
	AVX,
	AVX2,
	NEON,
	POPCNT,
	AVX512,
	BMI2
};

enum class SIRSIMDKernel : uint8_t
{
	EqualBytes,
	FindByte,
	MatchByteMask,
	FindU32,
	CountSetBits,
	SumFloat32,
	CRC32C,
	AsciiPrefix,
	FindLastByte,
	FindNotByte,
	FindEitherByte,
	EitherByteMask,
	HighByteMask,
	CountEqualU32,
	FindNonzeroU64,
	BitwiseWords,
	CountIntersection,
	UnpackFixedU8,
	LowerAscii,
	UpperAscii,

	Count
};

// ANDNOT computes left & ~right. Exact source/destination aliases are allowed.
enum class SIRSIMDBitwiseOp : uint8_t
{
	And,
	Or,
	Xor,
	AndNot
};

struct SIRSIMDCapabilities
{
	uint64_t eCPUFeatures = 0;
	bool bSSE2 = false;
	bool bSSE3 = false;
	bool bSSSE3 = false;
	bool bSSE41 = false;
	bool bSSE42 = false;
	bool bAVX = false;
	bool bAVX2 = false;
	bool bNEON = false;
};

// A fully readable group of at most 32 control bytes or nibbles.
struct SIRSIMDControlMasks
{
	uint32_t nCandidates;
	uint32_t nEmpty;
	uint32_t nDeleted;
};

// First 32-bit field in each record. Stride is 4 or 8 bytes for SIMD rank kernels.
struct SIRSIMDKeyRange
{
	const void *pData;
	uint32_t nCount;
	uint32_t nStride;
	bool bSigned;
};

// Parallel offset and size planes; best-fit returns UINT32_MAX when no extent fits.
struct SIRSIMDExtentRange
{
	const uint32_t *pOffsets;
	const uint32_t *pSizes;
	uint32_t nCount;
};

// A packed word range with one readable guard word after the payload.
// Width is 1..32; the first field can begin at any bit offset.
struct SIRSIMDPackedRange
{
	const uint64_t *pWords;
	uint64_t iBit;
	uint32_t nCount;
	uint32_t nBits;
};

#endif
