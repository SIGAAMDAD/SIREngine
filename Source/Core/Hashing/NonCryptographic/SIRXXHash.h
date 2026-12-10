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

#ifndef __SIR_XX_HASH_H__
#define __SIR_XX_HASH_H__

#include <Core/Algorithms/SIRArithmeticOps.h>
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

// xxHash v0.8 scalar implementations: XXH32, XXH64 and XXH3 (64/128-bit).
// Bit-exact with the reference; results are little-endian defined.
class SIRXXHashDetail final
{
public:
	static constexpr uint32_t PRIME32_1 = UINT32_C( 0x9E3779B1 );
	static constexpr uint32_t PRIME32_2 = UINT32_C( 0x85EBCA77 );
	static constexpr uint32_t PRIME32_3 = UINT32_C( 0xC2B2AE3D );
	static constexpr uint32_t PRIME32_4 = UINT32_C( 0x27D4EB2F );
	static constexpr uint32_t PRIME32_5 = UINT32_C( 0x165667B1 );

	static constexpr uint64_t PRIME64_1 = UINT64_C( 0x9E3779B185EBCA87 );
	static constexpr uint64_t PRIME64_2 = UINT64_C( 0xC2B2AE3D27D4EB4F );
	static constexpr uint64_t PRIME64_3 = UINT64_C( 0x165667B19E3779F9 );
	static constexpr uint64_t PRIME64_4 = UINT64_C( 0x85EBCA77C2B2AE63 );
	static constexpr uint64_t PRIME64_5 = UINT64_C( 0x27D4EB2F165667C5 );

	static constexpr uint64_t PRIME_MX1 = UINT64_C( 0x165667919E3779F9 );
	static constexpr uint64_t PRIME_MX2 = UINT64_C( 0x9FB21C651E98DF25 );

	static constexpr size_t MIDSIZE_MAX = 240;
	static constexpr size_t SECRET_SIZE_MIN = 136;
	static constexpr size_t SECRET_DEFAULT_SIZE = 192;
	static constexpr size_t STRIPE_LEN = 64;
	static constexpr size_t ACC_NB = STRIPE_LEN / sizeof( uint64_t );
	static constexpr size_t SECRET_CONSUME_RATE = 8;
	static constexpr size_t SECRET_LASTACC_START = 7;
	static constexpr size_t SECRET_MERGEACCS_START = 11;
	static constexpr size_t MIDSIZE_STARTOFFSET = 3;
	static constexpr size_t MIDSIZE_LASTOFFSET = 17;

	static uint32_t round32( uint32_t nAcc, uint32_t nInput ) noexcept
	{
		nAcc += nInput * PRIME32_2;
		nAcc = SIRBitOps::rotl32( nAcc, 13 );
		nAcc *= PRIME32_1;
		return nAcc;
	}

	static uint32_t avalanche32( uint32_t nHash ) noexcept
	{
		nHash ^= nHash >> 15;
		nHash *= PRIME32_2;
		nHash ^= nHash >> 13;
		nHash *= PRIME32_3;
		nHash ^= nHash >> 16;
		return nHash;
	}

	static uint64_t round64( uint64_t nAcc, uint64_t nInput ) noexcept
	{
		nAcc += nInput * PRIME64_2;
		nAcc = SIRBitOps::rotl64( nAcc, 31 );
		nAcc *= PRIME64_1;
		return nAcc;
	}

	static uint64_t mergeRound64( uint64_t nAcc, uint64_t nValue ) noexcept
	{
		nValue = round64( 0, nValue );
		nAcc ^= nValue;
		nAcc = nAcc * PRIME64_1 + PRIME64_4;
		return nAcc;
	}

	static uint64_t avalanche64( uint64_t nHash ) noexcept
	{
		nHash ^= nHash >> 33;
		nHash *= PRIME64_2;
		nHash ^= nHash >> 29;
		nHash *= PRIME64_3;
		nHash ^= nHash >> 32;
		return nHash;
	}

	struct SIRSAcc32
	{
		uint32_t n[4];
	};

	static void initAccs32( SIRSAcc32 *pAcc, uint32_t nSeed ) noexcept
	{
		pAcc->n[0] = nSeed + PRIME32_1 + PRIME32_2;
		pAcc->n[1] = nSeed + PRIME32_2;
		pAcc->n[2] = nSeed + 0;
		pAcc->n[3] = nSeed - PRIME32_1;
	}

	static const uint8_t *consumeLong32( SIRSAcc32 *pAcc, const uint8_t *pInput, size_t nLen ) noexcept
	{
		const uint8_t *pEnd = pInput + nLen;
		const uint8_t *pLimit = pEnd - 15;
		uint32_t n0 = pAcc->n[0];
		uint32_t n1 = pAcc->n[1];
		uint32_t n2 = pAcc->n[2];
		uint32_t n3 = pAcc->n[3];
		do {
			n0 = round32( n0, SIRMemoryOps::readLittle<uint32_t>( pInput ) );
			pInput += 4;
			n1 = round32( n1, SIRMemoryOps::readLittle<uint32_t>( pInput ) );
			pInput += 4;
			n2 = round32( n2, SIRMemoryOps::readLittle<uint32_t>( pInput ) );
			pInput += 4;
			n3 = round32( n3, SIRMemoryOps::readLittle<uint32_t>( pInput ) );
			pInput += 4;
		} while ( pInput < pLimit );
		pAcc->n[0] = n0;
		pAcc->n[1] = n1;
		pAcc->n[2] = n2;
		pAcc->n[3] = n3;
		return pInput;
	}

