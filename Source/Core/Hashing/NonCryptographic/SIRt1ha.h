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

#ifndef __SIR_T1HA_H__
#define __SIR_T1HA_H__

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

// t1ha (Fast Positive SIRHash) by Leonid Yuriev, POSIX-licensed reference port.
// Implements t1ha1 (little-endian) and t1ha2_atonce / t1ha2_atonce128.
// 64-bit output; the 32-bit policy truncates the t1ha2 result.
class SIRt1haDetail final
{
public:
	static constexpr uint64_t PRIME_0 = UINT64_C( 0xEC99BF0D8372CAAB );
	static constexpr uint64_t PRIME_1 = UINT64_C( 0x82434FE90EDCEF39 );
	static constexpr uint64_t PRIME_2 = UINT64_C( 0xD4F06DB99D67BE4B );
	static constexpr uint64_t PRIME_3 = UINT64_C( 0xBD9CACC22C6E9571 );
	static constexpr uint64_t PRIME_4 = UINT64_C( 0x9C06FAF4D023E3AB );
	static constexpr uint64_t PRIME_5 = UINT64_C( 0xC060724A8424F345 );
	static constexpr uint64_t PRIME_6 = UINT64_C( 0xCB5AF53AE3AAAC31 );

	static void mixup64( uint64_t *pnA, uint64_t *pnB, uint64_t nValue, uint64_t nPrime ) noexcept
	{
		const uint64_t nHigh = SIRArithmeticOps::mul64x64High( *pnB + nValue, nPrime );
		*pnA ^= ( *pnB + nValue ) * nPrime;
		*pnB += nHigh;
	}

	static uint64_t tail64( const uint8_t *pBytes, size_t nTail ) noexcept
	{
		// SIRReference tail64 semantics: a full little-endian word when the
		// remaining length is a multiple of 8, otherwise the exact tail bytes.
		const size_t nCount = nTail & 7;
		if ( nCount == 0 ) {
			return SIRMemoryOps::readLittle<uint64_t>( pBytes );
		}
		uint64_t nResult = 0;
		for ( size_t iByte = 0; iByte < nCount; ++iByte ) {
			nResult |= static_cast<uint64_t>( pBytes[iByte] ) << ( iByte * 8 );
		}
		return nResult;
	}

	static uint64_t final64( uint64_t nA, uint64_t nB ) noexcept
	{
		const uint64_t nX = ( nA + SIRBitOps::rotr64( nB, 41 ) ) * PRIME_0;
		const uint64_t nY = ( SIRBitOps::rotr64( nA, 23 ) + nB ) * PRIME_6;
		return SIRArithmeticOps::mul64x64Fold( nX ^ nY, PRIME_5 );
	}

	static void initAB( uint64_t *pnA, uint64_t *pnB, uint64_t nX, uint64_t nY ) noexcept
	{
		*pnA = nX;
		*pnB = nY;
	}

	static void initCD( uint64_t *pnC, uint64_t *pnD, uint64_t nX, uint64_t nY ) noexcept
	{
		*pnC = SIRBitOps::rotr64( nY, 23 ) + ~nX;
		*pnD = ~nY + SIRBitOps::rotr64( nX, 19 );
	}

