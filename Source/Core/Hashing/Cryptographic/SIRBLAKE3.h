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

#ifndef __SIR_BLAKE3_H__
#define __SIR_BLAKE3_H__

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

// BLAKE3 one-shot, single-threaded reference semantics: chunk chaining with
// parent nodes. 64-byte blocks, 32-byte default output (extendable).
class SIRBLAKE3Detail final
{
public:
	static constexpr uint32_t IV[8] = {
		UINT32_C( 0x6A09E667 ),
		UINT32_C( 0xBB67AE85 ),
		UINT32_C( 0x3C6EF372 ),
		UINT32_C( 0xA54FF53A ),
		UINT32_C( 0x510E527F ),
		UINT32_C( 0x9B05688C ),
		UINT32_C( 0x1F83D9AB ),
		UINT32_C( 0x5BE0CD19 ),
	};

	static constexpr uint8_t MSG_PERMUTATION[16] = { 2, 6, 3, 10, 7, 0, 4, 13, 1, 11, 12, 5, 9, 14, 15, 8 };

	static constexpr size_t BLOCK_SIZE = 64;
	static constexpr size_t CHUNK_SIZE = 1024;
	static constexpr uint32_t CHUNK_START = 1 << 0;
	static constexpr uint32_t CHUNK_END = 1 << 1;
	static constexpr uint32_t PARENT = 1 << 2;
	static constexpr uint32_t ROOT = 1 << 3;

	static uint32_t rot32( uint32_t nValue, int nShift ) noexcept
	{
		return SIRBitOps::rotl32( nValue, nShift );
	}

	static void g( uint32_t *pState, int nA, int nB, int nC, int nD, uint32_t nX, uint32_t nY ) noexcept
	{
		pState[nA] = pState[nA] + pState[nB] + nX;
		pState[nD] = rot32( pState[nD] ^ pState[nA], 16 );
		pState[nC] = pState[nC] + pState[nD];
		pState[nB] = rot32( pState[nB] ^ pState[nC], 12 );
		pState[nA] = pState[nA] + pState[nB] + nY;
		pState[nD] = rot32( pState[nD] ^ pState[nA], 8 );
		pState[nC] = pState[nC] + pState[nD];
		pState[nB] = rot32( pState[nB] ^ pState[nC], 7 );
	}

	static void roundFn( uint32_t *pState, const uint32_t *pMessage ) noexcept
	{
		g( pState, 0, 4, 8, 12, pMessage[0], pMessage[1] );
		g( pState, 1, 5, 9, 13, pMessage[2], pMessage[3] );
		g( pState, 2, 6, 10, 14, pMessage[4], pMessage[5] );
		g( pState, 3, 7, 11, 15, pMessage[6], pMessage[7] );
		g( pState, 0, 5, 10, 15, pMessage[8], pMessage[9] );
		g( pState, 1, 6, 11, 12, pMessage[10], pMessage[11] );
		g( pState, 2, 7, 8, 13, pMessage[12], pMessage[13] );
		g( pState, 3, 4, 9, 14, pMessage[14], pMessage[15] );
	}

	static void permute( uint32_t *pMessage ) noexcept
	{
		uint32_t nPermuted[16];
		for ( int iWord = 0; iWord < 16; ++iWord ) {
			nPermuted[iWord] = pMessage[MSG_PERMUTATION[iWord]];
		}
		memcpy( pMessage, nPermuted, sizeof( nPermuted ) );
	}

