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

#ifndef __SIR_DIGEST_OPS_H__
#define __SIR_DIGEST_OPS_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include <Core/Algorithms/SIRMemoryOps.h>
#include <Core/Algorithms/SIRBitOps.h>

class SIRDigestOps final
{
public:
	template <size_t BLOCK, size_t LENGTH, bool BIG_ENDIAN_LENGTH>
	static size_t pad( uint8_t ( &rTail )[BLOCK * 2], const uint8_t *pBytes, size_t nBytes ) noexcept
	{
		static_assert( LENGTH == 8 || LENGTH == 16, "Unsupported digest length field" );
		static_assert( BLOCK > LENGTH, "Invalid block geometry" );
		const size_t nRemainder = nBytes % BLOCK;
		memset( rTail, 0, sizeof( rTail ) );
		if ( nRemainder != 0 ) {
			memcpy( rTail, pBytes + ( nBytes - nRemainder ), nRemainder );
		}
		rTail[nRemainder] = 0x80;
		const size_t nPadded = nRemainder < BLOCK - LENGTH ? BLOCK : BLOCK * 2;
		const uint64_t nLowBits = static_cast<uint64_t>( nBytes ) * 8;
		if constexpr ( BIG_ENDIAN_LENGTH ) {
			SIRMemoryOps::writeBig<uint64_t>( rTail + nPadded - 8, nLowBits );
			if constexpr ( LENGTH == 16 ) {
				SIRMemoryOps::writeBig<uint64_t>( rTail + nPadded - 16, static_cast<uint64_t>( nBytes ) >> 61 );
			}
		} else {
			SIRMemoryOps::writeLittle<uint64_t>( rTail + nPadded - LENGTH, nLowBits );
			if constexpr ( LENGTH == 16 ) {
				SIRMemoryOps::writeLittle<uint64_t>( rTail + nPadded - 8, static_cast<uint64_t>( nBytes ) >> 61 );
			}
		}
		return nPadded;
	}

	template <typename T, size_t ROUNDS>
	static void sha2Compress( T *pState, const uint8_t *pBlock, const T ( &rConstants )[ROUNDS] ) noexcept
	{
		static_assert( ( sizeof( T ) == 4 && ROUNDS == 64 ) || ( sizeof( T ) == 8 && ROUNDS == 80 ), "Invalid SHA-2 geometry" );
		T nW[ROUNDS];
		for ( uint32_t i = 0; i < 16; ++i ) {
			nW[i] = SIRMemoryOps::readBig<T>( pBlock + i * sizeof( T ) );
		}
		for ( uint32_t i = 16; i < ROUNDS; ++i ) {
			const T nX = nW[i - 15];
			const T nY = nW[i - 2];
			T nS0, nS1;
			if constexpr ( sizeof( T ) == 4 ) {
				nS0 = SIRBitOps::rotr32( nX, 7 ) ^ SIRBitOps::rotr32( nX, 18 ) ^ ( nX >> 3 );
				nS1 = SIRBitOps::rotr32( nY, 17 ) ^ SIRBitOps::rotr32( nY, 19 ) ^ ( nY >> 10 );
			} else {
				nS0 = SIRBitOps::rotr64( nX, 1 ) ^ SIRBitOps::rotr64( nX, 8 ) ^ ( nX >> 7 );
				nS1 = SIRBitOps::rotr64( nY, 19 ) ^ SIRBitOps::rotr64( nY, 61 ) ^ ( nY >> 6 );
			}
			nW[i] = nW[i - 16] + nS0 + nW[i - 7] + nS1;
		}
		T nA = pState[0], nB = pState[1], nC = pState[2], nD = pState[3];
		T nE = pState[4], nF = pState[5], nG = pState[6], nH = pState[7];
		for ( uint32_t i = 0; i < ROUNDS; ++i ) {
			T nS0, nS1;
			if constexpr ( sizeof( T ) == 4 ) {
				nS0 = SIRBitOps::rotr32( nA, 2 ) ^ SIRBitOps::rotr32( nA, 13 ) ^ SIRBitOps::rotr32( nA, 22 );
				nS1 = SIRBitOps::rotr32( nE, 6 ) ^ SIRBitOps::rotr32( nE, 11 ) ^ SIRBitOps::rotr32( nE, 25 );
			} else {
				nS0 = SIRBitOps::rotr64( nA, 28 ) ^ SIRBitOps::rotr64( nA, 34 ) ^ SIRBitOps::rotr64( nA, 39 );
				nS1 = SIRBitOps::rotr64( nE, 14 ) ^ SIRBitOps::rotr64( nE, 18 ) ^ SIRBitOps::rotr64( nE, 41 );
			}
			const T nCh = ( nE & nF ) ^ ( ~nE & nG );
			const T nMaj = ( nA & nB ) ^ ( nA & nC ) ^ ( nB & nC );
			const T nTemp1 = nH + nS1 + nCh + rConstants[i] + nW[i];
			const T nTemp2 = nS0 + nMaj;
			nH = nG;
			nG = nF;
			nF = nE;
			nE = nD + nTemp1;
			nD = nC;
			nC = nB;
			nB = nA;
			nA = nTemp1 + nTemp2;
		}
		pState[0] += nA;
		pState[1] += nB;
		pState[2] += nC;
		pState[3] += nD;
		pState[4] += nE;
		pState[5] += nF;
		pState[6] += nG;
		pState[7] += nH;
	}
};
#endif // __SIR_DIGEST_OPS_H__
