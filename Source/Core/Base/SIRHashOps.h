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

#ifndef __SIR_HASH_OPS_H__
#define __SIR_HASH_OPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <stdint.h>
#include <stddef.h>

class SIRHashOps final
{
public:
	static constexpr uint64_t FNV64_SEED = UINT64_C( 14695981039346656037 );
	static constexpr uint64_t FNV64_PRIME = UINT64_C( 1099511628211 );
	static constexpr uint32_t FNV32_SEED = UINT32_C( 2166136261 );
	static constexpr uint32_t FNV32_PRIME = UINT32_C( 16777619 );
	static constexpr uint64_t INTEGER_MULTIPLIER = UINT64_C( 0xd6e8feb86659fd93 );

	static constexpr uint64_t fnv64Append( uint64_t nHash, uint8_t nByte ) noexcept
	{
		return ( nHash ^ nByte ) * FNV64_PRIME;
	}

	static constexpr uint32_t fnv32Append( uint32_t nHash, uint8_t nByte ) noexcept
	{
		return ( nHash ^ nByte ) * FNV32_PRIME;
	}

	template <typename Byte>
	static constexpr uint32_t fnv32( const Byte *pBytes, size_t nBytes, uint32_t nSeed = FNV32_SEED ) noexcept
	{
		for ( size_t i = 0; i < nBytes; ++i ) {
			nSeed = fnv32Append( nSeed, static_cast<uint8_t>( pBytes[i] ) );
		}
		return nSeed;
	}

	template <typename Byte>
	static constexpr uint64_t fnv64( const Byte *pBytes, size_t nBytes, uint64_t nSeed = FNV64_SEED ) noexcept
	{
		for ( size_t i = 0; i < nBytes; ++i ) {
			nSeed = fnv64Append( nSeed, static_cast<uint8_t>( pBytes[i] ) );
		}
		return nSeed;
	}

	static constexpr uint64_t fnv64CString( const char *pText ) noexcept
	{
		uint64_t nHash = FNV64_SEED;
		for ( size_t i = 0; pText[i] != '\0'; ++i ) {
			nHash = fnv64Append( nHash, static_cast<uint8_t>( pText[i] ) );
		}
		return nHash;
	}

	static void fnv64Four( const char *const *pInputs, size_t nBytes, uint64_t *pHashes ) noexcept
	{
		for ( size_t i = 0; i < nBytes; ++i ) {
			for ( uint32_t iLane = 0; iLane < 4; ++iLane ) {
				pHashes[iLane] = fnv64Append( pHashes[iLane], static_cast<uint8_t>( pInputs[iLane][i] ) );
			}
		}
	}

	static constexpr uint8_t bytePair( uint8_t nFirst, uint8_t nSecond ) noexcept
	{
		return static_cast<uint8_t>( uint32_t( nFirst ) * 9u + nSecond );
	}

	static constexpr uint64_t combineResource( uint64_t nLow, uint64_t nHigh ) noexcept
	{
		return splitMixFinal( nLow ^ ( nHigh * UINT64_C( 0x9e3779b97f4a7c15 ) ) );
	}

	static constexpr uint64_t saltedSplitMix( uint64_t nHash, uint32_t nDisplacement ) noexcept
	{
		return splitMixFinal( nHash + UINT64_C( 0x9e3779b97f4a7c15 ) * nDisplacement );
	}

	static constexpr uint32_t saltedMultiplyHigh( uint32_t nHash, uint64_t nSalt ) noexcept
	{
		return static_cast<uint32_t>( ( static_cast<uint64_t>( nHash ) * nSalt ) >> 32 );
	}

	static constexpr uint64_t multiply( uint64_t nKey ) noexcept
	{
		return nKey * INTEGER_MULTIPLIER;
	}

	template <uint32_t BITS, typename T>
	static constexpr uint8_t highFingerprint( T nHash ) noexcept
	{
		static_assert( BITS > 0 && BITS <= 8 && BITS <= sizeof( T ) * 8, "Invalid fingerprint width" );
		return static_cast<uint8_t>( nHash >> ( sizeof( T ) * 8 - BITS ) );
	}