	static void update2( uint64_t *pnA, uint64_t *pnB, uint64_t *pnC, uint64_t *pnD, const uint8_t *pBytes ) noexcept
	{
		const uint64_t nW0 = SIRMemoryOps::readLittle<uint64_t>( pBytes );
		const uint64_t nW1 = SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 );
		const uint64_t nW2 = SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 );
		const uint64_t nW3 = SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 );

		const uint64_t nD02 = nW0 + SIRBitOps::rotr64( nW2 + *pnD, 56 );
		const uint64_t nC13 = nW1 + SIRBitOps::rotr64( nW3 + *pnC, 19 );
		*pnD ^= *pnB + SIRBitOps::rotr64( nW1, 38 );
		*pnC ^= *pnA + SIRBitOps::rotr64( nW0, 57 );
		*pnB ^= PRIME_6 * ( nC13 + nW2 );
		*pnA ^= PRIME_5 * ( nD02 + nW3 );
	}

	static void squash2( uint64_t *pnA, uint64_t *pnB, uint64_t nC, uint64_t nD ) noexcept
	{
		*pnA ^= PRIME_6 * ( nC + SIRBitOps::rotr64( nD, 23 ) );
		*pnB ^= PRIME_5 * ( SIRBitOps::rotr64( nC, 19 ) + nD );
	}

	static uint64_t final128( uint64_t nA, uint64_t nB, uint64_t nC, uint64_t nD, uint64_t *pnExtra ) noexcept
	{
		mixup64( &nA, &nB, SIRBitOps::rotr64( nC, 41 ) ^ nD, PRIME_0 );
		mixup64( &nB, &nC, SIRBitOps::rotr64( nD, 23 ) ^ nA, PRIME_6 );
		mixup64( &nC, &nD, SIRBitOps::rotr64( nA, 19 ) ^ nB, PRIME_5 );
		mixup64( &nD, &nA, SIRBitOps::rotr64( nB, 31 ) ^ nC, PRIME_4 );
		*pnExtra = nC + nD;
		return nA ^ nB;
	}

	// t1ha2_atonce: 64-bit result.
	static uint64_t t1ha2AtOnce( const void *pData, size_t nLength, uint64_t nSeed ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pData );
		uint64_t nA;
		uint64_t nB;
		initAB( &nA, &nB, nSeed, nLength );

		if ( nLength > 32 ) {
			uint64_t nC;
			uint64_t nD;
			initCD( &nC, &nD, nSeed, nLength );
			const uint8_t *pDetent = pBytes + nLength - 31;
			do {
				update2( &nA, &nB, &nC, &nD, pBytes );
				pBytes += 32;
			} while ( pBytes < pDetent );
			squash2( &nA, &nB, nC, nD );
			nLength &= 31;
		}

		switch ( nLength ) {
		default:
			mixup64( &nA, &nB, SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_4 );
			pBytes += 8;
			// fall through
		case 24:
		case 23:
		case 22:
		case 21:
		case 20:
		case 19:
		case 18:
		case 17:
			mixup64( &nB, &nA, SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_3 );
			pBytes += 8;
			// fall through
		case 16:
		case 15:
		case 14:
		case 13:
		case 12:
		case 11:
		case 10:
		case 9:
			mixup64( &nA, &nB, SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_2 );
			pBytes += 8;
			// fall through
		case 8:
		case 7:
		case 6:
		case 5:
		case 4:
		case 3:
		case 2:
		case 1:
			mixup64( &nB, &nA, tail64( pBytes, nLength & 7 ), PRIME_1 );
			// fall through
		case 0:
			return final64( nA, nB );
		}
	}

	// t1ha2_atonce128: 128-bit result.
	static uint64_t t1ha2AtOnce128( uint64_t *pnExtra, const void *pData, size_t nLength, uint64_t nSeed ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pData );
		uint64_t nA;
		uint64_t nB;
		uint64_t nC;
		uint64_t nD;
		initAB( &nA, &nB, nSeed, nLength );
		initCD( &nC, &nD, nSeed, nLength );

		if ( nLength > 32 ) {
			const uint8_t *pDetent = pBytes + nLength - 31;
			do {
				update2( &nA, &nB, &nC, &nD, pBytes );
				pBytes += 32;
			} while ( pBytes < pDetent );
			nLength &= 31;
		}

		switch ( nLength ) {
		default:
			mixup64( &nA, &nD, SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_4 );
			pBytes += 8;
			// fall through
		case 24:
		case 23:
		case 22:
		case 21:
		case 20:
		case 19:
		case 18:
		case 17:
			mixup64( &nB, &nA, SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_3 );
			pBytes += 8;
			// fall through
		case 16:
		case 15:
		case 14:
		case 13:
		case 12:
		case 11:
		case 10:
		case 9:
			mixup64( &nC, &nB, SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_2 );
			pBytes += 8;
			// fall through
		case 8:
		case 7:
		case 6:
		case 5:
		case 4:
		case 3:
		case 2:
		case 1:
			mixup64( &nD, &nC, tail64( pBytes, nLength & 7 ), PRIME_1 );
			// fall through
		case 0:
			return final128( nA, nB, nC, nD, pnExtra );
		}
	}

	// t1ha1 little-endian: 64-bit result (legacy generator).
	static uint64_t mix64T1( uint64_t nValue, uint64_t nPrime ) noexcept
	{
		nValue *= nPrime;
		return nValue ^ SIRBitOps::rotr64( nValue, 41 );
	}

	static uint64_t finalWeakAvalanche( uint64_t nA, uint64_t nB ) noexcept
	{
		return SIRArithmeticOps::mul64x64Fold( SIRBitOps::rotr64( nA + nB, 17 ), PRIME_4 ) + mix64T1( nA ^ nB, PRIME_0 );
	}

	static uint64_t t1ha1( const void *pData, size_t nLength, uint64_t nSeed ) noexcept
	{
		const uint8_t *pBytes = static_cast<const uint8_t *>( pData );
		uint64_t nA = nSeed;
		uint64_t nB = nLength;

		if ( nLength > 32 ) {
			uint64_t nC = SIRBitOps::rotr64( nLength, 17 ) + nSeed;
			uint64_t nD = nLength ^ SIRBitOps::rotr64( nSeed, 17 );
			const uint8_t *pDetent = pBytes + nLength - 31;
			do {
				const uint64_t nW0 = SIRMemoryOps::readLittle<uint64_t>( pBytes );
				const uint64_t nW1 = SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 );
				const uint64_t nW2 = SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 );
				const uint64_t nW3 = SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 );
				pBytes += 32;

				const uint64_t nD02 = nW0 ^ SIRBitOps::rotr64( nW2 + nD, 17 );
				const uint64_t nC13 = nW1 ^ SIRBitOps::rotr64( nW3 + nC, 17 );
				nD -= nB ^ SIRBitOps::rotr64( nW1, 31 );
				nC += nA ^ SIRBitOps::rotr64( nW0, 41 );
				nB ^= PRIME_0 * ( nC13 + nW2 );
				nA ^= PRIME_1 * ( nD02 + nW3 );
			} while ( pBytes < pDetent );

			nA ^= PRIME_6 * ( SIRBitOps::rotr64( nC, 17 ) + nD );
			nB ^= PRIME_5 * ( nC + SIRBitOps::rotr64( nD, 17 ) );
			nLength &= 31;
		}

		switch ( nLength ) {
		default:
			nB += SIRArithmeticOps::mul64x64Fold( SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_4 );
			pBytes += 8;
			// fall through
		case 24:
		case 23:
		case 22:
		case 21:
		case 20:
		case 19:
		case 18:
		case 17:
			nA += SIRArithmeticOps::mul64x64Fold( SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_3 );
			pBytes += 8;
			// fall through
		case 16:
		case 15:
		case 14:
		case 13:
		case 12:
		case 11:
		case 10:
		case 9:
			nB += SIRArithmeticOps::mul64x64Fold( SIRMemoryOps::readLittle<uint64_t>( pBytes ), PRIME_2 );
			pBytes += 8;
			// fall through
		case 8:
		case 7:
		case 6:
		case 5:
		case 4:
		case 3:
		case 2:
		case 1:
			nA += SIRArithmeticOps::mul64x64Fold( tail64( pBytes, nLength & 7 ), PRIME_1 );
			// fall through
		case 0:
			return finalWeakAvalanche( nA, nB );
		}
	}
};

