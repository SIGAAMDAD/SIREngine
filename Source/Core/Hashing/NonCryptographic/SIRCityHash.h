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

#ifndef __SIR_CITY_HASH_H__
#define __SIR_CITY_HASH_H__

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

// CityHash 64-bit and 32-bit (Google, little-endian). Bit-exact with the
// reference city.cc release; the seeded form uses CityHash64WithSeed.
class SIRCityHashDetail final
{
public:
	static constexpr uint64_t K0 = UINT64_C( 0xc3a5c85c97cb3127 );
	static constexpr uint64_t K1 = UINT64_C( 0xb492b66fbe98f273 );
	static constexpr uint64_t K2 = UINT64_C( 0x9ae16a3b2f90404f );

	static constexpr uint32_t C1 = UINT32_C( 0xcc9e2d51 );
	static constexpr uint32_t C2 = UINT32_C( 0x1b873593 );

	static uint64_t shiftMix( uint64_t nValue ) noexcept
	{
		return nValue ^ ( nValue >> 47 );
	}

	static uint64_t hashLen16( uint64_t nU, uint64_t nV ) noexcept
	{
		return hashLen16Mul( nU, nV, UINT64_C( 0x9ddfea08eb382d69 ) );
	}

	static uint64_t hashLen16Mul( uint64_t nU, uint64_t nV, uint64_t nMul ) noexcept
	{
		uint64_t nA = ( nU ^ nV ) * nMul;
		nA ^= ( nA >> 47 );
		uint64_t nB = ( nV ^ nA ) * nMul;
		nB ^= ( nB >> 47 );
		nB *= nMul;
		return nB;
	}