	static void compress(
		const uint32_t *pChainingValue,
		const uint32_t *pBlockWords,
		uint64_t nCounter,
		uint32_t nBlockLength,
		uint32_t nBlockFlags,
		uint32_t *pOut
	) noexcept
	{
		uint32_t nState[16] = {
			pChainingValue[0],
			pChainingValue[1],
			pChainingValue[2],
			pChainingValue[3],
			pChainingValue[4],
			pChainingValue[5],
			pChainingValue[6],
			pChainingValue[7],
			IV[0],
			IV[1],
			IV[2],
			IV[3],
			static_cast<uint32_t>( nCounter ),
			static_cast<uint32_t>( nCounter >> 32 ),
			static_cast<uint32_t>( nBlockLength ),
			static_cast<uint32_t>( nBlockFlags ),
		};

		uint32_t nMessage[16];
		memcpy( nMessage, pBlockWords, sizeof( nMessage ) );

		roundFn( nState, nMessage ); // round 1
		permute( nMessage );
		roundFn( nState, nMessage ); // round 2
		permute( nMessage );
		roundFn( nState, nMessage ); // round 3
		permute( nMessage );
		roundFn( nState, nMessage ); // round 4
		permute( nMessage );
		roundFn( nState, nMessage ); // round 5
		permute( nMessage );
		roundFn( nState, nMessage ); // round 6
		permute( nMessage );
		roundFn( nState, nMessage ); // round 7

		for ( int iWord = 0; iWord < 8; ++iWord ) {
			nState[iWord] ^= nState[8 + iWord];
			nState[8 + iWord] ^= pChainingValue[iWord];
		}

		if ( pOut != nullptr ) {
			memcpy( pOut, nState, sizeof( uint32_t ) * 16 );
		}
	}

	static void compressCV(
		const uint32_t *pChainingValue,
		const uint32_t *pBlockWords,
		uint64_t nCounter,
		uint32_t nBlockLength,
		uint32_t nBlockFlags,
		uint32_t *pOut
	) noexcept
	{
		uint32_t nFull[16];
		compress( pChainingValue, pBlockWords, nCounter, nBlockLength, nBlockFlags, nFull );
		memcpy( pOut, nFull, sizeof( uint32_t ) * 8 );
	}

	struct SIRSOutput
	{
		uint32_t nInputCV[8];
		uint32_t nBlockWords[16];
		uint64_t nCounter;
		uint32_t nBlockLength;
		uint32_t nFlags;
	};

	static void outputCV( const SIRSOutput& output, uint32_t *pCV ) noexcept
	{
		compressCV( output.nInputCV, output.nBlockWords, output.nCounter, output.nBlockLength, output.nFlags, pCV );
	}

	static SIRSOutput chunkOutput( const uint8_t *pBytes, size_t nBytes, uint64_t nChunkCounter ) noexcept
	{
		SIRSOutput output{};
		memcpy( output.nInputCV, IV, sizeof( output.nInputCV ) );
		output.nCounter = nChunkCounter;
		size_t nOffset = 0;
		uint32_t nFlags = CHUNK_START;
		while ( nBytes - nOffset > BLOCK_SIZE ) {
			uint32_t nWords[16];
			for ( int iWord = 0; iWord < 16; ++iWord ) {
				nWords[iWord] = SIRMemoryOps::readLittle<uint32_t>( pBytes + nOffset + iWord * 4 );
			}
			uint32_t nNextCV[8];
			compressCV( output.nInputCV, nWords, nChunkCounter, static_cast<uint32_t>( BLOCK_SIZE ), nFlags, nNextCV );
			memcpy( output.nInputCV, nNextCV, sizeof( nNextCV ) );
			nFlags = 0;
			nOffset += BLOCK_SIZE;
		}
		uint8_t nBlock[BLOCK_SIZE]{};
		const size_t nFinalLength = nBytes - nOffset;
		if ( nFinalLength > 0 ) {
			memcpy( nBlock, pBytes + nOffset, nFinalLength );
		}
		for ( int iWord = 0; iWord < 16; ++iWord ) {
			output.nBlockWords[iWord] = SIRMemoryOps::readLittle<uint32_t>( nBlock + iWord * 4 );
		}
		output.nBlockLength = static_cast<uint32_t>( nFinalLength );
		output.nFlags = nFlags | CHUNK_END;
		return output;
	}

