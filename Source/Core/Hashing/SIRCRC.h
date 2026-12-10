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

#ifndef __SIR_CRC_H__
#define __SIR_CRC_H__

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Hashing/SIRConstHash.h>
#include <Core/Hashing/SIRHash.h>
#include <stddef.h>
#include <stdint.h>

// CRC-32 (IEEE 802.3, reflected, poly 0xEDB88320), CRC-32C (Castagnoli,
// reflected, poly 0x82F63B78) and CRC-64/XZ (reflected, poly 0x42F0E1EBA9EA3693).
// Slice-by-8 table-driven implementation; constant-evaluable via the policy.
namespace SIRCRCDetail
{
template <uint32_t nPolynomial>
struct SIRSCRC32Table
{
	uint32_t nTable[8][256];

	constexpr SIRSCRC32Table() noexcept
		: nTable{}
	{
		for ( uint32_t iByte = 0; iByte < 256; ++iByte ) {
			uint32_t nCRC = iByte;
			for ( int iBit = 0; iBit < 8; ++iBit ) {
				nCRC = ( nCRC >> 1 ) ^ ( ( nCRC & 1 ) ? nPolynomial : 0 );
			}
			nTable[0][iByte] = nCRC;
		}
		for ( uint32_t iSlice = 1; iSlice < 8; ++iSlice ) {
			for ( uint32_t iByte = 0; iByte < 256; ++iByte ) {
				const uint32_t nPrev = nTable[iSlice - 1][iByte];
				nTable[iSlice][iByte] = ( nPrev >> 8 ) ^ nTable[0][nPrev & 0xFF];
			}
		}
	}
};

constexpr SIRSCRC32Table<UINT32_C( 0xEDB88320 )> CRC32_IEEE_TABLE{};
constexpr SIRSCRC32Table<UINT32_C( 0x82F63B78 )> CRC32_CASTAGNOLI_TABLE{};

template <uint32_t nPolynomial>
inline uint32_t crc32Slice8( uint32_t nCRC, const uint8_t *pBytes, size_t nBytes, const SIRSCRC32Table<nPolynomial>& kTable ) noexcept
{
	nCRC = ~nCRC;
	while ( nBytes >= 8 ) {
		nCRC ^= SIRMemoryOps::readLittle<uint32_t>( pBytes );
		const uint32_t nHigh = static_cast<uint32_t>( SIRMemoryOps::readLittle<uint32_t>( pBytes + 4 ) );
		nCRC = kTable.nTable[7][nCRC & 0xFF] ^ kTable.nTable[6][( nCRC >> 8 ) & 0xFF] ^ kTable.nTable[5][( nCRC >> 16 ) & 0xFF] ^ kTable.nTable[4][nCRC >> 24] ^
			   kTable.nTable[3][nHigh & 0xFF] ^ kTable.nTable[2][( nHigh >> 8 ) & 0xFF] ^ kTable.nTable[1][( nHigh >> 16 ) & 0xFF] ^
			   kTable.nTable[0][nHigh >> 24];
		pBytes += 8;
		nBytes -= 8;
	}
	while ( nBytes > 0 ) {
		nCRC = ( nCRC >> 8 ) ^ kTable.nTable[0][( nCRC ^ *pBytes++ ) & 0xFF];
		--nBytes;
	}
	return ~nCRC;
}

struct SIRSCRC64Table
{
	uint64_t nTable[256];

