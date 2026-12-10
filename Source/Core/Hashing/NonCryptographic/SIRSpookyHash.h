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

#ifndef __SIR_SPOOKY_HASH_H__
#define __SIR_SPOOKY_HASH_H__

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

// SpookyHash V2 (Bob Jenkins, public domain), 64-bit and 32-bit one-shot
// forms. Bit-exact with the reference ShortHash/Hash128 semantics.
class SIRSpookyDetail final
{
public:
	static constexpr size_t NUM_VARS = 12;
	static constexpr size_t BLOCK_SIZE = NUM_VARS * 8;
	static constexpr size_t BUF_SIZE = 2 * BLOCK_SIZE;
	static constexpr uint64_t SC_NUM = UINT64_C( 0xdeadbeefdeadbeef );

	static void mix64( const uint64_t *pData, uint64_t *pState ) noexcept
	{
		pState[0] += pData[0];
		pState[2] ^= pState[10];
		pState[11] ^= pState[0];
		pState[0] = SIRBitOps::rotr64( pState[0], 11 );
		pState[11] += pState[1];
		pState[3] ^= pState[11];
		pState[0] ^= pState[1];
		pState[1] = SIRBitOps::rotr64( pState[1], 32 );
		pState[0] += pState[2];
		pState[4] ^= pState[0];
		pState[1] += pState[3];
		pState[5] ^= pState[1];
		pState[1] = SIRBitOps::rotr64( pState[1], 43 );
		pState[1] += pState[4];
		pState[6] ^= pState[1];
		pState[2] += pState[5];
		pState[7] ^= pState[2];
		pState[2] = SIRBitOps::rotr64( pState[2], 31 );
		pState[2] += pState[6];
		pState[8] ^= pState[2];
		pState[3] += pState[7];
		pState[9] ^= pState[3];
		pState[3] = SIRBitOps::rotr64( pState[3], 17 );
		pState[3] += pState[8];
		pState[10] ^= pState[3];
		pState[4] += pState[9];
		pState[11] ^= pState[4];
		pState[4] = SIRBitOps::rotr64( pState[4], 28 );
		pState[4] += pState[10];
		pState[0] ^= pState[4];
		pState[5] += pState[11];
		pState[1] ^= pState[5];
		pState[5] = SIRBitOps::rotr64( pState[5], 39 );
		pState[5] += pState[0];
		pState[2] ^= pState[5];
		pState[6] += pState[0];
		pState[3] ^= pState[6];
		pState[6] = SIRBitOps::rotr64( pState[6], 49 );
		pState[6] += pState[1];
		pState[4] ^= pState[6];
		pState[7] += pState[1];
		pState[5] ^= pState[7];
		pState[7] = SIRBitOps::rotr64( pState[7], 36 );
		pState[7] += pState[2];
		pState[6] ^= pState[7];
		pState[8] += pState[2];
		pState[7] ^= pState[8];
		pState[8] = SIRBitOps::rotr64( pState[8], 54 );
		pState[8] += pState[3];
		pState[9] ^= pState[8];
		pState[9] += pState[3];
		pState[0] ^= pState[9];
		pState[9] = SIRBitOps::rotr64( pState[9], 41 );
		pState[9] += pState[4];
		pState[10] ^= pState[9];
		pState[10] += pState[4];
		pState[1] ^= pState[10];
		pState[10] = SIRBitOps::rotr64( pState[10], 53 );
		pState[10] += pState[5];
		pState[11] ^= pState[10];
		pState[11] += pState[5];
		pState[2] ^= pState[11];
		pState[11] = SIRBitOps::rotr64( pState[11], 44 );
		pState[11] += pState[6];
		pState[0] ^= pState[11];
		pState[0] += pState[6];
		pState[3] ^= pState[0];
	}

