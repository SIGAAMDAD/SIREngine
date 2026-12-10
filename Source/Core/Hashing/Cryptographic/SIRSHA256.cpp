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

#include <Core/Hashing/Cryptographic/SIRDigestOps.h>
#include <Core/Algorithms/SIRMemoryOps.h>

#include <Core/Diagnostics/Assertions/SIRAssertCore.h>
#include <Core/Hashing/Cryptographic/SIRSHA256.h>
#include <assert.h>
#include <string.h>

void SIRSHA256Detail::compress( uint32_t *pState, const uint8_t *pBlock ) noexcept
{
	SIRDigestOps::sha2Compress( pState, pBlock, ROUND_CONSTANTS );
}

void SIRSHA256Detail::hash( const uint8_t *pBytes, size_t nBytes, uint8_t *pDigest ) noexcept
{
	uint32_t nState[8] = {
		UINT32_C( 0x6a09e667 ),
		UINT32_C( 0xbb67ae85 ),
		UINT32_C( 0x3c6ef372 ),
		UINT32_C( 0xa54ff53a ),
		UINT32_C( 0x510e527f ),
		UINT32_C( 0x9b05688c ),
		UINT32_C( 0x1f83d9ab ),
		UINT32_C( 0x5be0cd19 ),
	};
	const size_t nBlocks = nBytes / 64;
	for ( size_t iBlock = 0; iBlock < nBlocks; ++iBlock ) {
		compress( nState, pBytes + iBlock * 64 );
	}
	uint8_t nTail[128];
	const size_t nPadLength = SIRDigestOps::pad<64, 8, true>( nTail, pBytes, nBytes );
	for ( size_t nOffset = 0; nOffset < nPadLength; nOffset += 64 ) {
		compress( nState, nTail + nOffset );
	}
	for ( uint32_t iWord = 0; iWord < 8; ++iWord ) {
		SIRMemoryOps::writeBig<uint32_t>( pDigest + iWord * 4, nState[iWord] );
	}
}

void SIRSHA256::hashOneShotDigest( uint8_t *pDigest, const uint8_t *pBytes, size_t nBytes ) noexcept
{
	SIR_ASSERT( pDigest != nullptr );
	SIR_ASSERT( pBytes != nullptr || nBytes == 0 );
	SIRSHA256Detail::hash( pBytes, nBytes, pDigest );
}

uint64_t SIRSHA256::hashOneShot( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) noexcept
{
	( void )nSeed;
	uint8_t nDigest[DIGEST_SIZE];
	hashOneShotDigest( nDigest, pBytes, nBytes );
	return SIRMemoryOps::readBig<uint64_t>( nDigest );
}

uint64_t SIRSHA256::hashBytesImpl( const uint8_t *pBytes, size_t nBytes, uint64_t nSeed ) const noexcept
{
	return hashOneShot( pBytes, nBytes, nSeed );
}