	static uint32_t mergeAccs32( const SIRSAcc32 *pAcc ) noexcept
	{
		return SIRBitOps::rotl32( pAcc->n[0], 1 ) + SIRBitOps::rotl32( pAcc->n[1], 7 ) + SIRBitOps::rotl32( pAcc->n[2], 12 ) +
			   SIRBitOps::rotl32( pAcc->n[3], 18 );
	}

	static uint32_t finalize32( uint32_t nHash, const uint8_t *pTail, size_t nLen ) noexcept
	{
		nLen &= 15;
		while ( nLen >= 4 ) {
			nHash += SIRMemoryOps::readLittle<uint32_t>( pTail ) * PRIME32_3;
			pTail += 4;
			nHash = SIRBitOps::rotl32( nHash, 17 ) * PRIME32_4;
			nLen -= 4;
		}
		while ( nLen > 0 ) {
			nHash += ( *pTail++ ) * PRIME32_5;
			nHash = SIRBitOps::rotl32( nHash, 11 ) * PRIME32_1;
			--nLen;
		}
		return avalanche32( nHash );
	}

	struct SIRSAcc64
	{
		uint64_t n[4];
	};

	static void initAccs64( SIRSAcc64 *pAcc, uint64_t nSeed ) noexcept
	{
		pAcc->n[0] = nSeed + PRIME64_1 + PRIME64_2;
		pAcc->n[1] = nSeed + PRIME64_2;
		pAcc->n[2] = nSeed + 0;
		pAcc->n[3] = nSeed - PRIME64_1;
	}

	static const uint8_t *consumeLong64( SIRSAcc64 *pAcc, const uint8_t *pInput, size_t nLen ) noexcept
	{
		const uint8_t *pEnd = pInput + nLen;
		const uint8_t *pLimit = pEnd - 31;
		uint64_t n0 = pAcc->n[0];
		uint64_t n1 = pAcc->n[1];
		uint64_t n2 = pAcc->n[2];
		uint64_t n3 = pAcc->n[3];
		do {
			n0 = round64( n0, SIRMemoryOps::readLittle<uint64_t>( pInput ) );
			pInput += 8;
			n1 = round64( n1, SIRMemoryOps::readLittle<uint64_t>( pInput ) );
			pInput += 8;
			n2 = round64( n2, SIRMemoryOps::readLittle<uint64_t>( pInput ) );
			pInput += 8;
			n3 = round64( n3, SIRMemoryOps::readLittle<uint64_t>( pInput ) );
			pInput += 8;
		} while ( pInput < pLimit );
		pAcc->n[0] = n0;
		pAcc->n[1] = n1;
		pAcc->n[2] = n2;
		pAcc->n[3] = n3;
		return pInput;
	}

	static uint64_t mergeAccs64( const SIRSAcc64 *pAcc ) noexcept
	{
		uint64_t nHash =
			SIRBitOps::rotl64( pAcc->n[0], 1 ) + SIRBitOps::rotl64( pAcc->n[1], 7 ) + SIRBitOps::rotl64( pAcc->n[2], 12 ) + SIRBitOps::rotl64( pAcc->n[3], 18 );
		nHash = mergeRound64( nHash, pAcc->n[0] );
		nHash = mergeRound64( nHash, pAcc->n[1] );
		nHash = mergeRound64( nHash, pAcc->n[2] );
		nHash = mergeRound64( nHash, pAcc->n[3] );
		return nHash;
	}

	static uint64_t finalize64( uint64_t nHash, const uint8_t *pTail, size_t nLen ) noexcept
	{
		nLen &= 31;
		while ( nLen >= 8 ) {
			const uint64_t nKey = round64( 0, SIRMemoryOps::readLittle<uint64_t>( pTail ) );
			pTail += 8;
			nHash ^= nKey;
			nHash = SIRBitOps::rotl64( nHash, 27 ) * PRIME64_1 + PRIME64_4;
			nLen -= 8;
		}
		if ( nLen >= 4 ) {
			nHash ^= static_cast<uint64_t>( SIRMemoryOps::readLittle<uint32_t>( pTail ) ) * PRIME64_1;
			pTail += 4;
			nHash = SIRBitOps::rotl64( nHash, 23 ) * PRIME64_2 + PRIME64_3;
			nLen -= 4;
		}
		while ( nLen > 0 ) {
			nHash ^= ( *pTail++ ) * PRIME64_5;
			nHash = SIRBitOps::rotl64( nHash, 11 ) * PRIME64_1;
			--nLen;
		}
		return avalanche64( nHash );
	}