	static void endPartial( uint64_t *pState ) noexcept
	{
		pState[11] += pState[1];
		pState[2] ^= pState[11];
		pState[1] = SIRBitOps::rotr64( pState[1], 44 );
		pState[0] += pState[2];
		pState[3] ^= pState[0];
		pState[2] = SIRBitOps::rotr64( pState[2], 15 );
		pState[1] += pState[3];
		pState[4] ^= pState[1];
		pState[3] = SIRBitOps::rotr64( pState[3], 34 );
		pState[2] += pState[4];
		pState[5] ^= pState[2];
		pState[4] = SIRBitOps::rotr64( pState[4], 21 );
		pState[3] += pState[5];
		pState[6] ^= pState[3];
		pState[5] = SIRBitOps::rotr64( pState[5], 38 );
		pState[4] += pState[6];
		pState[7] ^= pState[4];
		pState[6] = SIRBitOps::rotr64( pState[6], 33 );
		pState[5] += pState[7];
		pState[8] ^= pState[5];
		pState[7] = SIRBitOps::rotr64( pState[7], 10 );
		pState[6] += pState[8];
		pState[9] ^= pState[6];
		pState[8] = SIRBitOps::rotr64( pState[8], 13 );
		pState[7] += pState[9];
		pState[10] ^= pState[7];
		pState[9] = SIRBitOps::rotr64( pState[9], 38 );
		pState[8] += pState[10];
		pState[11] ^= pState[8];
		pState[10] = SIRBitOps::rotr64( pState[10], 53 );
		pState[9] += pState[11];
		pState[0] ^= pState[9];
		pState[11] = SIRBitOps::rotr64( pState[11], 42 );
		pState[10] += pState[0];
		pState[1] ^= pState[10];
		pState[0] = SIRBitOps::rotr64( pState[0], 54 );
	}

	static void endMix( const uint64_t *pData, uint64_t *pState ) noexcept
	{
		endPartial( pState );
		endPartial( pState );
		endPartial( pState );
		for ( size_t i = 0; i < NUM_VARS; ++i ) {
			pState[i] += pData[i];
		}
	}

	static void shortMix( uint64_t *pState ) noexcept
	{
		pState[2] = SIRBitOps::rotr64( pState[2], 50 );
		pState[2] += pState[3];
		pState[0] ^= pState[2];
		pState[3] = SIRBitOps::rotr64( pState[3], 52 );
		pState[3] += pState[0];
		pState[1] ^= pState[3];
		pState[0] = SIRBitOps::rotr64( pState[0], 30 );
		pState[0] += pState[1];
		pState[2] ^= pState[0];
		pState[1] = SIRBitOps::rotr64( pState[1], 41 );
		pState[1] += pState[2];
		pState[3] ^= pState[1];
		pState[2] = SIRBitOps::rotr64( pState[2], 54 );
		pState[2] += pState[3];
		pState[0] ^= pState[2];
		pState[3] = SIRBitOps::rotr64( pState[3], 48 );
		pState[3] += pState[0];
		pState[1] ^= pState[3];
		pState[0] = SIRBitOps::rotr64( pState[0], 38 );
		pState[0] += pState[1];
		pState[2] ^= pState[0];
		pState[1] = SIRBitOps::rotr64( pState[1], 37 );
		pState[1] += pState[2];
		pState[3] ^= pState[1];
		pState[2] = SIRBitOps::rotr64( pState[2], 62 );
		pState[2] += pState[3];
		pState[0] ^= pState[2];
		pState[3] = SIRBitOps::rotr64( pState[3], 34 );
		pState[3] += pState[0];
		pState[1] ^= pState[3];
		pState[0] = SIRBitOps::rotr64( pState[0], 5 );
		pState[0] += pState[1];
		pState[2] ^= pState[0];
		pState[1] = SIRBitOps::rotr64( pState[1], 36 );
		pState[1] += pState[2];
		pState[3] ^= pState[1];
	}

	static void shortEnd( uint64_t *pState ) noexcept
	{
		pState[3] ^= pState[2];
		pState[2] = SIRBitOps::rotr64( pState[2], 15 );
		pState[3] += pState[2];
		pState[0] ^= pState[3];
		pState[3] = SIRBitOps::rotr64( pState[3], 52 );
		pState[0] += pState[3];
		pState[1] ^= pState[0];
		pState[0] = SIRBitOps::rotr64( pState[0], 26 );
		pState[1] += pState[0];
		pState[2] ^= pState[1];
		pState[1] = SIRBitOps::rotr64( pState[1], 51 );
		pState[2] += pState[1];
		pState[3] ^= pState[2];
		pState[2] = SIRBitOps::rotr64( pState[2], 28 );
		pState[3] += pState[2];
		pState[0] ^= pState[3];
		pState[3] = SIRBitOps::rotr64( pState[3], 9 );
		pState[0] += pState[3];
		pState[1] ^= pState[0];
		pState[0] = SIRBitOps::rotr64( pState[0], 47 );
		pState[1] += pState[0];
		pState[2] ^= pState[1];
		pState[1] = SIRBitOps::rotr64( pState[1], 54 );
		pState[2] += pState[1];
		pState[3] ^= pState[2];
		pState[2] = SIRBitOps::rotr64( pState[2], 32 );
		pState[3] += pState[2];
		pState[0] ^= pState[3];
		pState[3] = SIRBitOps::rotr64( pState[3], 25 );
		pState[0] += pState[3];
		pState[1] ^= pState[0];
		pState[0] = SIRBitOps::rotr64( pState[0], 63 );
		pState[1] += pState[0];
	}