	// Polynomial hash used for composable sequence summaries.
	static constexpr uint64_t rollingAppend( uint64_t nHash, uint8_t nByte ) noexcept
	{
		return nHash * FNV64_PRIME + nByte + 1;
	}

	static constexpr uint64_t rollingCombine( uint64_t nLeft, uint64_t nRight, uint32_t nRightBytes ) noexcept
	{
		uint64_t nFactor = FNV64_PRIME;
		uint64_t nPower = 1;
		while ( nRightBytes != 0 ) {
			if ( ( nRightBytes & 1u ) != 0 ) {
				nPower *= nFactor;
			}
			nRightBytes >>= 1;
			nFactor *= nFactor;
		}
		return nLeft * nPower + nRight;
	}

	static constexpr uint64_t spatialCoordinates( uint32_t nX, uint32_t nY, uint32_t nZ ) noexcept
	{
		return singleMultiply( uint64_t( nX ) * UINT64_C( 0x9e3779b185ebca87 ) ^ uint64_t( nY ) * UINT64_C( 0xc2b2ae3d27d4eb4f ) ^
							   uint64_t( nZ ) * UINT64_C( 0x165667b19e3779f9 ) );
	}

	static constexpr uint64_t singleMultiply( uint64_t nKey ) noexcept
	{
		nKey ^= nKey >> 32;
		nKey = multiply( nKey );
		return nKey ^ ( nKey >> 32 );
	}

	static constexpr uint8_t foldedFingerprint( size_t nHash ) noexcept
	{
		return static_cast<uint8_t>( ( nHash ^ ( nHash >> 7 ) ^ ( nHash >> 14 ) ) & 0x7fu ) + 1u;
	}

	static constexpr uint64_t splitMixFinal( uint64_t nKey ) noexcept
	{
		nKey = ( nKey ^ ( nKey >> 30 ) ) * UINT64_C( 0xbf58476d1ce4e5b9 );
		nKey = ( nKey ^ ( nKey >> 27 ) ) * UINT64_C( 0x94d049bb133111eb );
		return nKey ^ ( nKey >> 31 );
	}

	static constexpr uint64_t doubleMultiply( uint64_t nKey ) noexcept
	{
		nKey = multiply( nKey ^ ( nKey >> 32 ) );
		nKey = multiply( nKey ^ ( nKey >> 32 ) );
		return nKey ^ ( nKey >> 32 );
	}

	static constexpr uint64_t murmurPrefix( uint64_t nValue ) noexcept
	{
		nValue ^= nValue >> 33;
		nValue *= UINT64_C( 0xff51afd7ed558ccd );
		return nValue ^ ( nValue >> 33 );
	}

	static constexpr uint64_t murmurFinal( uint64_t nValue ) noexcept
	{
		nValue = murmurPrefix( nValue ) * UINT64_C( 0xc4ceb9fe1a85ec53 );
		return nValue ^ ( nValue >> 33 );
	}

	static constexpr uint32_t murmurFinal32( uint32_t nHash ) noexcept
	{
		nHash ^= nHash >> 16;
		nHash *= UINT32_C( 0x85ebca6b );
		nHash ^= nHash >> 13;
		nHash *= UINT32_C( 0xc2b2ae35 );
		return nHash ^ ( nHash >> 16 );
	}

	// TinyLFU's existing final XOR uses the pre-multiplication value.
	static constexpr uint64_t tinyLFUMix( uint64_t nValue ) noexcept
	{
		nValue = murmurPrefix( nValue );
		return nValue * UINT64_C( 0xc4ceb9fe1a85ec53 ) ^ ( nValue >> 33 );
	}

	static constexpr uint8_t fingerprint( size_t nMixed ) noexcept
	{
		return static_cast<uint8_t>( 0x80u | highFingerprint<7>( nMixed ) );
	}
};
#endif // __SIR_HASH_OPS_H__