	// XXH3 default secret (192 bytes, 64-byte aligned semantics preserved).
	static constexpr uint8_t KSECRET[SECRET_DEFAULT_SIZE] = {
		0xb8,
		0xfe,
		0x6c,
		0x39,
		0x23,
		0xa4,
		0x4b,
		0xbe,
		0x7c,
		0x01,
		0x81,
		0x2c,
		0xf7,
		0x21,
		0xad,
		0x1c,
		0xde,
		0xd4,
		0x6d,
		0xe9,
		0x83,
		0x90,
		0x97,
		0xdb,
		0x72,
		0x40,
		0xa4,
		0xa4,
		0xb7,
		0xb3,
		0x67,
		0x1f,
		0xcb,
		0x79,
		0xe6,
		0x4e,
		0xcc,
		0xc0,
		0xe5,
		0x78,
		0x82,
		0x5a,
		0xd0,
		0x7d,
		0xcc,
		0xff,
		0x72,
		0x21,
		0xb8,
		0x08,
		0x46,
		0x74,
		0xf7,
		0x43,
		0x24,
		0x8e,
		0xe0,
		0x35,
		0x90,
		0xe6,
		0x81,
		0x3a,
		0x26,
		0x4c,
		0x3c,
		0x28,
		0x52,
		0xbb,
		0x91,
		0xc3,
		0x00,
		0xcb,
		0x88,
		0xd0,
		0x65,
		0x8b,
		0x1b,
		0x53,
		0x2e,
		0xa3,
		0x71,
		0x64,
		0x48,
		0x97,
		0xa2,
		0x0d,
		0xf9,
		0x4e,
		0x38,
		0x19,
		0xef,
		0x46,
		0xa9,
		0xde,
		0xac,
		0xd8,
		0xa8,
		0xfa,
		0x76,
		0x3f,
		0xe3,
		0x9c,
		0x34,
		0x3f,
		0xf9,
		0xdc,
		0xbb,
		0xc7,
		0xc7,
		0x0b,
		0x4f,
		0x1d,
		0x8a,
		0x51,
		0xe0,
		0x4b,
		0xcd,
		0xb4,
		0x59,
		0x31,
		0xc8,
		0x9f,
		0x7e,
		0xc9,
		0xd9,
		0x78,
		0x73,
		0x64,
		0xea,
		0xc5,
		0xac,
		0x83,
		0x34,
		0xd3,
		0xeb,
		0xc3,
		0xc5,
		0x81,
		0xa0,
		0xff,
		0xfa,
		0x13,
		0x63,
		0xeb,
		0x17,
		0x0d,
		0xdd,
		0x51,
		0xb7,
		0xf0,
		0xda,
		0x49,
		0xd3,
		0x16,
		0x55,
		0x26,
		0x29,
		0xd4,
		0x68,
		0x9e,
		0x2b,
		0x16,
		0xbe,
		0x58,
		0x7d,
		0x47,
		0xa1,
		0xfc,
		0x8f,
		0xf8,
		0xb8,
		0xd1,
		0x7a,
		0xd0,
		0x31,
		0xce,
		0x45,
		0xcb,
		0x3a,
		0x8f,
		0x95,
		0x16,
		0x04,
		0x28,
		0xaf,
		0xd7,
		0xfb,
		0xca,
		0xbb,
		0x4b,
		0x40,
		0x7e,
	};

	static void initCustomSecret( uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		constexpr int nRounds = static_cast<int>( SECRET_DEFAULT_SIZE / 16 );
		for ( int iRound = 0; iRound < nRounds; ++iRound ) {
			const uint64_t nLo = SIRMemoryOps::readLittle<uint64_t>( KSECRET + 16 * iRound ) + nSeed;
			const uint64_t nHi = SIRMemoryOps::readLittle<uint64_t>( KSECRET + 16 * iRound + 8 ) - nSeed;
			SIRMemoryOps::writeLittle<uint64_t>( pSecret + 16 * iRound, nLo );
			SIRMemoryOps::writeLittle<uint64_t>( pSecret + 16 * iRound + 8, nHi );
		}
	}

	static uint64_t mult32to64( uint64_t nLhs, uint64_t nRhs ) noexcept
	{
		return ( nLhs & 0xFFFFFFFFULL ) * ( nRhs & 0xFFFFFFFFULL );
	}

	static uint64_t mult32to64Add64( uint64_t nLhs, uint64_t nRhs, uint64_t nAcc ) noexcept
	{
		return mult32to64( nLhs, nRhs ) + nAcc;
	}

	static uint64_t xorshift64( uint64_t nValue, int nShift ) noexcept
	{
		return nValue ^ ( nValue >> nShift );
	}

	static uint64_t avalanche3( uint64_t nHash ) noexcept
	{
		nHash = xorshift64( nHash, 37 );
		nHash *= PRIME_MX1;
		nHash = xorshift64( nHash, 32 );
		return nHash;
	}

	static uint64_t rrmxmx( uint64_t nHash, uint64_t nLen ) noexcept
	{
		nHash ^= SIRBitOps::rotl64( nHash, 49 ) ^ SIRBitOps::rotl64( nHash, 24 );
		nHash *= PRIME_MX2;
		nHash ^= ( nHash >> 35 ) + nLen;
		nHash *= PRIME_MX2;
		return xorshift64( nHash, 28 );
	}

