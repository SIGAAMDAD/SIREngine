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

#ifndef __SIR_SHA512_H__
#define __SIR_SHA512_H__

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

// FIPS 180-4 SHA-512 one-shot implementation.
class SIRSHA512Detail final
{
public:
	static constexpr uint64_t K[80] = {
		UINT64_C( 0x428a2f98d728ae22 ),
		UINT64_C( 0x7137449123ef65cd ),
		UINT64_C( 0xb5c0fbcfec4d3b2f ),
		UINT64_C( 0xe9b5dba58189dbbc ),
		UINT64_C( 0x3956c25bf348b538 ),
		UINT64_C( 0x59f111f1b605d019 ),
		UINT64_C( 0x923f82a4af194f9b ),
		UINT64_C( 0xab1c5ed5da6d8118 ),
		UINT64_C( 0xd807aa98a3030242 ),
		UINT64_C( 0x12835b0145706fbe ),
		UINT64_C( 0x243185be4ee4b28c ),
		UINT64_C( 0x550c7dc3d5ffb4e2 ),
		UINT64_C( 0x72be5d74f27b896f ),
		UINT64_C( 0x80deb1fe3b1696b1 ),
		UINT64_C( 0x9bdc06a725c71235 ),
		UINT64_C( 0xc19bf174cf692694 ),
		UINT64_C( 0xe49b69c19ef14ad2 ),
		UINT64_C( 0xefbe4786384f25e3 ),
		UINT64_C( 0x0fc19dc68b8cd5b5 ),
		UINT64_C( 0x240ca1cc77ac9c65 ),
		UINT64_C( 0x2de92c6f592b0275 ),
		UINT64_C( 0x4a7484aa6ea6e483 ),
		UINT64_C( 0x5cb0a9dcbd41fbd4 ),
		UINT64_C( 0x76f988da831153b5 ),
		UINT64_C( 0x983e5152ee66dfab ),
		UINT64_C( 0xa831c66d2db43210 ),
		UINT64_C( 0xb00327c898fb213f ),
		UINT64_C( 0xbf597fc7beef0ee4 ),
		UINT64_C( 0xc6e00bf33da88fc2 ),
		UINT64_C( 0xd5a79147930aa725 ),
		UINT64_C( 0x06ca6351e003826f ),
		UINT64_C( 0x142929670a0e6e70 ),
		UINT64_C( 0x27b70a8546d22ffc ),
		UINT64_C( 0x2e1b21385c26c926 ),
		UINT64_C( 0x4d2c6dfc5ac42aed ),
		UINT64_C( 0x53380d139d95b3df ),
		UINT64_C( 0x650a73548baf63de ),
		UINT64_C( 0x766a0abb3c77b2a8 ),
		UINT64_C( 0x81c2c92e47edaee6 ),
		UINT64_C( 0x92722c851482353b ),
		UINT64_C( 0xa2bfe8a14cf10364 ),
		UINT64_C( 0xa81a664bbc423001 ),
		UINT64_C( 0xc24b8b70d0f89791 ),
		UINT64_C( 0xc76c51a30654be30 ),
		UINT64_C( 0xd192e819d6ef5218 ),
		UINT64_C( 0xd69906245565a910 ),
		UINT64_C( 0xf40e35855771202a ),
		UINT64_C( 0x106aa07032bbd1b8 ),
		UINT64_C( 0x19a4c116b8d2d0c8 ),
		UINT64_C( 0x1e376c085141ab53 ),
		UINT64_C( 0x2748774cdf8eeb99 ),
		UINT64_C( 0x34b0bcb5e19b48a8 ),
		UINT64_C( 0x391c0cb3c5c95a63 ),
		UINT64_C( 0x4ed8aa4ae3418acb ),
		UINT64_C( 0x5b9cca4f7763e373 ),
		UINT64_C( 0x682e6ff3d6b2b8a3 ),
		UINT64_C( 0x748f82ee5defb2fc ),
		UINT64_C( 0x78a5636f43172f60 ),
		UINT64_C( 0x84c87814a1f0ab72 ),
		UINT64_C( 0x8cc702081a6439ec ),
		UINT64_C( 0x90befffa23631e28 ),
		UINT64_C( 0xa4506cebde82bde9 ),
		UINT64_C( 0xbef9a3f7b2c67915 ),
		UINT64_C( 0xc67178f2e372532b ),
		UINT64_C( 0xca273eceea26619c ),
		UINT64_C( 0xd186b8c721c0c207 ),
		UINT64_C( 0xeada7dd6cde0eb1e ),
		UINT64_C( 0xf57d4f7fee6ed178 ),
		UINT64_C( 0x06f067aa72176fba ),
		UINT64_C( 0x0a637dc5a2c898a6 ),
		UINT64_C( 0x113f9804bef90dae ),
		UINT64_C( 0x1b710b35131c471b ),
		UINT64_C( 0x28db77f523047d84 ),
		UINT64_C( 0x32caab7b40c72493 ),
		UINT64_C( 0x3c9ebe0a15c9bebc ),
		UINT64_C( 0x431d67c49c100d4c ),
		UINT64_C( 0x4cc5d4becb3e42b6 ),
		UINT64_C( 0x597f299cfc657e2a ),
		UINT64_C( 0x5fcb6fab3ad6faec ),
		UINT64_C( 0x6c44198c4a475817 ),
	};