// t1ha2 at-once 64-bit one-shot policy.
class SIRt1ha2_64 final : public SIRConstHash<SIRt1ha2_64>
{
public:
	explicit constexpr SIRt1ha2_64() noexcept = default;
	explicit constexpr SIRt1ha2_64( const SIRt1ha2_64& ) noexcept = default;
	explicit constexpr SIRt1ha2_64( SIRt1ha2_64&& ) noexcept = default;
	~SIRt1ha2_64() noexcept = default;
	SIRt1ha2_64& operator=( const SIRt1ha2_64& ) noexcept = default;
	SIRt1ha2_64& operator=( SIRt1ha2_64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRt1haDetail::t1ha2AtOnce( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// t1ha2 at-once 128-bit policy; hashBytes returns the primary 64-bit result.
class SIRt1ha2_128 final : public SIRConstHash<SIRt1ha2_128>
{
public:
	explicit constexpr SIRt1ha2_128() noexcept = default;
	explicit constexpr SIRt1ha2_128( const SIRt1ha2_128& ) noexcept = default;
	explicit constexpr SIRt1ha2_128( SIRt1ha2_128&& ) noexcept = default;
	~SIRt1ha2_128() noexcept = default;
	SIRt1ha2_128& operator=( const SIRt1ha2_128& ) noexcept = default;
	SIRt1ha2_128& operator=( SIRt1ha2_128&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot128( uint64_t *pnExtra, const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRt1haDetail::t1ha2AtOnce128( pnExtra, pBytes, nBytes, nSeed );
	}

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		uint64_t nExtra;
		return hashOneShot128( &nExtra, pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// t1ha1 little-endian legacy policy.
class SIRt1ha1_64 final : public SIRConstHash<SIRt1ha1_64>
{
public:
	explicit constexpr SIRt1ha1_64() noexcept = default;
	explicit constexpr SIRt1ha1_64( const SIRt1ha1_64& ) noexcept = default;
	explicit constexpr SIRt1ha1_64( SIRt1ha1_64&& ) noexcept = default;
	~SIRt1ha1_64() noexcept = default;
	SIRt1ha1_64& operator=( const SIRt1ha1_64& ) noexcept = default;
	SIRt1ha1_64& operator=( SIRt1ha1_64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		return SIRt1haDetail::t1ha1( pBytes, nBytes, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// 32-bit t1ha policy: truncates the t1ha2 64-bit result (no reference 32-bit
// form exists in the t1ha2 generator).
class SIRt1ha2_32 final : public SIRConstHash<SIRt1ha2_32>
{
public:
	explicit constexpr SIRt1ha2_32() noexcept = default;
	explicit constexpr SIRt1ha2_32( const SIRt1ha2_32& ) noexcept = default;
	explicit constexpr SIRt1ha2_32( SIRt1ha2_32&& ) noexcept = default;
	~SIRt1ha2_32() noexcept = default;
	SIRt1ha2_32& operator=( const SIRt1ha2_32& ) noexcept = default;
	SIRt1ha2_32& operator=( SIRt1ha2_32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		uint64_t nExtra;
		const uint64_t nHash = SIRt1haDetail::t1ha2AtOnce128( &nExtra, pBytes, nBytes, nSeed );
		return static_cast<uint32_t>( ( nHash ^ nExtra ) >> 32 );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRt1ha2_64Runtime final : public SIRRuntimeHashAdapter<SIRt1ha2_64>
{
public:
	explicit SIRt1ha2_64Runtime( void ) noexcept = default;
};

class SIRt1ha2_32Runtime final : public SIRRuntimeHashAdapter<SIRt1ha2_32>
{
public:
	explicit SIRt1ha2_32Runtime( void ) noexcept = default;
};

#endif // __SIR_T1HA_H__
