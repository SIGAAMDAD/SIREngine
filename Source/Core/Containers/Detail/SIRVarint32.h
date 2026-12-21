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

#ifndef __SIR_VARINT32_H__
#define __SIR_VARINT32_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Base/SIRBitOps.h>
#include <Core/Base/SIRAssertCore.h>
#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/SIMD/SIRSIMDInline.h>

class SIRVarint32
{
public:
	static constexpr uint32_t encoded_length( uint32_t nValue ) noexcept
	{
		return 1u + uint32_t( nValue >= ( 1u << 7 ) ) + uint32_t( nValue >= ( 1u << 14 ) ) + uint32_t( nValue >= ( 1u << 21 ) ) +
			   uint32_t( nValue >= ( 1u << 28 ) );
	}

	static constexpr uint32_t encode( uint8_t *pBytes, uint32_t nValue ) noexcept
	{
		if ( nValue < 0x80u ) {
			pBytes[0] = static_cast<uint8_t>( nValue );
			return 1;
		}
		const uint32_t nLength = encoded_length( nValue );
		uint8_t bytes[5] = { static_cast<uint8_t>( nValue | 128u ),
			static_cast<uint8_t>( ( nValue >> 7 ) | 128u ),
			static_cast<uint8_t>( ( nValue >> 14 ) | 128u ),
			static_cast<uint8_t>( ( nValue >> 21 ) | 128u ),
			static_cast<uint8_t>( nValue >> 28 ) };
		bytes[nLength - 1] &= 127u;
		memcpy( pBytes, bytes, nLength );
		return nLength;
	}

	static constexpr uint32_t decode( const uint8_t *pBytes, uint32_t& iByte, uint32_t iEnd )
	{
		SIR_ASSERT( ( iByte < iEnd ) && "SIRPackedEncodingOps::decode: iByte < iEnd" );
		// A single byte is the common case for sorted adjacency deltas.
		// Resolve it without a variable-length load and bit-scan dependency.
		const uint8_t nFirst = pBytes[iByte];
		if ( ( nFirst & 0x80u ) == 0 ) {
			++iByte;
			return nFirst;
		}
		const uint32_t nAvailable = iEnd - iByte < 5 ? iEnd - iByte : 5;
		SIR_ASSERT( ( nAvailable >= 2 ) && "SIRPackedEncodingOps::decode: nAvailable >= 2" );
		uint64_t nPacked = SIRMemoryOps::loadLittleWord( pBytes + iByte, nAvailable );
		const uint64_t nStop = ~nPacked & UINT64_C( 0x8080808080 );
		SIR_ASSERT( ( nStop != 0 ) && "SIRPackedEncodingOps::decode: nStop != 0" );
		const uint32_t nLength = SIRBitOps::firstBit( nStop ) / 8 + 1;
		SIR_ASSERT( ( nLength <= nAvailable ) && "SIRPackedEncodingOps::decode: nLength <= nAvailable" );
		iByte += nLength;
		nPacked &= ( UINT64_C( 1 ) << ( nLength * 8 ) ) - 1;
		return SIRSIMDInline::unpackVarint32( nPacked );
	}
};

#endif // __SIR_VARINT32_H__