	static uint64_t hashLen0to16( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		if ( nLen >= 8 ) {
			const uint64_t nMul = K2 + nLen * 2;
			const uint64_t nA = SIRMemoryOps::readLittle<uint64_t>( pBytes ) + K2;
			const uint64_t nB = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 8 );
			const uint64_t nC = SIRBitOps::rotr64( nB, 37 ) * nMul + nA;
			const uint64_t nD = ( SIRBitOps::rotr64( nA, 25 ) + nB ) * nMul;
			return hashLen16Mul( nC, nD, nMul );
		}
		if ( nLen >= 4 ) {
			const uint64_t nMul = K2 + nLen * 2;
			const uint64_t nA = SIRMemoryOps::readLittle<uint32_t>( pBytes );
			return hashLen16Mul( nLen + ( nA << 3 ), SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 4 ), nMul );
		}
		if ( nLen > 0 ) {
			const uint8_t nA = pBytes[0];
			const uint8_t nB = pBytes[nLen >> 1];
			const uint8_t nC = pBytes[nLen - 1];
			const uint32_t nY = static_cast<uint32_t>( nA ) + ( static_cast<uint32_t>( nB ) << 8 );
			const uint32_t nZ = static_cast<uint32_t>( nLen ) + ( static_cast<uint32_t>( nC ) << 2 );
			return shiftMix( nY * K2 ^ nZ * K0 ) * K2;
		}
		return K2;
	}

	static uint64_t hashLen17to32( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		const uint64_t nMul = K2 + nLen * 2;
		const uint64_t nA = SIRMemoryOps::readLittle<uint64_t>( pBytes ) * K1;
		const uint64_t nB = SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 );
		const uint64_t nC = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 8 ) * nMul;
		const uint64_t nD = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 16 ) * K2;
		return hashLen16Mul( SIRBitOps::rotr64( nA + nB, 43 ) + SIRBitOps::rotr64( nC, 30 ) + nD, nA + SIRBitOps::rotr64( nB + K2, 18 ) + nC, nMul );
	}

	static void weakHashLen32WithSeeds(
		uint64_t nW,
		uint64_t nX,
		uint64_t nY,
		uint64_t nZ,
		uint64_t nA,
		uint64_t nB,
		uint64_t *pnFirst,
		uint64_t *pnSecond
	) noexcept
	{
		nA += nW;
		nB = SIRBitOps::rotr64( nB + nA + nZ, 21 );
		const uint64_t nC = nA;
		nA += nX;
		nA += nY;
		nB += SIRBitOps::rotr64( nA, 44 );
		*pnFirst = nA + nZ;
		*pnSecond = nB + nC;
	}

	static void weakHashLen32WithSeeds( const uint8_t *pBytes, uint64_t nA, uint64_t nB, uint64_t *pnFirst, uint64_t *pnSecond ) noexcept
	{
		weakHashLen32WithSeeds(
			SIRMemoryOps::readLittle<uint64_t>( pBytes ),
			SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 ),
			SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 ),
			SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 ),
			nA,
			nB,
			pnFirst,
			pnSecond
		);
	}

	static uint64_t hashLen33to64( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		const uint64_t nMul = K2 + nLen * 2;
		uint64_t nA = SIRMemoryOps::readLittle<uint64_t>( pBytes ) * K2;
		uint64_t nB = SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 );
		const uint64_t nC = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 24 );
		const uint64_t nD = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 32 );
		const uint64_t nE = SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 ) * K2;
		const uint64_t nF = SIRMemoryOps::readLittle<uint64_t>( pBytes + 24 ) * 9;
		const uint64_t nG = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 8 );
		const uint64_t nH = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 16 ) * nMul;
		const uint64_t nU = SIRBitOps::rotr64( nA + nG, 43 ) + ( SIRBitOps::rotr64( nB, 30 ) + nC ) * 9;
		const uint64_t nV = ( ( nA + nG ) ^ nD ) + nF + 1;
		const uint64_t nW = SIRBitOps::bswap64( ( nU + nV ) * nMul ) + nH;
		const uint64_t nX = SIRBitOps::rotr64( nE + nF, 42 ) + nC;
		const uint64_t nY = ( SIRBitOps::bswap64( ( nV + nW ) * nMul ) + nG ) * nMul;
		const uint64_t nZ = nE + nF + nC;
		nA = SIRBitOps::bswap64( ( nX + nZ ) * nMul + nY ) + nB;
		nB = shiftMix( ( nZ + nA ) * nMul + nD + nH ) * nMul;
		return nB + nX;
	}

	static uint64_t cityHash64( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		if ( nLen <= 32 ) {
			if ( nLen <= 16 ) {
				return hashLen0to16( pBytes, nLen );
			}
			return hashLen17to32( pBytes, nLen );
		}
		if ( nLen <= 64 ) {
			return hashLen33to64( pBytes, nLen );
		}

		uint64_t nX = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 40 );
		uint64_t nY = SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 16 ) + SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 56 );
		uint64_t nZ =
			hashLen16Mul( SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 48 ) + nLen, SIRMemoryOps::readLittle<uint64_t>( pBytes + nLen - 24 ), K1 );
		uint64_t nV0;
		uint64_t nV1;
		uint64_t nW0;
		uint64_t nW1;
		weakHashLen32WithSeeds( pBytes + nLen - 64, nLen, nZ, &nV0, &nV1 );
		weakHashLen32WithSeeds( pBytes + nLen - 32, nY + K1, nX, &nW0, &nW1 );
		nX = nX * K1 + SIRMemoryOps::readLittle<uint64_t>( pBytes );

		nLen = ( nLen - 1 ) & ~static_cast<size_t>( 63 );
		do {
			nX = SIRBitOps::rotr64( nX + nY + nV0 + SIRMemoryOps::readLittle<uint64_t>( pBytes + 8 ), 37 ) * K1;
			nY = SIRBitOps::rotr64( nY + nV1 + SIRMemoryOps::readLittle<uint64_t>( pBytes + 48 ), 42 ) * K1;
			nX ^= nW1;
			nY += nV0 + SIRMemoryOps::readLittle<uint64_t>( pBytes + 40 );
			nZ = SIRBitOps::rotr64( nZ + nW0, 33 ) * K1;
			weakHashLen32WithSeeds( pBytes, nV1 * K1, nX + nW0, &nV0, &nV1 );
			weakHashLen32WithSeeds( pBytes + 32, nZ + nW1, nY + SIRMemoryOps::readLittle<uint64_t>( pBytes + 16 ), &nW0, &nW1 );
			uint64_t nSwap = nZ;
			nZ = nX;
			nX = nSwap;
			pBytes += 64;
			nLen -= 64;
		} while ( nLen != 0 );
		return hashLen16( hashLen16( nV0, nW0 ) + shiftMix( nY ) * K1 + nZ, hashLen16( nV1, nW1 ) + nX );
	}

	static uint64_t cityHash64WithSeeds( const uint8_t *pBytes, size_t nLen, uint64_t nSeed0, uint64_t nSeed1 ) noexcept
	{
		return hashLen16( cityHash64( pBytes, nLen ) - nSeed0, nSeed1 );
	}

	static uint32_t mur32( uint32_t nA, uint32_t nH ) noexcept
	{
		nA *= C1;
		nA = SIRBitOps::rotr32( nA, 17 );
		nA *= C2;
		nH ^= nA;
		nH = SIRBitOps::rotr32( nH, 19 );
		return nH * 5 + UINT32_C( 0xe6546b64 );
	}

	static void permute3( uint32_t *pnA, uint32_t *pnB, uint32_t *pnC ) noexcept
	{
		uint32_t nSwap = *pnA;
		*pnA = *pnB;
		*pnB = *pnC;
		*pnC = nSwap;
	}

	static uint32_t hash32Len13to24( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		const uint32_t nA = SIRMemoryOps::readLittle<uint32_t>( pBytes - 4 + ( nLen >> 1 ) );
		const uint32_t nB = SIRMemoryOps::readLittle<uint32_t>( pBytes + 4 );
		const uint32_t nC = SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 8 );
		const uint32_t nD = SIRMemoryOps::readLittle<uint32_t>( pBytes + ( nLen >> 1 ) );
		const uint32_t nE = SIRMemoryOps::readLittle<uint32_t>( pBytes );
		const uint32_t nF = SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 4 );
		const uint32_t nH = static_cast<uint32_t>( nLen );
		return SIRHashOps::murmurFinal32( mur32( nF, mur32( nE, mur32( nD, mur32( nC, mur32( nB, mur32( nA, nH ) ) ) ) ) ) );
	}

	static uint32_t hash32Len0to4( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		uint32_t nB = 0;
		uint32_t nC = 9;
		for ( size_t iByte = 0; iByte < nLen; ++iByte ) {
			const int8_t nValue = static_cast<int8_t>( pBytes[iByte] );
			nB = nB * C1 + static_cast<uint32_t>( nValue );
			nC ^= nB;
		}
		return SIRHashOps::murmurFinal32( mur32( nB, mur32( static_cast<uint32_t>( nLen ), nC ) ) );
	}

	static uint32_t hash32Len5to12( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		uint32_t nA = static_cast<uint32_t>( nLen );
		uint32_t nB = nA * 5;
		uint32_t nC = 9;
		uint32_t nD = nB;
		nA += SIRMemoryOps::readLittle<uint32_t>( pBytes );
		nB += SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 4 );
		nC += SIRMemoryOps::readLittle<uint32_t>( pBytes + ( ( nLen >> 1 ) & 4 ) );
		return SIRHashOps::murmurFinal32( mur32( nC, mur32( nB, mur32( nA, nD ) ) ) );
	}

	static uint32_t cityHash32( const uint8_t *pBytes, size_t nLen ) noexcept
	{
		if ( nLen <= 24 ) {
			return nLen <= 12 ? ( nLen <= 4 ? hash32Len0to4( pBytes, nLen ) : hash32Len5to12( pBytes, nLen ) ) : hash32Len13to24( pBytes, nLen );
		}

		// len > 24
		uint32_t nH = static_cast<uint32_t>( nLen );
		uint32_t nG = C1 * nH;
		uint32_t nF = nG;
		uint32_t nA0 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 4 ) * C1, 17 ) * C2;
		uint32_t nA1 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 8 ) * C1, 17 ) * C2;
		uint32_t nA2 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 16 ) * C1, 17 ) * C2;
		uint32_t nA3 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 12 ) * C1, 17 ) * C2;
		uint32_t nA4 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + nLen - 20 ) * C1, 17 ) * C2;
		nH ^= nA0;
		nH = SIRBitOps::rotr32( nH, 19 );
		nH = nH * 5 + UINT32_C( 0xe6546b64 );
		nH ^= nA2;
		nH = SIRBitOps::rotr32( nH, 19 );
		nH = nH * 5 + UINT32_C( 0xe6546b64 );
		nG ^= nA1;
		nG = SIRBitOps::rotr32( nG, 19 );
		nG = nG * 5 + UINT32_C( 0xe6546b64 );
		nG ^= nA3;
		nG = SIRBitOps::rotr32( nG, 19 );
		nG = nG * 5 + UINT32_C( 0xe6546b64 );
		nF += nA4;
		nF = SIRBitOps::rotr32( nF, 19 );
		nF = nF * 5 + UINT32_C( 0xe6546b64 );
		size_t nIters = ( nLen - 1 ) / 20;
		do {
			uint32_t nB0 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes ) * C1, 17 ) * C2;
			uint32_t nB1 = SIRMemoryOps::readLittle<uint32_t>( pBytes + 4 );
			uint32_t nB2 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + 8 ) * C1, 17 ) * C2;
			uint32_t nB3 = SIRBitOps::rotr32( SIRMemoryOps::readLittle<uint32_t>( pBytes + 12 ) * C1, 17 ) * C2;
			uint32_t nB4 = SIRMemoryOps::readLittle<uint32_t>( pBytes + 16 );
			nH ^= nB0;
			nH = SIRBitOps::rotr32( nH, 18 );
			nH = nH * 5 + UINT32_C( 0xe6546b64 );
			nF += nB1;
			nF = SIRBitOps::rotr32( nF, 19 );
			nF = nF * C1;
			nG += nB2;
			nG = SIRBitOps::rotr32( nG, 18 );
			nG = nG * 5 + UINT32_C( 0xe6546b64 );
			nH ^= nB3 + nB1;
			nH = SIRBitOps::rotr32( nH, 19 );
			nH = nH * 5 + UINT32_C( 0xe6546b64 );
			nG ^= nB4;
			nG = SIRBitOps::bswap32( nG ) * 5;
			nH += nB4 * 5;
			nH = SIRBitOps::bswap32( nH );
			nF += nB0;
			permute3( &nF, &nH, &nG );
			pBytes += 20;
		} while ( --nIters != 0 );
		nG = SIRBitOps::rotr32( nG, 11 ) * C1;
		nG = SIRBitOps::rotr32( nG, 17 ) * C1;
		nF = SIRBitOps::rotr32( nF, 11 ) * C1;
		nF = SIRBitOps::rotr32( nF, 17 ) * C1;
		nH = SIRBitOps::rotr32( nH + nG, 19 );
		nH = nH * 5 + UINT32_C( 0xe6546b64 );
		nH = SIRBitOps::rotr32( nH, 17 ) * C1;
		nH = SIRBitOps::rotr32( nH + nF, 19 );
		nH = nH * 5 + UINT32_C( 0xe6546b64 );
		nH = SIRBitOps::rotr32( nH, 17 ) * C1;
		return nH;
	}
};