	static SIRSOutput parentOutput( const uint32_t *pLeftCV, const uint32_t *pRightCV ) noexcept
	{
		SIRSOutput output{};
		memcpy( output.nInputCV, IV, sizeof( output.nInputCV ) );
		memcpy( output.nBlockWords, pLeftCV, sizeof( uint32_t ) * 8 );
		memcpy( output.nBlockWords + 8, pRightCV, sizeof( uint32_t ) * 8 );
		output.nBlockLength = static_cast<uint32_t>( BLOCK_SIZE );
		output.nFlags = PARENT;
		return output;
	}

	static void blake3( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest, size_t nDigestLength ) noexcept
	{
		SIR_ASSERT( nDigestLength >= 1 && nDigestLength <= 32 );
		const size_t nChunkCount = nBytes == 0 ? 1 : nBytes / CHUNK_SIZE + ( nBytes % CHUNK_SIZE != 0 ? 1 : 0 );
		uint32_t nCVStack[64][8];
		size_t nStackLength = 0;
		for ( size_t iChunk = 0; iChunk + 1 < nChunkCount; ++iChunk ) {
			SIRSOutput output = chunkOutput( pBytes + iChunk * CHUNK_SIZE, CHUNK_SIZE, iChunk );
			uint32_t nCV[8];
			outputCV( output, nCV );
			size_t nTotalChunks = iChunk + 1;
			while ( ( nTotalChunks & 1 ) == 0 ) {
				SIRSOutput parent = parentOutput( nCVStack[--nStackLength], nCV );
				outputCV( parent, nCV );
				nTotalChunks >>= 1;
			}
			memcpy( nCVStack[nStackLength++], nCV, sizeof( nCV ) );
		}
		const size_t nLastOffset = ( nChunkCount - 1 ) * CHUNK_SIZE;
		const size_t nLastLength = nBytes - nLastOffset;
		SIRSOutput root = chunkOutput( pBytes == nullptr ? nullptr : pBytes + nLastOffset, nLastLength, nChunkCount - 1 );
		while ( nStackLength > 0 ) {
			uint32_t nRightCV[8];
			outputCV( root, nRightCV );
			root = parentOutput( nCVStack[--nStackLength], nRightCV );
		}
		uint32_t nRootWords[16];
		compress( root.nInputCV, root.nBlockWords, 0, root.nBlockLength, root.nFlags | ROOT, nRootWords );
		uint8_t nRootDigest[64];
		for ( int iWord = 0; iWord < 16; ++iWord ) {
			SIRMemoryOps::writeLittle<uint32_t>( nRootDigest + iWord * 4, nRootWords[iWord] );
		}
		memcpy( pDigest, nRootDigest, nDigestLength );
	}
};

// BLAKE3 256-bit policy. hashBytes returns the first 8 output bytes
// little-endian; hashOneShotDigest exposes the 32-byte digest.
class SIRBLAKE3 final : public SIRConstHash<SIRBLAKE3>
{
public:
	explicit constexpr SIRBLAKE3() noexcept = default;
	explicit constexpr SIRBLAKE3( const SIRBLAKE3& ) noexcept = default;
	explicit constexpr SIRBLAKE3( SIRBLAKE3&& ) noexcept = default;
	~SIRBLAKE3() noexcept = default;
	SIRBLAKE3& operator=( const SIRBLAKE3& ) noexcept = default;
	SIRBLAKE3& operator=( SIRBLAKE3&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;
	static constexpr size_t DIGEST_SIZE = 32;

	static void hashOneShotDigest( uint8_t *pDigest, const uint8_t *pBytes, size_t nBytes ) noexcept
	{
		SIR_ASSERT( pDigest != nullptr );
		SIRBLAKE3Detail::blake3( pBytes, nBytes, pDigest, DIGEST_SIZE );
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

class SIRBLAKE3Runtime final : public SIRRuntimeHashAdapter<SIRBLAKE3>
{
public:
	explicit SIRBLAKE3Runtime( void ) noexcept = default;
};

#endif // __SIR_BLAKE3_H__
