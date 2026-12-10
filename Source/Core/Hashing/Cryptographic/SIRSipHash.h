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

#ifndef __SIR_SIP_HASH_H__
#define __SIR_SIP_HASH_H__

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

// SipHash-2-4 (Aumasson, Bernstein; CC0 reference) and HalfSipHash-2-4
// (32-bit). Keyed hashes: the seed maps to the 128-bit (or 64-bit) key.
// The interface seed supplies k0; k1 is a fixed domain constant so distinct
// engine subsystems can derive separate keys by changing the seed.
class SIRSipDetail final
{
public:
	static constexpr uint64_t K1_DOMAIN = UINT64_C( 0x546974616E537461 ); // "TitanSta" domain separator.

#define SIR_SIPROUND_64 \
	do { \
		v0 += v1; \
		v1 = SIRBitOps::rotl64( v1, 13 ); \
		v1 ^= v0; \
		v0 = SIRBitOps::rotl64( v0, 32 ); \
		v2 += v3; \
		v3 = SIRBitOps::rotl64( v3, 16 ); \
		v3 ^= v2; \
		v0 += v3; \
		v3 = SIRBitOps::rotl64( v3, 21 ); \
		v3 ^= v0; \
		v2 += v1; \
		v1 = SIRBitOps::rotl64( v1, 17 ); \
		v1 ^= v2; \
		v2 = SIRBitOps::rotl64( v2, 32 ); \
	} while ( 0 )

	static uint64_t siphash24( const void *pInput, size_t nLength, uint64_t nK0, uint64_t nK1 ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pInput );
		uint64_t v0 = UINT64_C( 0x736f6d6570736575 );
		uint64_t v1 = UINT64_C( 0x646f72616e646f6d );
		uint64_t v2 = UINT64_C( 0x6c7967656e657261 );
		uint64_t v3 = UINT64_C( 0x7465646279746573 );

		v3 ^= nK1;
		v2 ^= nK0;
		v1 ^= nK1;
		v0 ^= nK0;

		const uint8_t *pEnd = pBytes + nLength - ( nLength % sizeof( uint64_t ) );
		const int nLeft = static_cast<int>( nLength & 7 );
		uint64_t nB = static_cast<uint64_t>( nLength ) << 56;

		for ( ; pBytes != pEnd; pBytes += 8 ) {
			const uint64_t nM = SIRMemoryOps::readLittle<uint64_t>( pBytes );
			v3 ^= nM;
			SIR_SIPROUND_64;
			SIR_SIPROUND_64;
			v0 ^= nM;
		}

		switch ( nLeft ) {
		case 7:
			nB |= static_cast<uint64_t>( pBytes[6] ) << 48;
			// fall through
		case 6:
			nB |= static_cast<uint64_t>( pBytes[5] ) << 40;
			// fall through
		case 5:
			nB |= static_cast<uint64_t>( pBytes[4] ) << 32;
			// fall through
		case 4:
			nB |= static_cast<uint64_t>( pBytes[3] ) << 24;
			// fall through
		case 3:
			nB |= static_cast<uint64_t>( pBytes[2] ) << 16;
			// fall through
		case 2:
			nB |= static_cast<uint64_t>( pBytes[1] ) << 8;
			// fall through
		case 1:
			nB |= static_cast<uint64_t>( pBytes[0] );
			break;
		case 0:
			break;
		}

		v3 ^= nB;
		SIR_SIPROUND_64;
		SIR_SIPROUND_64;
		v0 ^= nB;

		v2 ^= 0xff;
		SIR_SIPROUND_64;
		SIR_SIPROUND_64;
		SIR_SIPROUND_64;
		SIR_SIPROUND_64;

		return v0 ^ v1 ^ v2 ^ v3;
	}

#undef SIR_SIPROUND_64

