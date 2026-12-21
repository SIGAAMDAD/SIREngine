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

#ifndef __SIR_PACKEDINTEGERENCODING_H__
#define __SIR_PACKEDINTEGERENCODING_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>

// Format v1 is byte-order independent, word-aligned, and self-delimiting.
// The first 4 bytes are ASCII S I R P; all integer fields are little-endian.
class SIRPackedIntegerEncoding
{
public:
	constexpr static void write_native( uint64_t *pWords, uint64_t iBit, uint32_t nWidth, uint64_t nValue ) noexcept
	{
		if ( nWidth == 0 ) {
			return;
		}
		const uint64_t iWord = iBit >> 6;
		const uint32_t nShift = static_cast<uint32_t>( iBit & 63u );
		pWords[iWord] |= nValue << nShift;
		if ( nWidth > 64 - nShift ) {
			pWords[iWord + 1] |= nValue >> ( 64 - nShift );
		}
	}

	static constexpr uint32_t MAGIC = 0x50524953;
	static constexpr uint32_t HEADER_BYTES = 16;

	constexpr static uint32_t count_words( uint64_t nCount, uint8_t nBits ) noexcept
	{
		if ( nBits == 0 || nBits > 64 || nCount > UINT32_MAX ) {
			return 0;
		}
		const uint64_t nWords = ( nCount * nBits + 63 ) / 64;
		return nWords > UINT32_MAX ? 0 : static_cast<uint32_t>( nWords );
	}

	static uint32_t read32( const uint8_t *pBytes ) noexcept
	{
		return SIRMemoryOps::readLittle<uint32_t>( pBytes );
	}

	static uint64_t read64( const uint8_t *pBytes ) noexcept
	{
		return SIRMemoryOps::readLittle<uint64_t>( pBytes );
	}

	static void write32( uint8_t *pBytes, uint32_t nValue ) noexcept
	{
		SIRMemoryOps::writeLittle( pBytes, nValue );
	}

	static void write64( uint8_t *pBytes, uint64_t nValue ) noexcept
	{
		SIRMemoryOps::writeLittle( pBytes, nValue );
	}
};

#endif // __SIR_PACKEDINTEGERENCODING_H__
