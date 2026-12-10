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

#ifndef __SIR_MURMUR_HASH3_H__
#define __SIR_MURMUR_HASH3_H__

#include <Core/Algorithms/SIRBitOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIRPCH.h>
#include <Core/Hashing/SIRHashOps.h>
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

// MurmurHash3 x86_32 and x64_64. Bit-exact with the reference SMHasher
// implementations; little-endian defined.
class SIRMurmurDetail final
{
public:
	static constexpr uint32_t C1_32 = UINT32_C( 0xcc9e2d51 );
	static constexpr uint32_t C2_32 = UINT32_C( 0x1b873593 );

	static constexpr uint64_t C1_64 = UINT64_C( 0x87c37b91114253d5 );
	static constexpr uint64_t C2_64 = UINT64_C( 0x4cf5ad432745937f );

	static uint32_t x86_32( const void *pKey, size_t nLen, uint32_t nSeed ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pKey );
		const size_t nBlocks = nLen / 4;
		uint32_t nHash = nSeed;

		for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
			uint32_t nK = SIRMemoryOps::readLittle<uint32_t>( pBytes );
			pBytes += 4;
			nK *= C1_32;
			nK = SIRBitOps::rotl32( nK, 15 );
			nK *= C2_32;

			nHash ^= nK;
			nHash = SIRBitOps::rotl32( nHash, 13 );
			nHash = nHash * 5 + UINT32_C( 0xe6546b64 );
		}

		const uint8_t *pTail = pBytes + nBlocks * 4;
		uint32_t nK = 0;
		switch ( nLen & 3 ) {
		case 3:
			nK ^= static_cast<uint32_t>( pTail[2] ) << 16;
			// fall through
		case 2:
			nK ^= static_cast<uint32_t>( pTail[1] ) << 8;
			// fall through
		case 1:
			nK ^= static_cast<uint32_t>( pTail[0] );
			nK *= C1_32;
			nK = SIRBitOps::rotl32( nK, 15 );
			nK *= C2_32;
			nHash ^= nK;
		default:
			break;
		}

		nHash ^= static_cast<uint32_t>( nLen );
		nHash = SIRHashOps::murmurFinal32( nHash );
		return nHash;
	}

	static uint64_t x64_64( const void *pKey, size_t nLen, uint64_t nSeed ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pKey );
		const size_t nBlocks = nLen / 16;
		uint64_t nHash = nSeed;
		uint64_t nHash2 = nSeed;

		for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
			uint64_t nK1 = SIRMemoryOps::readLittle<uint64_t>( pBytes );
			pBytes += 8;
			uint64_t nK2 = SIRMemoryOps::readLittle<uint64_t>( pBytes );
			pBytes += 8;

			nK1 *= C1_64;
			nK1 = SIRBitOps::rotl64( nK1, 31 );
			nK1 *= C2_64;
			nHash ^= nK1;

			nHash = SIRBitOps::rotl64( nHash, 27 );
			nHash += nHash2;
			nHash = nHash * 5 + UINT64_C( 0x52dce729 );

			nK2 *= C2_64;
			nK2 = SIRBitOps::rotl64( nK2, 33 );
			nK2 *= C1_64;
			nHash2 ^= nK2;

			nHash2 = SIRBitOps::rotl64( nHash2, 31 );
			nHash2 += nHash;
			nHash2 = nHash2 * 5 + UINT64_C( 0x38495ab5 );
		}

		const uint8_t *pTail = pBytes + nBlocks * 16;
		uint64_t nK1 = 0;
		uint64_t nK2 = 0;
		switch ( nLen & 15 ) {
		case 15:
			nK2 ^= static_cast<uint64_t>( pTail[14] ) << 48;
			// fall through
		case 14:
			nK2 ^= static_cast<uint64_t>( pTail[13] ) << 40;
			// fall through
		case 13:
			nK2 ^= static_cast<uint64_t>( pTail[12] ) << 32;
			// fall through
		case 12:
			nK2 ^= static_cast<uint64_t>( pTail[11] ) << 24;
			// fall through
		case 11:
			nK2 ^= static_cast<uint64_t>( pTail[10] ) << 16;
			// fall through
		case 10:
			nK2 ^= static_cast<uint64_t>( pTail[9] ) << 8;
			// fall through
		case 9:
			nK2 ^= static_cast<uint64_t>( pTail[8] );
			nK2 *= C2_64;
			nK2 = SIRBitOps::rotl64( nK2, 33 );
			nK2 *= C1_64;
			nHash2 ^= nK2;
			// fall through
		case 8:
			nK1 ^= static_cast<uint64_t>( pTail[7] ) << 56;
			// fall through
		case 7:
			nK1 ^= static_cast<uint64_t>( pTail[6] ) << 48;
			// fall through
		case 6:
			nK1 ^= static_cast<uint64_t>( pTail[5] ) << 40;
			// fall through
		case 5:
			nK1 ^= static_cast<uint64_t>( pTail[4] ) << 32;
			// fall through
		case 4:
			nK1 ^= static_cast<uint64_t>( pTail[3] ) << 24;
			// fall through
		case 3:
			nK1 ^= static_cast<uint64_t>( pTail[2] ) << 16;
			// fall through
		case 2:
			nK1 ^= static_cast<uint64_t>( pTail[1] ) << 8;
			// fall through
		case 1:
			nK1 ^= static_cast<uint64_t>( pTail[0] );
			nK1 *= C1_64;
			nK1 = SIRBitOps::rotl64( nK1, 31 );
			nK1 *= C2_64;
			nHash ^= nK1;
		default:
			break;
		}

		nHash ^= static_cast<uint64_t>( nLen );
		nHash2 ^= static_cast<uint64_t>( nLen );
		nHash += nHash2;
		nHash2 += nHash;
		nHash = SIRHashOps::murmurFinal( nHash );
		nHash2 = SIRHashOps::murmurFinal( nHash2 );
		nHash += nHash2;
		nHash2 += nHash;
		return nHash ^ nHash2;
	}
};

