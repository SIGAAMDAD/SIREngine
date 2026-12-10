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

#ifndef __SIR_MD5_H__
#define __SIR_MD5_H__

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/Cryptographic/SIRDigestOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Hashing/SIRConstHash.h>
#include <Core/Hashing/SIRHash.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// RFC 1321 MD5 (legacy checksums only; cryptographically broken).
namespace SIRMD5Detail
{
constexpr uint32_t S[64] = {
	7,
	12,
	17,
	22,
	7,
	12,
	17,
	22,
	7,
	12,
	17,
	22,
	7,
	12,
	17,
	22,
	5,
	9,
	14,
	20,
	5,
	9,
	14,
	20,
	5,
	9,
	14,
	20,
	5,
	9,
	14,
	20,
	4,
	11,
	16,
	23,
	4,
	11,
	16,
	23,
	4,
	11,
	16,
	23,
	4,
	11,
	16,
	23,
	6,
	10,
	15,
	21,
	6,
	10,
	15,
	21,
	6,
	10,
	15,
	21,
	6,
	10,
	15,
	21,
};

constexpr uint32_t K[64] = {
	UINT32_C( 0xd76aa478 ),
	UINT32_C( 0xe8c7b756 ),
	UINT32_C( 0x242070db ),
	UINT32_C( 0xc1bdceee ),
	UINT32_C( 0xf57c0faf ),
	UINT32_C( 0x4787c62a ),
	UINT32_C( 0xa8304613 ),
	UINT32_C( 0xfd469501 ),
	UINT32_C( 0x698098d8 ),
	UINT32_C( 0x8b44f7af ),
	UINT32_C( 0xffff5bb1 ),
	UINT32_C( 0x895cd7be ),
	UINT32_C( 0x6b901122 ),
	UINT32_C( 0xfd987193 ),
	UINT32_C( 0xa679438e ),
	UINT32_C( 0x49b40821 ),
	UINT32_C( 0xf61e2562 ),
	UINT32_C( 0xc040b340 ),
	UINT32_C( 0x265e5a51 ),
	UINT32_C( 0xe9b6c7aa ),
	UINT32_C( 0xd62f105d ),
	UINT32_C( 0x02441453 ),
	UINT32_C( 0xd8a1e681 ),
	UINT32_C( 0xe7d3fbc8 ),
	UINT32_C( 0x21e1cde6 ),
	UINT32_C( 0xc33707d6 ),
	UINT32_C( 0xf4d50d87 ),
	UINT32_C( 0x455a14ed ),
	UINT32_C( 0xa9e3e905 ),
	UINT32_C( 0xfcefa3f8 ),
	UINT32_C( 0x676f02d9 ),
	UINT32_C( 0x8d2a4c8a ),
	UINT32_C( 0xfffa3942 ),
	UINT32_C( 0x8771f681 ),
	UINT32_C( 0x6d9d6122 ),
	UINT32_C( 0xfde5380c ),
	UINT32_C( 0xa4beea44 ),
	UINT32_C( 0x4bdecfa9 ),
	UINT32_C( 0xf6bb4b60 ),
	UINT32_C( 0xbebfbc70 ),
	UINT32_C( 0x289b7ec6 ),
	UINT32_C( 0xeaa127fa ),
	UINT32_C( 0xd4ef3085 ),
	UINT32_C( 0x04881d05 ),
	UINT32_C( 0xd9d4d039 ),
	UINT32_C( 0xe6db99e5 ),
	UINT32_C( 0x1fa27cf8 ),
	UINT32_C( 0xc4ac5665 ),
	UINT32_C( 0xf4292244 ),
	UINT32_C( 0x432aff97 ),
	UINT32_C( 0xab9423a7 ),
	UINT32_C( 0xfc93a039 ),
	UINT32_C( 0x655b59c3 ),
	UINT32_C( 0x8f0ccc92 ),
	UINT32_C( 0xffeff47d ),
	UINT32_C( 0x85845dd1 ),
	UINT32_C( 0x6fa87e4f ),
	UINT32_C( 0xfe2ce6e0 ),
	UINT32_C( 0xa3014314 ),
	UINT32_C( 0x4e0811a1 ),
	UINT32_C( 0xf7537e82 ),
	UINT32_C( 0xbd3af235 ),
	UINT32_C( 0x2ad7d2bb ),
	UINT32_C( 0xeb86d391 ),
};

inline void compress( uint32_t *pState, const uint8_t *pBlock ) noexcept
{
	uint32_t nM[16];
	for ( int iWord = 0; iWord < 16; ++iWord ) {
		nM[iWord] = SIRMemoryOps::readLittle<uint32_t>( pBlock + iWord * 4 );
	}

	uint32_t nA = pState[0];
	uint32_t nB = pState[1];
	uint32_t nC = pState[2];
	uint32_t nD = pState[3];

	for ( int iRound = 0; iRound < 64; ++iRound ) {
		uint32_t nF;
		int nIndex;
		if ( iRound < 16 ) {
			nF = ( nB & nC ) | ( ~nB & nD );
			nIndex = iRound;
		} else if ( iRound < 32 ) {
			nF = ( nD & nB ) | ( ~nD & nC );
			nIndex = ( 5 * iRound + 1 ) % 16;
		} else if ( iRound < 48 ) {
			nF = nB ^ nC ^ nD;
			nIndex = ( 3 * iRound + 5 ) % 16;
		} else {
			nF = nC ^ ( nB | ~nD );
			nIndex = ( 7 * iRound ) % 16;
		}
		const uint32_t nTemp = nD;
		nD = nC;
		nC = nB;
		nB = nB + SIRBitOps::rotl32( nA + nF + K[iRound] + nM[nIndex], S[iRound] );
		nA = nTemp;
	}

	pState[0] += nA;
	pState[1] += nB;
	pState[2] += nC;
	pState[3] += nD;
}

inline void md5( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest ) noexcept
{
	uint32_t nState[4] = {
		UINT32_C( 0x67452301 ),
		UINT32_C( 0xefcdab89 ),
		UINT32_C( 0x98badcfe ),
		UINT32_C( 0x10325476 ),
	};

	const size_t nBlocks = nBytes / 64;
	for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
		compress( nState, pBytes + iBlock * 64 );
	}