// CityHash 64-bit one-shot policy (seeded via CityHash64WithSeed).
class SIRCityHash64 final : public SIRConstHash<SIRCityHash64>
{
public:
	explicit constexpr SIRCityHash64() noexcept = default;
	explicit constexpr SIRCityHash64( const SIRCityHash64& ) noexcept = default;
	explicit constexpr SIRCityHash64( SIRCityHash64&& ) noexcept = default;
	~SIRCityHash64() noexcept = default;
	SIRCityHash64& operator=( const SIRCityHash64& ) noexcept = default;
	SIRCityHash64& operator=( SIRCityHash64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		if ( nSeed == 0 ) {
			return SIRCityHashDetail::cityHash64( pBytes, nBytes );
		}
		return SIRCityHashDetail::cityHash64WithSeeds( pBytes, nBytes, SIRCityHashDetail::K2, nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

// CityHash 32-bit one-shot policy (unseeded; CityHash32 has no seed form).
class SIRCityHash32 final : public SIRConstHash<SIRCityHash32>
{
public:
	explicit constexpr SIRCityHash32() noexcept = default;
	explicit constexpr SIRCityHash32( const SIRCityHash32& ) noexcept = default;
	explicit constexpr SIRCityHash32( SIRCityHash32&& ) noexcept = default;
	~SIRCityHash32() noexcept = default;
	SIRCityHash32& operator=( const SIRCityHash32& ) noexcept = default;
	SIRCityHash32& operator=( SIRCityHash32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
		const uint32_t nHash = SIRCityHashDetail::cityHash32( pBytes, nBytes );
		return nSeed == 0 ? nHash : nHash ^ SIRHashOps::murmurFinal32( nSeed );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

class SIRCityHash64Runtime final : public SIRRuntimeHashAdapter<SIRCityHash64>
{
public:
	explicit SIRCityHash64Runtime( void ) noexcept = default;
};

class SIRCityHash32Runtime final : public SIRRuntimeHashAdapter<SIRCityHash32>
{
public:
	explicit SIRCityHash32Runtime( void ) noexcept = default;
};

#endif // __SIR_CITY_HASH_H__
