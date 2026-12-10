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

#ifndef __SIR_SHA1_H__
#define __SIR_SHA1_H__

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

// FIPS 180-4 SHA-1 (legacy interoperability only; not collision resistant).
class SIRSHA1Detail final
{
public:
	static void compress( uint32_t *nState, const uint8_t *pBlockData ) noexcept
	{
		uint32_t nW[80];
		for ( int iWord = 0; iWord < 16; ++iWord ) {
			nW[iWord] = SIRMemoryOps::readBig<uint32_t>( pBlockData + iWord * 4 );
		}
		for ( int iWord = 16; iWord < 80; ++iWord ) {
			nW[iWord] = SIRBitOps::rotl32( nW[iWord - 3] ^ nW[iWord - 8] ^ nW[iWord - 14] ^ nW[iWord - 16], 1 );
		}

		uint32_t nA = nState[0];
		uint32_t nB = nState[1];
		uint32_t nC = nState[2];
		uint32_t nD = nState[3];
		uint32_t nE = nState[4];

		for ( int iRound = 0; iRound < 80; ++iRound ) {
			uint32_t nF;
			uint32_t nK;
			if ( iRound < 20 ) {
				nF = ( nB & nC ) | ( ~nB & nD );
				nK = UINT32_C( 0x5A827999 );
			} else if ( iRound < 40 ) {
				nF = nB ^ nC ^ nD;
				nK = UINT32_C( 0x6ED9EBA1 );
			} else if ( iRound < 60 ) {
				nF = ( nB & nC ) | ( nB & nD ) | ( nC & nD );
				nK = UINT32_C( 0x8F1BBCDC );
			} else {
				nF = nB ^ nC ^ nD;
				nK = UINT32_C( 0xCA62C1D6 );
			}
			const uint32_t nTemp = SIRBitOps::rotl32( nA, 5 ) + nF + nE + nK + nW[iRound];
			nE = nD;
			nD = nC;
			nC = SIRBitOps::rotl32( nB, 30 );
			nB = nA;
			nA = nTemp;
		}

		nState[0] += nA;
		nState[1] += nB;
		nState[2] += nC;
		nState[3] += nD;
		nState[4] += nE;
	}

	static void sha1( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest ) noexcept
	{
		uint32_t nState[5] = {
			UINT32_C( 0x67452301 ),
			UINT32_C( 0xEFCDAB89 ),
			UINT32_C( 0x98BADCFE ),
			UINT32_C( 0x10325476 ),
			UINT32_C( 0xC3D2E1F0 ),
		};

		const size_t nBlocks = nBytes / 64;
		for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
			compress( nState, pBytes + iBlock * 64 );
		}

		uint8_t nTail[128];
		const size_t nPadLength = SIRDigestOps::pad<64, 8, true>( nTail, pBytes, nBytes );
		for ( size_t nOffset = 0; nOffset < nPadLength; nOffset += 64 ) {
			compress( nState, nTail + nOffset );
		}

		for ( int iWord = 0; iWord < 5; ++iWord ) {
			SIRMemoryOps::writeBig<uint32_t>( pDigest + iWord * 4, nState[iWord] );
		}
	}
};

// SHA-1 policy. hashBytes returns the first 8 digest bytes big-endian.
class SIRSHA1 final : public SIRConstHash<SIRSHA1>
{
public:
	explicit constexpr SIRSHA1() noexcept = default;
	explicit constexpr SIRSHA1( const SIRSHA1& ) noexcept = default;
	explicit constexpr SIRSHA1( SIRSHA1&& ) noexcept = default;
	~SIRSHA1() noexcept = default;
	SIRSHA1& operator=( const SIRSHA1& ) noexcept = default;
	SIRSHA1& operator=( SIRSHA1&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;
	static constexpr size_t DIGEST_SIZE = 20;

	static void hashOneShotDigest( uint8_t *pDigest, const uint8_t *pBytes, size_t nBytes ) noexcept
	{
		SIR_ASSERT( pDigest != nullptr );
		SIRSHA1Detail::sha1( pBytes, nBytes, pDigest );
	}

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		( void )nSeed;
		uint8_t nDigest[DIGEST_SIZE];
		hashOneShotDigest( nDigest, pBytes, nBytes );
		return SIRMemoryOps::readBig<uint64_t>( nDigest );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRSHA1Runtime final : public SIRRuntimeHashAdapter<SIRSHA1>
{
public:
	explicit SIRSHA1Runtime( void ) noexcept = default;
};

#endif // __SIR_SHA1_H__