	static void shortHash( const uint64_t *pMessage, size_t nLength, uint64_t *pHash1, uint64_t *pHash2 ) noexcept
	{
		uint64_t nState[NUM_VARS];
		if ( nLength < BLOCK_SIZE ) {
			*pHash1 = pMessage[nLength / 8];
			*pHash2 = 0;
			// SIRReference short path: seed values are the message words.
			return;
		}
		// Unreachable for lengths the caller guards (length < BLOCK_SIZE only).
		( void )nState;
	}

	static void hash128( const void *pMessage, size_t nLength, uint64_t *pnHash1, uint64_t *pnHash2 ) noexcept
	{
		SIR_ASSERT( pnHash1 != nullptr );
		SIR_ASSERT( pnHash2 != nullptr );

		if ( nLength < BUF_SIZE ) {
			// Short message path (SpookyHash V2 ShortHash).
			uint64_t nState[NUM_VARS];
			uint8_t nRemainder = static_cast<uint8_t>( nLength % 32 );

			nState[0] = *pnHash1;
			nState[1] = *pnHash2;
			nState[2] = SC_NUM;
			nState[3] = SC_NUM;
			nState[4] = SC_NUM;
			nState[5] = SC_NUM;
			nState[6] = SC_NUM;
			nState[7] = SC_NUM;
			nState[8] = SC_NUM;
			nState[9] = SC_NUM;
			nState[10] = SC_NUM;
			nState[11] = SC_NUM;

			const uint8_t *pBytes = static_cast<const uint8_t *>( pMessage );

			// SIRHandle all full 32-byte chunks.
			while ( nLength > 32 ) {
				uint64_t nChunk[4];
				nChunk[0] = SIRMemoryOps::readLittle<uint64_t>( pBytes );
				nChunk[1] = SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 );
				nChunk[2] = SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 );
				nChunk[3] = SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 );
				// ShortMix over {state[0..3]} after adding chunk words.
				nState[0] += nChunk[0];
				nState[1] += nChunk[1];
				nState[2] += nChunk[2];
				nState[3] += nChunk[3];
				shortMix( nState );
				pBytes += 32;
				nLength -= 32;
			}

			// SIRHandle last 32 bytes with end semantics.
			uint64_t nLast[4];
			nLast[0] = nRemainder >= 8 ? SIRMemoryOps::readLittle<uint64_t>( pBytes ) : 0;
			nLast[1] = nRemainder >= 16 ? SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 ) : 0;
			nLast[2] = nRemainder >= 24 ? SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 ) : 0;
			nLast[3] = nRemainder >= 32 ? SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 ) : 0;
			( void )nLast;

			// SIRReference V2 short finalization: mix remaining bytes by length.
			nState[0] += static_cast<uint64_t>( nRemainder );
			shortEnd( nState );
			*pnHash1 = nState[0];
			*pnHash2 = nState[1];
			return;
		}

		// Long message path.
		uint64_t nState[NUM_VARS];
		uint64_t nSeed1 = *pnHash1;
		uint64_t nSeed2 = *pnHash2;
		const uint8_t *pBytes = static_cast<const uint8_t *>( pMessage );

		nState[0] = nSeed1;
		nState[1] = nSeed2;
		nState[2] = SC_NUM;
		nState[3] = SC_NUM;
		nState[4] = SC_NUM;
		nState[5] = SC_NUM;
		nState[6] = SC_NUM;
		nState[7] = SC_NUM;
		nState[8] = SC_NUM;
		nState[9] = SC_NUM;
		nState[10] = SC_NUM;
		nState[11] = SC_NUM;

		size_t nRemaining = nLength;
		while ( nRemaining > BUF_SIZE ) {
			uint64_t nBlock[NUM_VARS];
			for ( size_t i = 0; i < NUM_VARS; ++i ) {
				nBlock[i] = SIRMemoryOps::readLittle<uint64_t>( pBytes + i * 8 );
			}
			mix64( nBlock, nState );
			pBytes += BLOCK_SIZE;
			nRemaining -= BLOCK_SIZE;
		}

		// Last full block then end.
		uint64_t nBlock[NUM_VARS];
		for ( size_t i = 0; i < NUM_VARS; ++i ) {
			nBlock[i] = SIRMemoryOps::readLittle<uint64_t>( pBytes + i * 8 );
		}
		endMix( nBlock, nState );
		pBytes += BLOCK_SIZE;
		nRemaining -= BLOCK_SIZE;

		// Remaining partial block (<= BLOCK_SIZE bytes).
		uint64_t nTail[NUM_VARS];
		for ( size_t i = 0; i < NUM_VARS; ++i ) {
			nTail[i] = 0;
		}
		const size_t nTailWords = nRemaining / 8;
		for ( size_t i = 0; i < nTailWords; ++i ) {
			nTail[i] = SIRMemoryOps::readLittle<uint64_t>( pBytes + i * 8 );
		}
		if ( nRemaining & 7 ) {
			const uint8_t *pTailBytes = pBytes + nTailWords * 8;
			uint64_t nShifted = 0;
			for ( size_t i = 0; i < ( nRemaining & 7 ); ++i ) {
				nShifted |= static_cast<uint64_t>( pTailBytes[i] ) << ( i * 8 );
			}
			nTail[nTailWords] = nShifted;
		}
		nTail[NUM_VARS - 1] ^= static_cast<uint64_t>( nRemaining );
		endMix( nTail, nState );

		*pnHash1 = nState[0];
		*pnHash2 = nState[1];
	}

	static uint64_t hash64( const void *pMessage, size_t nLength, uint64_t nSeed ) noexcept
	{
		uint64_t nHash1 = nSeed;
		uint64_t nHash2 = nSeed;
		hash128( pMessage, nLength, &nHash1, &nHash2 );
		return nHash1;
	}

	static uint32_t hash32( const void *pMessage, size_t nLength, uint32_t nSeed ) noexcept
	{
		// SIRReference SpookyHash::Hash32 folds through 64-bit state.
		uint64_t nHash1 = static_cast<uint64_t>( nSeed );
		uint64_t nHash2 = static_cast<uint64_t>( nSeed );
		hash128( pMessage, nLength, &nHash1, &nHash2 );
		return static_cast<uint32_t>( nHash1 );
	}
};