	static uint64_t mix16B( const uint8_t *pInput, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		const uint64_t nInputLo = SIRMemoryOps::readLittle<uint64_t>( pInput );
		const uint64_t nInputHi = SIRMemoryOps::readLittle<uint64_t>( pInput + 8 );
		return SIRArithmeticOps::mul64x64Fold(
			nInputLo ^ ( SIRMemoryOps::readLittle<uint64_t>( pSecret ) + nSeed ), nInputHi ^ ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 8 ) - nSeed )
		);
	}

	static void scalarRound( uint64_t *pAcc, const uint8_t *pInput, const uint8_t *pSecret, size_t iLane ) noexcept
	{
		const uint64_t nDataValue = SIRMemoryOps::readLittle<uint64_t>( pInput + iLane * 8 );
		const uint64_t nDataKey = nDataValue ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + iLane * 8 );
		pAcc[iLane ^ 1] += nDataValue;
		pAcc[iLane] = mult32to64Add64( nDataKey, nDataKey >> 32, pAcc[iLane] );
	}

	static void accumulate512( uint64_t *pAcc, const uint8_t *pInput, const uint8_t *pSecret ) noexcept
	{
		for ( size_t iLane = 0; iLane < ACC_NB; ++iLane ) {
			scalarRound( pAcc, pInput, pSecret, iLane );
		}
	}

	static void scrambleAcc( uint64_t *pAcc, const uint8_t *pSecret ) noexcept
	{
		for ( size_t iLane = 0; iLane < ACC_NB; ++iLane ) {
			uint64_t nAcc64 = pAcc[iLane];
			nAcc64 = xorshift64( nAcc64, 47 );
			nAcc64 ^= SIRMemoryOps::readLittle<uint64_t>( pSecret + iLane * 8 );
			nAcc64 *= PRIME32_1;
			pAcc[iLane] = nAcc64;
		}
	}

	static uint64_t mix2Accs( const uint64_t *pAcc, const uint8_t *pSecret ) noexcept
	{
		return SIRArithmeticOps::mul64x64Fold(
			pAcc[0] ^ SIRMemoryOps::readLittle<uint64_t>( pSecret ), pAcc[1] ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 8 )
		);
	}

	static uint64_t mergeAccs3( const uint64_t *pAcc, const uint8_t *pSecret, uint64_t nStart ) noexcept
	{
		uint64_t nResult = nStart;
		for ( size_t iPair = 0; iPair < 4; ++iPair ) {
			nResult += mix2Accs( pAcc + 2 * iPair, pSecret + 16 * iPair );
		}
		return avalanche3( nResult );
	}

	static void hashLongInternalLoop( uint64_t *pAcc, const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, size_t nSecretSize ) noexcept
	{
		const size_t nStripesPerBlock = ( nSecretSize - STRIPE_LEN ) / SECRET_CONSUME_RATE;
		const size_t nBlockLen = STRIPE_LEN * nStripesPerBlock;
		const size_t nBlocks = ( nLen - 1 ) / nBlockLen;

		for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
			const uint8_t *pBlockInput = pInput + iBlock * nBlockLen;
			for ( size_t iStripe = 0; iStripe < nStripesPerBlock; ++iStripe ) {
				accumulate512( pAcc, pBlockInput + iStripe * STRIPE_LEN, pSecret );
			}
			scrambleAcc( pAcc, pSecret + nSecretSize - STRIPE_LEN );
		}

		const size_t nStripes = ( ( nLen - 1 ) - ( nBlockLen * nBlocks ) ) / STRIPE_LEN;
		const uint8_t *pBlockInput = pInput + nBlocks * nBlockLen;
		for ( size_t iStripe = 0; iStripe < nStripes; ++iStripe ) {
			accumulate512( pAcc, pBlockInput + iStripe * STRIPE_LEN, pSecret );
		}

		accumulate512( pAcc, pInput + nLen - STRIPE_LEN, pSecret + nSecretSize - STRIPE_LEN - SECRET_LASTACC_START );
	}

	static uint64_t finalizeLong64( const uint64_t *pAcc, const uint8_t *pSecret, uint64_t nLen ) noexcept
	{
		return mergeAccs3( pAcc, pSecret + SECRET_MERGEACCS_START, nLen * PRIME64_1 );
	}

	static uint64_t len1to3_64b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		const uint8_t nC1 = pInput[0];
		const uint8_t nC2 = pInput[nLen >> 1];
		const uint8_t nC3 = pInput[nLen - 1];
		const uint32_t nCombined = ( static_cast<uint32_t>( nC1 ) << 16 ) | ( static_cast<uint32_t>( nC2 ) << 24 ) | ( static_cast<uint32_t>( nC3 ) << 0 ) |
								   ( static_cast<uint32_t>( nLen ) << 8 );
		const uint64_t nBitflip = ( SIRMemoryOps::readLittle<uint32_t>( pSecret ) ^ SIRMemoryOps::readLittle<uint32_t>( pSecret + 4 ) ) + nSeed;
		const uint64_t nKeyed = static_cast<uint64_t>( nCombined ) ^ nBitflip;
		return avalanche64( nKeyed );
	}

	static uint64_t len4to8_64b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		nSeed ^= static_cast<uint64_t>( SIRBitOps::bswap32( static_cast<uint32_t>( nSeed ) ) ) << 32;
		const uint32_t nInput1 = SIRMemoryOps::readLittle<uint32_t>( pInput );
		const uint32_t nInput2 = SIRMemoryOps::readLittle<uint32_t>( pInput + nLen - 4 );
		const uint64_t nBitflip = ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 8 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 16 ) ) - nSeed;
		const uint64_t nInput64 = nInput2 + ( static_cast<uint64_t>( nInput1 ) << 32 );
		const uint64_t nKeyed = nInput64 ^ nBitflip;
		return rrmxmx( nKeyed, nLen );
	}

	static uint64_t len9to16_64b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		const uint64_t nBitflip1 = ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 24 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 32 ) ) + nSeed;
		const uint64_t nBitflip2 = ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 40 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 48 ) ) - nSeed;
		const uint64_t nInputLo = SIRMemoryOps::readLittle<uint64_t>( pInput ) ^ nBitflip1;
		const uint64_t nInputHi = SIRMemoryOps::readLittle<uint64_t>( pInput + nLen - 8 ) ^ nBitflip2;
		const uint64_t nAcc = nLen + SIRBitOps::bswap64( nInputLo ) + nInputHi + SIRArithmeticOps::mul64x64Fold( nInputLo, nInputHi );
		return avalanche3( nAcc );
	}

	static uint64_t len0to16_64b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		if ( nLen > 8 ) {
			return len9to16_64b( pInput, nLen, pSecret, nSeed );
		}
		if ( nLen >= 4 ) {
			return len4to8_64b( pInput, nLen, pSecret, nSeed );
		}
		if ( nLen ) {
			return len1to3_64b( pInput, nLen, pSecret, nSeed );
		}
		return avalanche64( nSeed ^ ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 56 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 64 ) ) );
	}

	static uint64_t len17to128_64b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		uint64_t nAcc = nLen * PRIME64_1;
		if ( nLen > 32 ) {
			if ( nLen > 64 ) {
				if ( nLen > 96 ) {
					nAcc += mix16B( pInput + 48, pSecret + 96, nSeed );
					nAcc += mix16B( pInput + nLen - 64, pSecret + 112, nSeed );
				}
				nAcc += mix16B( pInput + 32, pSecret + 64, nSeed );
				nAcc += mix16B( pInput + nLen - 48, pSecret + 80, nSeed );
			}
			nAcc += mix16B( pInput + 16, pSecret + 32, nSeed );
			nAcc += mix16B( pInput + nLen - 32, pSecret + 48, nSeed );
		}
		nAcc += mix16B( pInput + 0, pSecret + 0, nSeed );
		nAcc += mix16B( pInput + nLen - 16, pSecret + 16, nSeed );
		return avalanche3( nAcc );
	}

	static uint64_t len129to240_64b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		uint64_t nAcc = nLen * PRIME64_1;
		const size_t nRounds = nLen / 16;
		for ( size_t iRound = 0; iRound < 8; ++iRound ) {
			nAcc += mix16B( pInput + ( 16 * iRound ), pSecret + ( 16 * iRound ), nSeed );
		}
		uint64_t nAccEnd = mix16B( pInput + nLen - 16, pSecret + SECRET_SIZE_MIN - MIDSIZE_LASTOFFSET, nSeed );
		nAcc = avalanche3( nAcc );
		for ( size_t iRound = 8; iRound < nRounds; ++iRound ) {
			nAccEnd += mix16B( pInput + ( 16 * iRound ), pSecret + ( 16 * ( iRound - 8 ) ) + MIDSIZE_STARTOFFSET, nSeed );
		}
		return avalanche3( nAcc + nAccEnd );
	}

	static uint64_t hashLong64b( const void *pInput, size_t nLen, const uint8_t *pSecret, size_t nSecretSize ) noexcept
	{
		uint64_t nAcc[ACC_NB] = { PRIME32_3, PRIME64_1, PRIME64_2, PRIME64_3, PRIME64_4, PRIME32_2, PRIME64_5, PRIME32_1 };
		hashLongInternalLoop( nAcc, static_cast<const uint8_t *>( pInput ), nLen, pSecret, nSecretSize );
		return finalizeLong64( nAcc, pSecret, static_cast<uint64_t>( nLen ) );
	}

	static uint64_t xxh3_64( const void *pInput, size_t nLen, uint64_t nSeed ) noexcept
	{
		if ( nLen <= 16 ) {
			return len0to16_64b( static_cast<const uint8_t *>( pInput ), nLen, KSECRET, nSeed );
		}
		if ( nLen <= 128 ) {
			return len17to128_64b( static_cast<const uint8_t *>( pInput ), nLen, KSECRET, nSeed );
		}
		if ( nLen <= MIDSIZE_MAX ) {
			return len129to240_64b( static_cast<const uint8_t *>( pInput ), nLen, KSECRET, nSeed );
		}
		if ( nSeed == 0 ) {
			return hashLong64b( pInput, nLen, KSECRET, sizeof( KSECRET ) );
		}
		uint8_t nSecret[SECRET_DEFAULT_SIZE];
		initCustomSecret( nSecret, nSeed );
		return hashLong64b( pInput, nLen, nSecret, sizeof( nSecret ) );
	}

	struct SIRSHash128
	{
		uint64_t nLow;
		uint64_t nHigh;
	};

	static SIRSHash128 mult64to128( uint64_t nLhs, uint64_t nRhs ) noexcept
	{
		SIRSHash128 Result;
		SIRArithmeticOps::mul64x64( nLhs, nRhs, &Result.nLow, &Result.nHigh );
		return Result;
	}

	static SIRSHash128 len1to3_128b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		const uint8_t nC1 = pInput[0];
		const uint8_t nC2 = pInput[nLen >> 1];
		const uint8_t nC3 = pInput[nLen - 1];
		const uint32_t nCombinedLo = ( static_cast<uint32_t>( nC1 ) << 16 ) | ( static_cast<uint32_t>( nC2 ) << 24 ) | ( static_cast<uint32_t>( nC3 ) << 0 ) |
									 ( static_cast<uint32_t>( nLen ) << 8 );
		const uint32_t nCombinedHi = SIRBitOps::rotl32( SIRBitOps::bswap32( nCombinedLo ), 13 );
		const uint64_t nBitflipLo = ( SIRMemoryOps::readLittle<uint32_t>( pSecret ) ^ SIRMemoryOps::readLittle<uint32_t>( pSecret + 4 ) ) + nSeed;
		const uint64_t nBitflipHi = ( SIRMemoryOps::readLittle<uint32_t>( pSecret + 8 ) ^ SIRMemoryOps::readLittle<uint32_t>( pSecret + 12 ) ) - nSeed;
		const uint64_t nKeyedLo = static_cast<uint64_t>( nCombinedLo ) ^ nBitflipLo;
		const uint64_t nKeyedHi = static_cast<uint64_t>( nCombinedHi ) ^ nBitflipHi;
		SIRSHash128 Result;
		Result.nLow = avalanche64( nKeyedLo );
		Result.nHigh = avalanche64( nKeyedHi );
		return Result;
	}

	static SIRSHash128 len4to8_128b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		nSeed ^= static_cast<uint64_t>( SIRBitOps::bswap32( static_cast<uint32_t>( nSeed ) ) ) << 32;
		const uint32_t nInputLo = SIRMemoryOps::readLittle<uint32_t>( pInput );
		const uint32_t nInputHi = SIRMemoryOps::readLittle<uint32_t>( pInput + nLen - 4 );
		const uint64_t nInput64 = nInputLo + ( static_cast<uint64_t>( nInputHi ) << 32 );
		const uint64_t nBitflip = ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 16 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 24 ) ) + nSeed;
		const uint64_t nKeyed = nInput64 ^ nBitflip;

		SIRSHash128 nM128 = mult64to128( nKeyed, PRIME64_1 + ( nLen << 2 ) );
		nM128.nHigh += ( nM128.nLow << 1 );
		nM128.nLow ^= ( nM128.nHigh >> 3 );

		nM128.nLow = xorshift64( nM128.nLow, 35 );
		nM128.nLow *= PRIME_MX2;
		nM128.nLow = xorshift64( nM128.nLow, 28 );
		nM128.nHigh = avalanche3( nM128.nHigh );
		return nM128;
	}

	static SIRSHash128 len9to16_128b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		const uint64_t nBitflipLo = ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 32 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 40 ) ) - nSeed;
		const uint64_t nBitflipHi = ( SIRMemoryOps::readLittle<uint64_t>( pSecret + 48 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 56 ) ) + nSeed;
		const uint64_t nInputLo = SIRMemoryOps::readLittle<uint64_t>( pInput );
		uint64_t nInputHi = SIRMemoryOps::readLittle<uint64_t>( pInput + nLen - 8 );
		SIRSHash128 nM128 = mult64to128( nInputLo ^ nInputHi ^ nBitflipLo, PRIME64_1 );
		nM128.nLow += static_cast<uint64_t>( nLen - 1 ) << 54;
		nInputHi ^= nBitflipHi;
		nM128.nHigh += nInputHi + mult32to64( static_cast<uint32_t>( nInputHi ), PRIME32_2 - 1 );
		nM128.nLow ^= SIRBitOps::bswap64( nM128.nHigh );

		SIRSHash128 nH128 = mult64to128( nM128.nLow, PRIME64_2 );
		nH128.nHigh += nM128.nHigh * PRIME64_2;
		nH128.nLow = avalanche3( nH128.nLow );
		nH128.nHigh = avalanche3( nH128.nHigh );
		return nH128;
	}

	static SIRSHash128 len0to16_128b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		if ( nLen > 8 ) {
			return len9to16_128b( pInput, nLen, pSecret, nSeed );
		}
		if ( nLen >= 4 ) {
			return len4to8_128b( pInput, nLen, pSecret, nSeed );
		}
		if ( nLen ) {
			return len1to3_128b( pInput, nLen, pSecret, nSeed );
		}
		const uint64_t nBitflipLo = SIRMemoryOps::readLittle<uint64_t>( pSecret + 64 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 72 );
		const uint64_t nBitflipHi = SIRMemoryOps::readLittle<uint64_t>( pSecret + 80 ) ^ SIRMemoryOps::readLittle<uint64_t>( pSecret + 88 );
		SIRSHash128 Result;
		Result.nLow = avalanche64( nSeed ^ nBitflipLo );
		Result.nHigh = avalanche64( nSeed ^ nBitflipHi );
		return Result;
	}

	static SIRSHash128 mix32B( SIRSHash128 nAcc, const uint8_t *pInput1, const uint8_t *pInput2, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		nAcc.nLow += mix16B( pInput1, pSecret + 0, nSeed );
		nAcc.nLow ^= SIRMemoryOps::readLittle<uint64_t>( pInput2 ) + SIRMemoryOps::readLittle<uint64_t>( pInput2 + 8 );
		nAcc.nHigh += mix16B( pInput2, pSecret + 16, nSeed );
		nAcc.nHigh ^= SIRMemoryOps::readLittle<uint64_t>( pInput1 ) + SIRMemoryOps::readLittle<uint64_t>( pInput1 + 8 );
		return nAcc;
	}

	static SIRSHash128 len17to128_128b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		SIRSHash128 nAcc;
		nAcc.nLow = nLen * PRIME64_1;
		nAcc.nHigh = 0;
		if ( nLen > 32 ) {
			if ( nLen > 64 ) {
				if ( nLen > 96 ) {
					nAcc = mix32B( nAcc, pInput + 48, pInput + nLen - 64, pSecret + 96, nSeed );
				}
				nAcc = mix32B( nAcc, pInput + 32, pInput + nLen - 48, pSecret + 64, nSeed );
			}
			nAcc = mix32B( nAcc, pInput + 16, pInput + nLen - 32, pSecret + 32, nSeed );
		}
		nAcc = mix32B( nAcc, pInput, pInput + nLen - 16, pSecret, nSeed );

		SIRSHash128 nH128;
		nH128.nLow = nAcc.nLow + nAcc.nHigh;
		nH128.nHigh = ( nAcc.nLow * PRIME64_1 ) + ( nAcc.nHigh * PRIME64_4 ) + ( ( nLen - nSeed ) * PRIME64_2 );
		nH128.nLow = avalanche3( nH128.nLow );
		nH128.nHigh = static_cast<uint64_t>( 0 ) - avalanche3( nH128.nHigh );
		return nH128;
	}

	static SIRSHash128 len129to240_128b( const uint8_t *pInput, size_t nLen, const uint8_t *pSecret, uint64_t nSeed ) noexcept
	{
		SIRSHash128 nAcc;
		nAcc.nLow = nLen * PRIME64_1;
		nAcc.nHigh = 0;
		for ( size_t iOffset = 32; iOffset < 160; iOffset += 32 ) {
			nAcc = mix32B( nAcc, pInput + iOffset - 32, pInput + iOffset - 16, pSecret + iOffset - 32, nSeed );
		}
		nAcc.nLow = avalanche3( nAcc.nLow );
		nAcc.nHigh = avalanche3( nAcc.nHigh );
		for ( size_t iOffset = 160; iOffset <= nLen; iOffset += 32 ) {
			nAcc = mix32B( nAcc, pInput + iOffset - 32, pInput + iOffset - 16, pSecret + MIDSIZE_STARTOFFSET + iOffset - 160, nSeed );
		}
		nAcc = mix32B( nAcc, pInput + nLen - 16, pInput + nLen - 32, pSecret + SECRET_SIZE_MIN - MIDSIZE_LASTOFFSET - 16, static_cast<uint64_t>( 0 ) - nSeed );

		SIRSHash128 nH128;
		nH128.nLow = nAcc.nLow + nAcc.nHigh;
		nH128.nHigh = ( nAcc.nLow * PRIME64_1 ) + ( nAcc.nHigh * PRIME64_4 ) + ( ( nLen - nSeed ) * PRIME64_2 );
		nH128.nLow = avalanche3( nH128.nLow );
		nH128.nHigh = static_cast<uint64_t>( 0 ) - avalanche3( nH128.nHigh );
		return nH128;
	}

	static SIRSHash128 finalizeLong128( const uint64_t *pAcc, const uint8_t *pSecret, size_t nSecretSize, uint64_t nLen ) noexcept
	{
		SIRSHash128 nH128;
		nH128.nLow = finalizeLong64( pAcc, pSecret, nLen );
		nH128.nHigh = mergeAccs3( pAcc, pSecret + nSecretSize - STRIPE_LEN - SECRET_MERGEACCS_START, ~( nLen * PRIME64_2 ) );
		return nH128;
	}

	static SIRSHash128 hashLong128b( const void *pInput, size_t nLen, const uint8_t *pSecret, size_t nSecretSize ) noexcept
	{
		uint64_t nAcc[ACC_NB] = { PRIME32_3, PRIME64_1, PRIME64_2, PRIME64_3, PRIME64_4, PRIME32_2, PRIME64_5, PRIME32_1 };
		hashLongInternalLoop( nAcc, static_cast<const uint8_t *>( pInput ), nLen, pSecret, nSecretSize );
		return finalizeLong128( nAcc, pSecret, nSecretSize, static_cast<uint64_t>( nLen ) );
	}

	static SIRSHash128 xxh3_128( const void *pInput, size_t nLen, uint64_t nSeed ) noexcept
	{
		if ( nLen <= 16 ) {
			return len0to16_128b( static_cast<const uint8_t *>( pInput ), nLen, KSECRET, nSeed );
		}
		if ( nLen <= 128 ) {
			return len17to128_128b( static_cast<const uint8_t *>( pInput ), nLen, KSECRET, nSeed );
		}
		if ( nLen <= MIDSIZE_MAX ) {
			return len129to240_128b( static_cast<const uint8_t *>( pInput ), nLen, KSECRET, nSeed );
		}
		if ( nSeed == 0 ) {
			return hashLong128b( pInput, nLen, KSECRET, sizeof( KSECRET ) );
		}
		uint8_t nSecret[SECRET_DEFAULT_SIZE];
		initCustomSecret( nSecret, nSeed );
		return hashLong128b( pInput, nLen, nSecret, sizeof( nSecret ) );
	}
};