	uint8_t nTail[128];
	const size_t nPadLength = SIRDigestOps::pad<64, 8, false>( nTail, pBytes, nBytes );
	compress( nState, nTail );
	if ( nPadLength == 128 ) {
		compress( nState, nTail + 64 );
	}

	for ( int iWord = 0; iWord < 4; ++iWord ) {
		SIRMemoryOps::writeLittle<uint32_t>( pDigest + iWord * 4, nState[iWord] );
	}
}

} // namespace SIRMD5Detail

// MD5 policy. hashBytes returns the first 8 digest bytes little-endian.
class SIRMD5 final : public SIRConstHash<SIRMD5>
{
public:
	explicit constexpr SIRMD5() noexcept = default;
	explicit constexpr SIRMD5( const SIRMD5& ) noexcept = default;
	explicit constexpr SIRMD5( SIRMD5&& ) noexcept = default;
	~SIRMD5() noexcept = default;
	SIRMD5& operator=( const SIRMD5& ) noexcept = default;
	SIRMD5& operator=( SIRMD5&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;
	static constexpr size_t DIGEST_SIZE = 16;

	static void hashOneShotDigest( uint8_t *pDigest, const uint8_t *pBytes, size_t nBytes ) noexcept
	{
		SIR_ASSERT( pDigest != nullptr );
		SIRMD5Detail::md5( pBytes, nBytes, pDigest );
	}

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		( void )nSeed;
		uint8_t nDigest[DIGEST_SIZE];
		hashOneShotDigest( nDigest, pBytes, nBytes );
		return SIRMemoryOps::readLittle<uint64_t>( nDigest );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRMD5Runtime final : public SIRRuntimeHashAdapter<SIRMD5>
{
public:
	explicit SIRMD5Runtime( void ) noexcept = default;
};

#endif // __SIR_MD5_H__