	static void compress( uint64_t *pState, const uint8_t *pBlock ) noexcept
	{
		SIRDigestOps::sha2Compress( pState, pBlock, K );
	}

	static void sha512( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest ) noexcept
	{
		uint64_t nState[8] = {
			UINT64_C( 0x6a09e667f3bcc908 ),
			UINT64_C( 0xbb67ae8584caa73b ),
			UINT64_C( 0x3c6ef372fe94f82b ),
			UINT64_C( 0xa54ff53a5f1d36f1 ),
			UINT64_C( 0x510e527fade682d1 ),
			UINT64_C( 0x9b05688c2b3e6c1f ),
			UINT64_C( 0x1f83d9abfb41bd6b ),
			UINT64_C( 0x5be0cd19137e2179 ),
		};

		const size_t nBlocks = nBytes / 128;
		for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
			compress( nState, pBytes + iBlock * 128 );
		}

		uint8_t nTail[256];
		const size_t nPadLength = SIRDigestOps::pad<128, 16, true>( nTail, pBytes, nBytes );
		compress( nState, nTail );
		if ( nPadLength == 256 ) {
			compress( nState, nTail + 128 );
		}

		for ( int iWord = 0; iWord < 8; ++iWord ) {
			SIRMemoryOps::writeBig<uint64_t>( pDigest + iWord * 8, nState[iWord] );
		}
	}
};

// SHA-512 policy. hashBytes returns the first 8 digest bytes big-endian.
class SIRSHA512 final : public SIRConstHash<SIRSHA512>
{
public:
	explicit constexpr SIRSHA512() noexcept = default;
	explicit constexpr SIRSHA512( const SIRSHA512& ) noexcept = default;
	explicit constexpr SIRSHA512( SIRSHA512&& ) noexcept = default;
	~SIRSHA512() noexcept = default;
	SIRSHA512& operator=( const SIRSHA512& ) noexcept = default;
	SIRSHA512& operator=( SIRSHA512&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;
	static constexpr size_t DIGEST_SIZE = 64;

	static void hashOneShotDigest( uint8_t *pDigest, const uint8_t *pBytes, size_t nBytes ) noexcept
	{
		SIR_ASSERT( pDigest != nullptr );
		SIRSHA512Detail::sha512( pBytes, nBytes, pDigest );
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

class SIRSHA512Runtime final : public SIRRuntimeHashAdapter<SIRSHA512>
{
public:
	explicit SIRSHA512Runtime( void ) noexcept = default;
};

#endif // __SIR_SHA512_H__