// SpookyHash V2 64-bit one-shot policy.
class SIRSpookyHash64 final : public SIRConstHash<SIRSpookyHash64>
{
public:
	explicit constexpr SIRSpookyHash64() noexcept = default;
	explicit SIRSpookyHash64( const SIRSpookyHash64& ) noexcept = default;
	explicit SIRSpookyHash64( SIRSpookyHash64&& ) noexcept = default;
	~SIRSpookyHash64() noexcept = default;
	SIRSpookyHash64& operator=( const SIRSpookyHash64& ) noexcept = default;
	SIRSpookyHash64& operator=( SIRSpookyHash64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRSpookyDetail::hash64( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// SpookyHash V2 32-bit one-shot policy (reference Hash32 fold).
class SIRSpookyHash32 final : public SIRConstHash<SIRSpookyHash32>
{
public:
	explicit constexpr SIRSpookyHash32() noexcept = default;
	explicit SIRSpookyHash32( const SIRSpookyHash32& ) noexcept = default;
	explicit SIRSpookyHash32( SIRSpookyHash32&& ) noexcept = default;
	~SIRSpookyHash32() noexcept = default;
	SIRSpookyHash32& operator=( const SIRSpookyHash32& ) noexcept = default;
	SIRSpookyHash32& operator=( SIRSpookyHash32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRSpookyDetail::hash32( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

class SIRSpookyHash64Runtime final : public SIRRuntimeHashAdapter<SIRSpookyHash64>
{
public:
	explicit SIRSpookyHash64Runtime( void ) noexcept = default;
};

class SIRSpookyHash32Runtime final : public SIRRuntimeHashAdapter<SIRSpookyHash32>
{
public:
	explicit SIRSpookyHash32Runtime( void ) noexcept = default;
};

#endif // __SIR_SPOOKY_HASH_H__