	constexpr SIRSCRC64Table() noexcept
		: nTable{}
	{
		constexpr uint64_t nPolynomial = UINT64_C( 0x42F0E1EBA9EA3693 );
		// Reflected form of the CRC-64/XZ polynomial.
		constexpr uint64_t nReflected = UINT64_C( 0xC96C5795D7870F42 );
		( void )nPolynomial;
		for ( uint64_t iByte = 0; iByte < 256; ++iByte ) {
			uint64_t nCRC = iByte;
			for ( int iBit = 0; iBit < 8; ++iBit ) {
				nCRC = ( nCRC >> 1 ) ^ ( ( nCRC & 1 ) ? nReflected : 0 );
			}
			nTable[iByte] = nCRC;
		}
	}
};

inline constexpr SIRSCRC64Table CRC64_XZ_TABLE{};

inline uint64_t crc64XZ( uint64_t nCRC, const uint8_t *pBytes, size_t nBytes ) noexcept
{
	nCRC = ~nCRC;
	while ( nBytes > 0 ) {
		nCRC = ( nCRC >> 8 ) ^ CRC64_XZ_TABLE.nTable[( nCRC ^ *pBytes++ ) & 0xFF];
		--nBytes;
	}
	return ~nCRC;
}

} // namespace SIRCRCDetail

// CRC-32 (IEEE) one-shot policy.
class SIRCRC32 final : public SIRConstHash<SIRCRC32>
{
public:
	explicit constexpr SIRCRC32() noexcept = default;
	explicit constexpr SIRCRC32( const SIRCRC32& ) noexcept = default;
	explicit constexpr SIRCRC32( SIRCRC32&& ) noexcept = default;
	~SIRCRC32() noexcept = default;
	SIRCRC32& operator=( const SIRCRC32& ) noexcept = default;
	SIRCRC32& operator=( SIRCRC32&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		return SIRCRCDetail::crc32Slice8( nSeed, pBytes, nBytes, SIRCRCDetail::CRC32_IEEE_TABLE );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// CRC-32C (Castagnoli) one-shot policy.
class SIRCRC32C final : public SIRConstHash<SIRCRC32C>
{
public:
	explicit constexpr SIRCRC32C() noexcept = default;
	explicit constexpr SIRCRC32C( const SIRCRC32C& ) noexcept = default;
	explicit constexpr SIRCRC32C( SIRCRC32C&& ) noexcept = default;
	~SIRCRC32C() noexcept = default;
	SIRCRC32C& operator=( const SIRCRC32C& ) noexcept = default;
	SIRCRC32C& operator=( SIRCRC32C&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint32_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint32_t nSeed = 0 ) noexcept
	{
		if ( nBytes == 0 ) {
			return nSeed;
		}
		SIRSIMDKernelTable& rKernels = SIRSIMD::getCRCKernels();
		while ( nBytes != 0 ) {
			const uint32_t nChunk = static_cast<uint32_t>( nBytes > UINT32_MAX ? UINT32_MAX : nBytes );
			nSeed = rKernels.crc32( pBytes, nChunk, nSeed );
			pBytes += nChunk;
			nBytes -= nChunk;
		}
		return nSeed;
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, static_cast<uint32_t>( nSeed ) );
	}
};

// CRC-64/XZ one-shot policy.
class SIRCRC64 final : public SIRConstHash<SIRCRC64>
{
public:
	explicit constexpr SIRCRC64() noexcept = default;
	explicit constexpr SIRCRC64( const SIRCRC64& ) noexcept = default;
	explicit constexpr SIRCRC64( SIRCRC64&& ) noexcept = default;
	~SIRCRC64() noexcept = default;
	SIRCRC64& operator=( const SIRCRC64& ) noexcept = default;
	SIRCRC64& operator=( SIRCRC64&& ) noexcept = default;

	static constexpr uint64_t DEFAULT_SEED = 0;

	[[nodiscard]] static uint64_t hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed = 0 ) noexcept
	{
		return SIRCRCDetail::crc64XZ( nSeed, pBytes, nBytes );
	}

	[[nodiscard]] uint64_t hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
	{
		return hashOneShot( pBytes, nBytes, nSeed );
	}
};

class SIRCRC32Runtime final : public SIRRuntimeHashAdapter<SIRCRC32>
{
public:
	explicit SIRCRC32Runtime( void ) noexcept = default;
};

class SIRCRC64Runtime final : public SIRRuntimeHashAdapter<SIRCRC64>
{
public:
	explicit SIRCRC64Runtime( void ) noexcept = default;
};

#endif // __SIR_CRC_H__
