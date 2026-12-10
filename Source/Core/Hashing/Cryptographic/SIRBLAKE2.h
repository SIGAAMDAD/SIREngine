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

#ifndef __SIR_BLAKE2_H__
#define __SIR_BLAKE2_H__

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>

#include <Core/Hashing/SIRConstHash.h>
#include <Core/Hashing/SIRHash.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// BLAKE2b (RFC 7693, unkeyed) one-shot. 64-bit state, 64-byte blocks.
class SIRBLAKE2Detail final
{
public:
	static constexpr uint64_t IV[8] = {
		UINT64_C( 0x6a09e667f3bcc908 ),
		UINT64_C( 0xbb67ae8584caa73b ),
		UINT64_C( 0x3c6ef372fe94f82b ),
		UINT64_C( 0xa54ff53a5f1d36f1 ),
		UINT64_C( 0x510e527fade682d1 ),
		UINT64_C( 0x9b05688c2b3e6c1f ),
		UINT64_C( 0x1f83d9abfb41bd6b ),
		UINT64_C( 0x5be0cd19137e2179 ),
	};

	static constexpr uint8_t SIGMA[12][16] = {
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
		{ 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
		{ 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 },
		{ 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 },
		{ 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 },
		{ 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 },
		{ 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 },
		{ 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 },
		{ 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 },
		{ 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 },
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
		{ 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
	};

	static constexpr size_t BLOCK_SIZE = 128;

	static void g( uint64_t *pV, int nA, int nB, int nC, int nD, uint64_t nX, uint64_t nY ) noexcept
	{
		pV[nA] = pV[nA] + pV[nB] + nX;
		pV[nD] = SIRBitOps::rotr64( pV[nD] ^ pV[nA], 32 );
		pV[nC] = pV[nC] + pV[nD];
		pV[nB] = SIRBitOps::rotr64( pV[nB] ^ pV[nC], 24 );
		pV[nA] = pV[nA] + pV[nB] + nY;
		pV[nD] = SIRBitOps::rotr64( pV[nD] ^ pV[nA], 16 );
		pV[nC] = pV[nC] + pV[nD];
		pV[nB] = SIRBitOps::rotr64( pV[nB] ^ pV[nC], 63 );
	}

	static void compress( uint64_t *pState, const uint8_t *pBlock, uint64_t nCounter, bool bIsLast ) noexcept
	{
		uint64_t nV[16];
		for ( int iWord = 0; iWord < 8; ++iWord ) {
			nV[iWord] = pState[iWord];
			nV[8 + iWord] = IV[iWord];
		}
		nV[12] ^= nCounter;
		nV[13] ^= 0; // Counter high word; inputs below 2^64 bytes.
		if ( bIsLast ) {
			nV[14] = ~nV[14];
		}

		for ( int iRound = 0; iRound < 12; ++iRound ) {
			const uint8_t *pS = SIGMA[iRound];
			g( nV, 0, 4, 8, 12, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[0] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[1] * 8 ) );
			g( nV, 1, 5, 9, 13, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[2] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[3] * 8 ) );
			g( nV, 2, 6, 10, 14, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[4] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[5] * 8 ) );
			g( nV, 3, 7, 11, 15, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[6] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[7] * 8 ) );
			g( nV, 0, 5, 10, 15, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[8] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[9] * 8 ) );
			g( nV, 1, 6, 11, 12, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[10] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[11] * 8 ) );
			g( nV, 2, 7, 8, 13, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[12] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[13] * 8 ) );
			g( nV, 3, 4, 9, 14, SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[14] * 8 ), SIRMemoryOps::readLittle<uint64_t>( pBlock + pS[15] * 8 ) );
		}

		for ( int iWord = 0; iWord < 8; ++iWord ) {
			pState[iWord] ^= nV[iWord] ^ nV[8 + iWord];
		}
	}

	static void blake2b( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest, size_t nDigestLength ) noexcept
	{
		SIR_ASSERT( nDigestLength >= 1 && nDigestLength <= 64 );

		uint64_t nState[8];
		memcpy( nState, IV, sizeof( nState ) );
		// Parameter block: digest length, key length 0, fanout 1, depth 1.
		nState[0] ^= UINT64_C( 0x01010000 ) | static_cast<uint64_t>( nDigestLength );

		uint8_t nBlock[BLOCK_SIZE];
		memset( nBlock, 0, sizeof( nBlock ) );

		if ( nBytes > BLOCK_SIZE ) {
			size_t nOffset = 0;
			size_t nCounter = 0;
			while ( nBytes - nOffset > BLOCK_SIZE ) {
				compress( nState, pBytes + nOffset, nCounter, false );
				nCounter += BLOCK_SIZE;
				nOffset += BLOCK_SIZE;
			}
			memset( nBlock, 0, sizeof( nBlock ) );
			memcpy( nBlock, pBytes + nOffset, nBytes - nOffset );
			compress( nState, nBlock, nCounter + ( nBytes - nOffset ), true );
		} else {
			memset( nBlock, 0, sizeof( nBlock ) );
			if ( nBytes > 0 ) {
				memcpy( nBlock, pBytes, nBytes );
			}
			compress( nState, nBlock, nBytes, true );
		}

		for ( size_t iWord = 0; iWord < nDigestLength / 8; ++iWord ) {
			SIRMemoryOps::writeLittle<uint64_t>( pDigest + iWord * 8, nState[iWord] );
		}
		const size_t nWholeWords = ( nDigestLength / 8 ) * 8;
		if ( nDigestLength > nWholeWords ) {
			uint8_t nWordBytes[8];
			SIRMemoryOps::writeLittle<uint64_t>( nWordBytes, nState[nDigestLength / 8] );
			memcpy( pDigest + nWholeWords, nWordBytes, nDigestLength - nWholeWords );
		}
	}
};

// BLAKE2b-512 policy. hashBytes returns the first 8 digest bytes
// little-endian; hashOneShotDigest exposes the full digest with a
// caller-chosen length (1..64).
class SIRBLAKE2b final : public SIRConstHash<SIRBLAKE2b>
{
public:
	explicit constexpr SIRBLAKE2b() noexcept = default;
	explicit constexpr SIRBLAKE2b( const SIRBLAKE2b& ) noexcept = default;
	explicit constexpr SIRBLAKE2b( SIRBLAKE2b&& ) noexcept = default;
	~SIRBLAKE2b() noexcept = default;
	SIRBLAKE2b& operator=( const SIRBLAKE2b& ) noexcept = default;
	SIRBLAKE2b& operator=( SIRBLAKE2b&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;
	static constexpr size_t DIGEST_SIZE = 64;

	static void hashOneShotDigest( uint8_t *pDigest, size_t nDigestLength, const uint8_t *pBytes, size_t nBytes ) noexcept
	{
		SIR_ASSERT( pDigest != nullptr );
		SIRBLAKE2Detail::blake2b( pBytes, nBytes, pDigest, nDigestLength );
	}

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		( void )nSeed;
		uint8_t nDigest[DIGEST_SIZE];
		hashOneShotDigest( nDigest, DIGEST_SIZE, pBytes, nBytes );
		return SIRMemoryOps::readLittle<uint64_t>( nDigest );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRBLAKE2bRuntime final : public SIRRuntimeHashAdapter<SIRBLAKE2b>
{
public:
	explicit SIRBLAKE2bRuntime( void ) noexcept = default;
};

#endif // __SIR_BLAKE2_H__
