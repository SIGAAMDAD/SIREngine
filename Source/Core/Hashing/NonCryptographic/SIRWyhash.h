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

#ifndef __SIR_WYHASH_H__
#define __SIR_WYHASH_H__

#include <Core/Algorithms/SIRArithmeticOps.h>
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

// wyhash final version 4.2 semantics (WYHASH_CONDOM=1, little-endian reads).
// 64-bit output only; the algorithm has no canonical 32-bit form, so the
// 32-bit policy folds the 64-bit result with the reference wyhash64 mixer.
class SIRWyhashDetail final
{
public:
	static constexpr uint64_t SECRET[4] = {
		UINT64_C( 0x2d358dccaa6c78a5 ),
		UINT64_C( 0x8bb84b93962eacc9 ),
		UINT64_C( 0x4b33a62ed433d4a3 ),
		UINT64_C( 0x4d5a2da51de1aa47 ),
	};

	static void mum( uint64_t *pnA, uint64_t *pnB ) noexcept
	{
		uint64_t nLow;
		uint64_t nHigh;
		SIRArithmeticOps::mul64x64( *pnA, *pnB, &nLow, &nHigh );
		*pnA = nLow;
		*pnB = nHigh;
	}

	static uint64_t mix( uint64_t nA, uint64_t nB ) noexcept
	{
		return SIRArithmeticOps::mul64x64Fold( nA, nB );
	}

	static uint64_t read3( const uint8_t *pBytes, size_t nCount ) noexcept
	{
		return ( static_cast<uint64_t>( pBytes[0] ) << 16 ) | ( static_cast<uint64_t>( pBytes[nCount >> 1] ) << 8 ) |
			   static_cast<uint64_t>( pBytes[nCount - 1] );
	}

	static uint64_t wyhash( const void *pKey, size_t nLen, uint64_t nSeed ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pKey );
		nSeed ^= mix( nSeed ^ SECRET[0], SECRET[1] );
		uint64_t nA;
		uint64_t nB;
		if ( nLen <= 16 ) {
			if ( nLen >= 4 ) {
				nA = ( static_cast<uint64_t>( SIRMemoryOps::readLittle<uint32_t>( pBytes ) ) << 32 ) |
					 SIRMemoryOps::readLittle<uint32_t>( pBytes + ( ( nLen >> 3 ) << 2 ) );
				nB = ( static_cast<uint64_t>( SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 4 ) ) << 32 ) |
					 SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 4 - ( ( nLen >> 3 ) << 2 ) );
			} else if ( nLen > 0 ) {
				nA = read3( pBytes, nLen );
				nB = 0;
			} else {
				nA = 0;
				nB = 0;
			}
		} else {
			size_t iRemaining = nLen;
			if ( iRemaining >= 48 ) {
				uint64_t nSeed1 = nSeed;
				uint64_t nSeed2 = nSeed;
				do {
					nSeed = mix( SIRMemoryOps::readLittle<uint64_t>( pBytes ) ^ SECRET[1], SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 ) ^ nSeed );
					nSeed1 = mix( SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 ) ^ SECRET[2], SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 ) ^ nSeed1 );
					nSeed2 = mix( SIRMemoryOps::readLittle<uint64_t>( pBytes + 32 ) ^ SECRET[3], SIRMemoryOps::readLittle<uint64_t>( pBytes + 40 ) ^ nSeed2 );
					pBytes += 48;
					iRemaining -= 48;
				} while ( iRemaining >= 48 );
				nSeed ^= nSeed1 ^ nSeed2;
			}
			while ( iRemaining > 16 ) {
				nSeed = mix( SIRMemoryOps::readLittle<uint64_t>( pBytes ) ^ SECRET[1], SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 ) ^ nSeed );
				iRemaining -= 16;
				pBytes += 16;
			}
			nA = SIRMemoryOps::readLittle<uint64_t>( pBytes + iRemaining - 16 );
			nB = SIRMemoryOps::readLittle<uint64_t>( pBytes + iRemaining - 8 );
		}
		nA ^= SECRET[1];
		nB ^= nSeed;
		mum( &nA, &nB );
		return mix( nA ^ SECRET[0] ^ nLen, nB ^ SECRET[1] );
	}

	static uint64_t wyhash64( uint64_t nA, uint64_t nB ) noexcept
	{
		nA ^= UINT64_C( 0x2d358dccaa6c78a5 );
		nB ^= UINT64_C( 0x8bb84b93962eacc9 );
		mum( &nA, &nB );
		return mix( nA ^ UINT64_C( 0x2d358dccaa6c78a5 ), nB ^ UINT64_C( 0x8bb84b93962eacc9 ) );
	}
};

// wyhash 64-bit one-shot policy.
class SIRWyhash64 final : public SIRConstHash<SIRWyhash64>
{
public:
	explicit constexpr SIRWyhash64() noexcept = default;
	explicit constexpr SIRWyhash64( const SIRWyhash64& ) noexcept = default;
	explicit constexpr SIRWyhash64( SIRWyhash64&& ) noexcept = default;
	~SIRWyhash64() noexcept = default;
	SIRWyhash64& operator=( const SIRWyhash64& ) noexcept = default;
	SIRWyhash64& operator=( SIRWyhash64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRWyhashDetail::wyhash( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// 32-bit wyhash policy: folds the 64-bit wyhash state through wyhash64 and
// truncates. Deterministic and platform-stable; not a reference wyhash form.
class SIRWyhash32 final : public SIRConstHash<SIRWyhash32>
{
public:
	explicit constexpr SIRWyhash32() noexcept = default;
	explicit constexpr SIRWyhash32( const SIRWyhash32& ) noexcept = default;
	explicit constexpr SIRWyhash32( SIRWyhash32&& ) noexcept = default;
	~SIRWyhash32() noexcept = default;
	SIRWyhash32& operator=( const SIRWyhash32& ) noexcept = default;
	SIRWyhash32& operator=( SIRWyhash32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		const uint64_t nHash = SIRWyhash64::hashOneShot( pBytes, nBytes, nSeed );
		return static_cast<uint32_t>( SIRWyhashDetail::wyhash64( nHash, nSeed ^ UINT64_C( 0x9E3779B97F4A7C15 ) ) >> 32 );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRWyhash64Runtime final : public SIRRuntimeHashAdapter<SIRWyhash64>
{
public:
	explicit SIRWyhash64Runtime( void ) noexcept = default;
};

class SIRWyhash32Runtime final : public SIRRuntimeHashAdapter<SIRWyhash32>
{
public:
	explicit SIRWyhash32Runtime( void ) noexcept = default;
};

#endif // __SIR_WYHASH_H__