// XXH32 one-shot policy.
class SIRXXHash32 final : public SIRConstHash<SIRXXHash32>
{
public:
	explicit constexpr SIRXXHash32() noexcept = default;
	explicit constexpr SIRXXHash32( const SIRXXHash32& ) noexcept = default;
	explicit constexpr SIRXXHash32( SIRXXHash32&& ) noexcept = default;
	~SIRXXHash32() noexcept = default;
	SIRXXHash32& operator=( const SIRXXHash32& ) noexcept = default;
	SIRXXHash32& operator=( SIRXXHash32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		uint32_t nHash;
		if ( nBytes >= 16 ) {
			SIRXXHashDetail::SIRSAcc32 Acc;
			SIRXXHashDetail::initAccs32( &Acc, nSeed );
			pBytes = SIRXXHashDetail::consumeLong32( &Acc, pBytes, nBytes );
			nHash = SIRXXHashDetail::mergeAccs32( &Acc );
		} else {
			nHash = nSeed + SIRXXHashDetail::PRIME32_5;
		}
		nHash += static_cast<uint32_t>( nBytes );
		return SIRXXHashDetail::finalize32( nHash, pBytes, nBytes & 15 );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// XXH64 one-shot policy.
class SIRXXHash64 final : public SIRConstHash<SIRXXHash64>
{
public:
	explicit constexpr SIRXXHash64() noexcept = default;
	explicit constexpr SIRXXHash64( const SIRXXHash64& ) noexcept = default;
	explicit constexpr SIRXXHash64( SIRXXHash64&& ) noexcept = default;
	~SIRXXHash64() noexcept = default;
	SIRXXHash64& operator=( const SIRXXHash64& ) noexcept = default;
	SIRXXHash64& operator=( SIRXXHash64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		uint64_t nHash;
		if ( nBytes >= 32 ) {
			SIRXXHashDetail::SIRSAcc64 Acc;
			SIRXXHashDetail::initAccs64( &Acc, nSeed );
			pBytes = SIRXXHashDetail::consumeLong64( &Acc, pBytes, nBytes );
			nHash = SIRXXHashDetail::mergeAccs64( &Acc );
		} else {
			nHash = nSeed + SIRXXHashDetail::PRIME64_5;
		}
		nHash += static_cast<uint64_t>( nBytes );
		return SIRXXHashDetail::finalize64( nHash, pBytes, nBytes );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// XXH3 64-bit one-shot policy.
class SIRXXH3_64 final : public SIRConstHash<SIRXXH3_64>
{
public:
	explicit constexpr SIRXXH3_64() noexcept = default;
	explicit constexpr SIRXXH3_64( const SIRXXH3_64& ) noexcept = default;
	explicit constexpr SIRXXH3_64( SIRXXH3_64&& ) noexcept = default;
	~SIRXXH3_64() noexcept = default;
	SIRXXH3_64& operator=( const SIRXXH3_64& ) noexcept = default;
	SIRXXH3_64& operator=( SIRXXH3_64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRXXHashDetail::xxh3_64( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// XXH3 128-bit one-shot policy; hashBytes returns the low 64 bits and
// hashOneShot128 exposes both halves.
class SIRXXH3_128 final : public SIRConstHash<SIRXXH3_128>
{
public:
	explicit constexpr SIRXXH3_128() noexcept = default;
	explicit constexpr SIRXXH3_128( const SIRXXH3_128& ) noexcept = default;
	explicit constexpr SIRXXH3_128( SIRXXH3_128&& ) noexcept = default;
	~SIRXXH3_128() noexcept = default;
	SIRXXH3_128& operator=( const SIRXXH3_128& ) noexcept = default;
	SIRXXH3_128& operator=( SIRXXH3_128&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static SIRXXHashDetail::SIRSHash128 hashOneShot128( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRXXHashDetail::xxh3_128( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		return hashOneShot128( pBytes, nBytes, nSeed ).nLow;
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// Runtime adapters.
class SIRXXHash32Runtime final : public SIRRuntimeHashAdapter<SIRXXHash32>
{
public:
	explicit SIRXXHash32Runtime( void ) noexcept = default;
};

class SIRXXHash64Runtime final : public SIRRuntimeHashAdapter<SIRXXHash64>
{
public:
	explicit SIRXXHash64Runtime( void ) noexcept = default;
};

class SIRXXH3_64Runtime final : public SIRRuntimeHashAdapter<SIRXXH3_64>
{
public:
	explicit SIRXXH3_64Runtime( void ) noexcept = default;
};

class SIRXXH3_128Runtime final : public SIRRuntimeHashAdapter<SIRXXH3_128>
{
public:
	explicit SIRXXH3_128Runtime( void ) noexcept = default;
};

#endif // __SIR_XX_HASH_H__