#define SIR_HSIPROUND_32 \
	do { \
		v0 += v1; \
		v1 = SIRBitOps::rotl32( v1, 5 ); \
		v1 ^= v0; \
		v0 = SIRBitOps::rotl32( v0, 16 ); \
		v2 += v3; \
		v3 = SIRBitOps::rotl32( v3, 8 ); \
		v3 ^= v2; \
		v0 += v3; \
		v3 = SIRBitOps::rotl32( v3, 7 ); \
		v3 ^= v0; \
		v2 += v1; \
		v1 = SIRBitOps::rotl32( v1, 13 ); \
		v1 ^= v2; \
		v2 = SIRBitOps::rotl32( v2, 16 ); \
	} while ( 0 )

	static uint64_t halfsiphash24( const void *pInput, size_t nLength, uint32_t nK0, uint32_t nK1 ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pInput );
		uint32_t v0 = 0;
		uint32_t v1 = UINT32_C( 0x6c796765 );
		uint32_t v2 = UINT32_C( 0x74656462 );
		uint32_t v3 = 0;

		v3 ^= nK1;
		v2 ^= nK0;
		v1 ^= nK1;
		v0 ^= nK0;

		// 64-bit output variant.
		v1 ^= 0xee;

		const uint8_t *pEnd = pBytes + nLength - ( nLength % sizeof( uint32_t ) );
		const int nLeft = static_cast<int>( nLength & 3 );
		uint32_t nB = static_cast<uint32_t>( nLength ) << 24;

		for ( ; pBytes != pEnd; pBytes += 4 ) {
			const uint32_t nM = SIRMemoryOps::readLittle<uint32_t>( pBytes );
			v3 ^= nM;
			SIR_HSIPROUND_32;
			SIR_HSIPROUND_32;
			v0 ^= nM;
		}

		switch ( nLeft ) {
		case 3:
			nB |= static_cast<uint32_t>( pBytes[2] ) << 16;
			// fall through
		case 2:
			nB |= static_cast<uint32_t>( pBytes[1] ) << 8;
			// fall through
		case 1:
			nB |= static_cast<uint32_t>( pBytes[0] );
			break;
		case 0:
			break;
		}

		v3 ^= nB;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;
		v0 ^= nB;

		v2 ^= 0xee;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;

		const uint32_t nLow = v1 ^ v3;

		v1 ^= 0xdd;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;
		SIR_HSIPROUND_32;

		const uint32_t nHigh = v1 ^ v3;
		return ( static_cast<uint64_t>( nHigh ) << 32 ) | nLow;
	}

#undef SIR_HSIPROUND_32
};

// SipHash-2-4 64-bit one-shot policy. Seed = key low word; key high word is
// the fixed engine domain constant.
class SIRSipHash64 final : public SIRConstHash<SIRSipHash64>
{
public:
	explicit constexpr SIRSipHash64() noexcept = default;
	explicit constexpr SIRSipHash64( const SIRSipHash64& ) noexcept = default;
	explicit constexpr SIRSipHash64( SIRSipHash64&& ) noexcept = default;
	~SIRSipHash64() noexcept = default;
	SIRSipHash64& operator=( const SIRSipHash64& ) noexcept = default;
	SIRSipHash64& operator=( SIRSipHash64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRSipDetail::siphash24( pBytes, nBytes, nSeed, SIRSipDetail::K1_DOMAIN );
	}

	[[nodiscard]] static uint64_t hashOneShotKeyed( const uint8_t *pBytes, size_t nBytes, uint64_t nK0, uint64_t nK1 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRSipDetail::siphash24( pBytes, nBytes, nK0, nK1 );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// HalfSipHash-2-4 32-bit one-shot policy (64-bit output folded to 32).
class SIRSipHash32 final : public SIRConstHash<SIRSipHash32>
{
public:
	explicit constexpr SIRSipHash32() noexcept = default;
	explicit constexpr SIRSipHash32( const SIRSipHash32& ) noexcept = default;
	explicit constexpr SIRSipHash32( SIRSipHash32&& ) noexcept = default;
	~SIRSipHash32() noexcept = default;
	SIRSipHash32& operator=( const SIRSipHash32& ) noexcept = default;
	SIRSipHash32& operator=( SIRSipHash32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		const uint64_t nHash = SIRSipDetail::halfsiphash24( pBytes, nBytes, nSeed, static_cast<uint32_t>( SIRSipDetail::K1_DOMAIN ) );
		return static_cast<uint32_t>( nHash );
	}

	[[nodiscard]] static uint64_t hashOneShot64( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRSipDetail::halfsiphash24( pBytes, nBytes, nSeed, static_cast<uint32_t>( SIRSipDetail::K1_DOMAIN ) );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

class SIRSipHash64Runtime final : public SIRRuntimeHashAdapter<SIRSipHash64>
{
public:
	explicit SIRSipHash64Runtime( void ) noexcept = default;
};

class SIRSipHash32Runtime final : public SIRRuntimeHashAdapter<SIRSipHash32>
{
public:
	explicit SIRSipHash32Runtime( void ) noexcept = default;
};

#endif // __SIR_SIP_HASH_H__
