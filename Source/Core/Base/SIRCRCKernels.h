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

#ifndef __SIR_CRCKERNELS_H__
#define __SIR_CRCKERNELS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRByteOps.h>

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

inline constexpr SIRSCRC32Table<UINT32_C( 0xEDB88320 )> CRC32_IEEE_TABLE{};
inline constexpr SIRSCRC32Table<UINT32_C( 0x82F63B78 )> CRC32_CASTAGNOLI_TABLE{};

template <uint32_t nPolynomial>
inline uint32_t crc32Slice8( uint32_t nCRC, const uint8_t *pBytes, size_t nBytes, const SIRSCRC32Table<nPolynomial>& kTable ) noexcept
{
	nCRC = ~nCRC;
	while ( nBytes >= 8 ) {
		nCRC ^= SIRByteOps::readLittle<uint32_t>( pBytes );
		const uint32_t nHigh = static_cast<uint32_t>( SIRByteOps::readLittle<uint32_t>( pBytes + 4 ) );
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
	uint64_t nSlices[3][256];

	constexpr SIRSCRC64Table() noexcept
		: nTable{},
		  nSlices{}
	{
		// Reflected form of the CRC-64/XZ polynomial.
		constexpr uint64_t nReflected = UINT64_C( 0xC96C5795D7870F42 );
		for ( uint64_t iByte = 0; iByte < 256; ++iByte ) {
			uint64_t nCRC = iByte;
			for ( int iBit = 0; iBit < 8; ++iBit ) {
				nCRC = ( nCRC >> 1 ) ^ ( ( nCRC & 1 ) ? nReflected : 0 );
			}
			nTable[iByte] = nCRC;
		}
		for ( uint32_t iSlice = 0; iSlice < 3; ++iSlice ) {
			for ( uint32_t iByte = 0; iByte < 256; ++iByte ) {
				const uint64_t nPrev = iSlice == 0 ? nTable[iByte] : nSlices[iSlice - 1][iByte];
				nSlices[iSlice][iByte] = ( nPrev >> 8 ) ^ nTable[nPrev & 0xffu];
			}
		}
	}
};

inline constexpr SIRSCRC64Table CRC64_XZ_TABLE{};

inline uint64_t crc64XZ( uint64_t nCRC, const uint8_t *pBytes, size_t nBytes ) noexcept
{
	nCRC = ~nCRC;
	while ( nBytes >= 4 ) {
		nCRC ^= SIRByteOps::readLittle<uint32_t>( pBytes );
		nCRC = ( nCRC >> 32 ) ^ CRC64_XZ_TABLE.nSlices[2][nCRC & 0xffu] ^ CRC64_XZ_TABLE.nSlices[1][( nCRC >> 8 ) & 0xffu] ^
			   CRC64_XZ_TABLE.nSlices[0][( nCRC >> 16 ) & 0xffu] ^ CRC64_XZ_TABLE.nTable[( nCRC >> 24 ) & 0xffu];
		pBytes += 4;
		nBytes -= 4;
	}
	while ( nBytes > 0 ) {
		nCRC = ( nCRC >> 8 ) ^ CRC64_XZ_TABLE.nTable[( nCRC ^ *pBytes++ ) & 0xFF];
		--nBytes;
	}
	return ~nCRC;
}

} // namespace SIRCRCDetail

#endif // __SIR_CRCKERNELS_H__