// MurmurHash3 x86_32 one-shot policy.
class SIRMurmurHash3_32 final : public SIRConstHash<SIRMurmurHash3_32>
{
public:
	explicit constexpr SIRMurmurHash3_32() noexcept = default;
	explicit constexpr SIRMurmurHash3_32( const SIRMurmurHash3_32& ) noexcept = default;
	explicit constexpr SIRMurmurHash3_32( SIRMurmurHash3_32&& ) noexcept = default;
	~SIRMurmurHash3_32() noexcept = default;
	SIRMurmurHash3_32& operator=( const SIRMurmurHash3_32& ) noexcept = default;
	SIRMurmurHash3_32& operator=( SIRMurmurHash3_32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRMurmurDetail::x86_32( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// MurmurHash3 x64_64 one-shot policy (64-bit output).
class SIRMurmurHash3_64 final : public SIRConstHash<SIRMurmurHash3_64>
{
public:
	explicit constexpr SIRMurmurHash3_64() noexcept = default;
	explicit constexpr SIRMurmurHash3_64( const SIRMurmurHash3_64& ) noexcept = default;
	explicit constexpr SIRMurmurHash3_64( SIRMurmurHash3_64&& ) noexcept = default;
	~SIRMurmurHash3_64() noexcept = default;
	SIRMurmurHash3_64& operator=( const SIRMurmurHash3_64& ) noexcept = default;
	SIRMurmurHash3_64& operator=( SIRMurmurHash3_64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRMurmurDetail::x64_64( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRMurmurHash3_32Runtime final : public SIRRuntimeHashAdapter<SIRMurmurHash3_32>
{
public:
	explicit SIRMurmurHash3_32Runtime( void ) noexcept = default;
};

class SIRMurmurHash3_64Runtime final : public SIRRuntimeHashAdapter<SIRMurmurHash3_64>
{
public:
	explicit SIRMurmurHash3_64Runtime( void ) noexcept = default;
};

#endif // __SIR_MURMUR_HASH3_H__
